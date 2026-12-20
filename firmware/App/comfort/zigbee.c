#include "zigbee.h"

#include <stdint.h>
#include <string.h>

#include "hex_util.h"
#include "main.h"
#include "mqtt_app.h"
#include "zb_frame.h"

extern UART_HandleTypeDef huart2; /* zb1, socket 2 */
extern UART_HandleTypeDef huart6; /* zb2, socket 4 */

#define ZB_PORTS 2
#define ZB_RING 256        /* prijemni FIFO, puni ga prekid */
#define ZB_PKT_MAX 32      /* najvise bajtova u jednoj MQTT poruci (heks + tekst stane u lwIP bafer) */
#define ZB_IDLE_MS 30      /* tisina na liniji koja zavrsava paket */
#define ZB_TX_MAX 64
#define ZB_TX_TIMEOUT_MS 50
#define ZB_PARSER_IDLE_MS 100 /* tisina poslije koje se nedovrsen okvir odbacuje */
#define ZB_STATUS_FIRST_MS 3000
#define ZB_STATUS_PERIOD_MS 60000 /* kratka adresa se moze promijeniti kad se modul ponovo pridruzi mrezi */
#define ZB_DATA_MAX 64            /* najvise bajtova primljene poruke koji se objavljuju */
#define ZB_PEER_PORT 1            /* port odredista za prijenos podataka */

typedef struct {
  UART_HandleTypeDef *uart;
  const char *rx_topic;
  const char *tx_topic;  /* heks bajtovi */
  const char *txt_topic; /* tekst */
  const char *send_topic; /* tekst, umotan u Ebyte okvir (zb_frame) */
  const char *data_topic; /* primljena poruka drugog modula (samo korisni podaci) */
  uint8_t rx_byte;       /* jedan bajt koji HAL puni preko prekida */
  volatile uint16_t head, tail;
  uint8_t ring[ZB_RING];
  uint8_t pkt[ZB_PKT_MAX];
  uint8_t pkt_len;
  uint8_t pkt_ready;
  uint32_t last_rx;
  /* sastavljanje Ebyte okvira (HEX protokol) iz istog toka bajtova */
  zb_parser_t parser;
  uint32_t parse_seen;     /* zadnji prolaz u kojem su bajtovi cekali ili stizali */
  uint32_t t_status;       /* zadnji upit statusa */
  uint8_t status_asked;
  uint8_t have_status;     /* odgovor na upit statusa je stigao */
  zb_status_t status;
  uint8_t seq;             /* broj okvira za slanje */
  uint8_t data_ready;
  uint8_t data_len;
  char data[ZB_DATA_MAX + 1];
} zb_port_t;

static zb_port_t ports[ZB_PORTS] = {
    {.uart = &huart2, .rx_topic = "komfor/zigbee/zb1/rx", .tx_topic = "komfor/zigbee/zb1/tx",
     .txt_topic = "komfor/zigbee/zb1/txt", .send_topic = "komfor/zigbee/zb1/send",
     .data_topic = "komfor/zigbee/zb1/data"},
    {.uart = &huart6, .rx_topic = "komfor/zigbee/zb2/rx", .tx_topic = "komfor/zigbee/zb2/tx",
     .txt_topic = "komfor/zigbee/zb2/txt", .send_topic = "komfor/zigbee/zb2/send",
     .data_topic = "komfor/zigbee/zb2/data"},
};

static zb_port_t *port_of(UART_HandleTypeDef *h) {
  for (int i = 0; i < ZB_PORTS; i++) {
    if (ports[i].uart == h) {
      return &ports[i];
    }
  }
  return NULL;
}

/* Poziva se iz prekida kad stigne jedan bajt. */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
  zb_port_t *p = port_of(huart);
  if (p == NULL) {
    return;
  }
  uint16_t next = (uint16_t)((p->head + 1) % ZB_RING);
  if (next != p->tail) { /* pun FIFO: bajt se odbacuje */
    p->ring[p->head] = p->rx_byte;
    p->head = next;
  }
  HAL_UART_Receive_IT(huart, &p->rx_byte, 1);
}

/* Prijem se (ponovo) pokrece i poslije greske (overrun, framing): HAL tad ostavi UART spreman. */
static void rx_arm(zb_port_t *p) {
  if (p->uart->RxState == HAL_UART_STATE_READY) {
    HAL_UART_Receive_IT(p->uart, &p->rx_byte, 1);
  }
}

void zigbee_init(void) {
  for (int i = 0; i < ZB_PORTS; i++) {
    zb_parser_init(&ports[i].parser);
    rx_arm(&ports[i]);
  }
}

