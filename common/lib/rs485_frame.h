#ifndef RS485_FRAME_H
#define RS485_FRAME_H

#include <stddef.h>
#include <stdint.h>

/*
 * RS-485 okviri izmedju gatewaya (master, STM32 ploca) i cvorova (slave, PIC24): cista logika bez HAL-a,
 * pa je isti kod za STM32, za PIC (XC16) i za testove na racunaru. Opis protokola: docs/rs485-protokol.md.
 *
 *   A5 ADR CMD LEN podaci... CRC_L CRC_H
 *
 * ADR je adresa cvora (1..127, 0 = svi, bez odgovora). Odgovor nosi adresu cvora koji odgovara i
 * CMD zahtjeva sa postavljenim bitom 0x80. CRC je CRC-16/MODBUS (poly 0xA001, init 0xFFFF) preko
 * ADR..podaci, prvo nizi bajt. Sabirnica je half-duplex: samo master pocinje razmjenu.
 */

#define RS_SOF 0xA5
#define RS_DATA_MAX 32
#define RS_FRAME_MAX (4 + RS_DATA_MAX + 2)
#define RS_ADDR_BROADCAST 0x00
#define RS_ADDR_MAX 0x7F
#define RS_PROTO_VERSION 1

/* Naredbe (zahtjev master -> cvor). Odgovor je CMD | RS_CMD_RESP, greska je RS_CMD_ERROR. */
#define RS_CMD_PING 0x01
#define RS_CMD_READ 0x02
#define RS_CMD_SET 0x03
#define RS_CMD_RESP 0x80
#define RS_CMD_ERROR 0xFF

/* Kodovi greske (prvi bajt podataka u RS_CMD_ERROR). */
#define RS_ERR_CMD 1   /* nepoznata naredba */
#define RS_ERR_LEN 2   /* pogresna duzina podataka */
#define RS_ERR_PARAM 3 /* nepoznat izlaz ili vrijednost */

/* Tip cvora i zastavice u statusu. */
#define RS_NODE_MOTION 0x01
#define RS_FLAG_MOTION 0x01  /* izlaz senzora pokreta je trenutno visok */
#define RS_FLAG_LED 0x02     /* statusna LED ukljucena */
#define RS_FLAG_ENABLED 0x04 /* senzor pokreta ukljucen (EN) */

/* Izlazi za RS_CMD_SET (podaci: izlaz, vrijednost 0 ili 1). */
#define RS_OUT_LED 0
#define RS_OUT_ENABLE 1

#define RS_STATUS_LEN 8

typedef struct {
  uint8_t addr;
  uint8_t cmd;
  uint8_t len;
  uint8_t data[RS_DATA_MAX];
} rs_frame_t;

/* Parser sastavlja okvire iz bajtova koji dolaze u komadima. */
typedef struct {
  uint8_t state;
  uint8_t idx;
  uint16_t crc;
  uint16_t rx_crc;
  uint16_t errors; /* odbaceni okviri (CRC ili duzina) od pocetka */
  rs_frame_t f;
} rs_parser_t;

#define RS_PUSH_NONE 0
#define RS_PUSH_FRAME 1
#define RS_PUSH_ERROR (-1)

/* Status cvora u odgovoru na RS_CMD_READ i RS_CMD_SET. */
typedef struct {
  uint8_t node_type;
  uint8_t flags;
  uint16_t events;   /* broj uzlaznih ivica izlaza pokreta od starta, prelazi preko 65535 */
  uint32_t uptime_s;
} rs_status_t;

uint16_t rs_crc16(const uint8_t *buf, size_t len);

/* Gradi okvir u `out`; vraca ukupnu duzinu, ili 0 ako podaci ne stanu (len > RS_DATA_MAX ili mali bafer). */
size_t rs_build(uint8_t *out, size_t cap, uint8_t addr, uint8_t cmd, const uint8_t *data, uint8_t len);

void rs_parser_init(rs_parser_t *p);
/* Poziva se kad pauza izmedju bajtova predje ~5 ms usred okvira: odbacuje nedovrseni okvir. */
void rs_parser_reset(rs_parser_t *p);
/*
 * Dodaje jedan bajt. RS_PUSH_FRAME: ispravan okvir je u p->f (vazi do sljedeceg poziva).
 * RS_PUSH_ERROR: okvir je odbacen (CRC ili duzina), parser trazi sljedeci A5.
 */
int rs_parser_push(rs_parser_t *p, uint8_t byte);

void rs_status_encode(const rs_status_t *s, uint8_t out[RS_STATUS_LEN]);
/* Vraca 1 ako je duzina ispravna. */
int rs_status_decode(const uint8_t *data, uint8_t len, rs_status_t *s);

/* Koliko je novih dogadaja pokreta izmedju dva ocitanja brojaca (uz prelazak preko 65535). */
uint16_t rs_events_delta(uint16_t now, uint16_t before);

/*
 * Logika cvora (slave): obradjuje zahtjev i popunjava odgovor. Mijenja `st->flags` za RS_CMD_SET.
 * Vraca 1 ako treba poslati odgovor u `resp`, a 0 ako ne (zahtjev nije za ovaj cvor, broadcast,
 * ili je to odgovor drugog cvora).
 */
int rs_slave_handle(const rs_frame_t *req, uint8_t my_addr, rs_status_t *st, rs_frame_t *resp);

#endif /* RS485_FRAME_H */
