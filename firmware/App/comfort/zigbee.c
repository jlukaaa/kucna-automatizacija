#include "zigbee.h"

#include <stdint.h>
#include <string.h>

#include "hex_util.h"
#include "main.h"
#include "mqtt_app.h"

extern UART_HandleTypeDef huart2; /* zb1, socket 2 */
extern UART_HandleTypeDef huart6; /* zb2, socket 4 */

#define ZB_PORTS 2
#define ZB_RING 256        /* prijemni FIFO, puni ga prekid */
#define ZB_PKT_MAX 32      /* najvise bajtova u jednoj MQTT poruci (heks + tekst stane u lwIP bafer) */
#define ZB_IDLE_MS 30      /* tisina na liniji koja zavrsava paket */
#define ZB_TX_MAX 64
#define ZB_TX_TIMEOUT_MS 50

typedef struct {
  UART_HandleTypeDef *uart;
  const char *rx_topic;
  const char *tx_topic;  /* heks bajtovi */
  const char *txt_topic; /* tekst */
  uint8_t rx_byte;       /* jedan bajt koji HAL puni preko prekida */
  volatile uint16_t head, tail;
  uint8_t ring[ZB_RING];
  uint8_t pkt[ZB_PKT_MAX];
  uint8_t pkt_len;
  uint8_t pkt_ready;
  uint32_t last_rx;
} zb_port_t;

static zb_port_t ports[ZB_PORTS] = {
    {.uart = &huart2, .rx_topic = "komfor/zigbee/zb1/rx", .tx_topic = "komfor/zigbee/zb1/tx",
     .txt_topic = "komfor/zigbee/zb1/txt"},
    {.uart = &huart6, .rx_topic = "komfor/zigbee/zb2/rx", .tx_topic = "komfor/zigbee/zb2/tx",
     .txt_topic = "komfor/zigbee/zb2/txt"},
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
    rx_arm(&ports[i]);
  }
}

void zigbee_process(uint32_t now) {
  for (int i = 0; i < ZB_PORTS; i++) {
    zb_port_t *p = &ports[i];
    rx_arm(p);
    /* dok je gotov paket na cekanju, novi bajtovi ostaju u FIFO-u */
    while (!p->pkt_ready && p->tail != p->head && p->pkt_len < ZB_PKT_MAX) {
      p->pkt[p->pkt_len++] = p->ring[p->tail];
      p->tail = (uint16_t)((p->tail + 1) % ZB_RING);
      p->last_rx = now;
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

int zigbee_on_message(const char *topic, const uint8_t *data, uint16_t len) {
  for (int i = 0; i < ZB_PORTS; i++) {
    zb_port_t *p = &ports[i];
    uint8_t buf[ZB_TX_MAX];
    int n;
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