/* Cijeli okvir iz Ebyte HEX protokola: odgovor na upit statusa ili poruka drugog modula. */
static void on_frame(zb_port_t *p, const zb_frame_t *f) {
  zb_status_t st;
  zb_rx_data_t rx;
  if (zb_parse_status(f, &st)) {
    p->status = st;
    p->have_status = 1;
  } else if (zb_parse_rx_data(f, &rx) && !p->data_ready) {
    uint8_t n = rx.len > ZB_DATA_MAX ? ZB_DATA_MAX : rx.len;
    for (uint8_t i = 0; i < n; i++) { /* objavljuje se kao tekst: nestampani znakovi postaju '.' */
      p->data[i] = (rx.payload[i] >= 0x20 && rx.payload[i] < 0x7F) ? (char)rx.payload[i] : '.';
    }
    p->data[n] = 0;
    p->data_len = n;
    p->data_ready = 1;
  }
}

/* Upit statusa: iz odgovora se uci kratka adresa modula (potrebna za slanje drugom modulu). */
static void ask_status(zb_port_t *p, uint32_t now) {
  uint8_t q[8];
  size_t n = zb_build_status_query(q, sizeof(q));
  HAL_UART_Transmit(p->uart, q, (uint16_t)n, ZB_TX_TIMEOUT_MS);
  p->t_status = now;
  p->status_asked = 1;
}

void zigbee_process(uint32_t now) {
  for (int i = 0; i < ZB_PORTS; i++) {
    zb_port_t *p = &ports[i];
    rx_arm(p);
    if (p->tail != p->head) {
      p->parse_seen = now;
    } else if (now - p->parse_seen >= ZB_PARSER_IDLE_MS) {
      zb_parser_init(&p->parser); /* nedovrsen okvir se odbacuje kad linija miruje */
    }
    /* dok je gotov paket na cekanju, novi bajtovi ostaju u FIFO-u */
    while (!p->pkt_ready && p->tail != p->head && p->pkt_len < ZB_PKT_MAX) {
      uint8_t b = p->ring[p->tail];
      zb_frame_t f;
      p->pkt[p->pkt_len++] = b;
      p->tail = (uint16_t)((p->tail + 1) % ZB_RING);
      p->last_rx = now;
      if (zb_parser_push(&p->parser, b, &f) == 1) {
        on_frame(p, &f);
      }
    }
    if (now >= (p->status_asked ? p->t_status + ZB_STATUS_PERIOD_MS : ZB_STATUS_FIRST_MS)) {
      ask_status(p, now);
    }
    if (!p->pkt_ready && p->pkt_len > 0 &&
        (p->pkt_len == ZB_PKT_MAX || now - p->last_rx >= ZB_IDLE_MS)) {
      p->pkt_ready = 1;
    }
  }
}

int zigbee_publish_pending(void) {
  for (int i = 0; i < ZB_PORTS; i++) {
    zb_port_t *p = &ports[i];
    if (p->data_ready) {
      if (mqtt_app_publish(p->data_topic, p->data, 0)) {
        p->data_ready = 0;
      }
      return 1; /* jedna objava po prolazu */
    }
  }
  for (int i = 0; i < ZB_PORTS; i++) {
    zb_port_t *p = &ports[i];
    if (!p->pkt_ready) {
      continue;
    }
    char text[ZB_PKT_MAX * 4 + 8];
    hex_dump(text, sizeof(text), p->pkt, p->pkt_len);
    if (mqtt_app_publish(p->rx_topic, text, 0)) {
      p->pkt_len = 0;
      p->pkt_ready = 0;
    }
    return 1; /* jedna objava po prolazu */
  }
  return 0;
}

/* Tekst iz MQTT-a ide drugom modulu: okvir se gradi ovdje, odrediste je kratka adresa drugog modula. */
static void send_to_peer(zb_port_t *p, const zb_port_t *peer, const uint8_t *data, uint16_t len) {
  uint8_t frame[ZB_SEND_FRAME_MAX];
  if (!peer->have_status || !peer->status.networked) {
    return; /* adresa drugog modula jos nije poznata (upit statusa) ili nije u mrezi */
  }
  size_t n = zb_build_send_data(frame, sizeof(frame), peer->status.short_addr, ZB_PEER_PORT, ++p->seq, data, len);
  if (n > 0) {
    HAL_UART_Transmit(p->uart, frame, (uint16_t)n, ZB_TX_TIMEOUT_MS);
  }
}

int zigbee_on_message(const char *topic, const uint8_t *data, uint16_t len) {
  for (int i = 0; i < ZB_PORTS; i++) {
    zb_port_t *p = &ports[i];
    uint8_t buf[ZB_TX_MAX];
    int n;
    if (strcmp(topic, p->send_topic) == 0) {
      send_to_peer(p, &ports[(i + 1) % ZB_PORTS], data, len);
      return 1;
    }
    if (strcmp(topic, p->tx_topic) == 0) {
      n = hex_parse(data, len, buf, sizeof(buf));
      if (n <= 0) {
        return 1; /* neispravan heks: ignorisi */
      }
    } else if (strcmp(topic, p->txt_topic) == 0) {
      if (len == 0 || len > sizeof(buf)) {
        return 1;
      }
      memcpy(buf, data, len);
      n = len;
    } else {
      continue;
    }
    HAL_UART_Transmit(p->uart, buf, (uint16_t)n, ZB_TX_TIMEOUT_MS);
    return 1;
  }
  return 0;
}
