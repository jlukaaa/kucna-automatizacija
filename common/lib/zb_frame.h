#ifndef ZB_FRAME_H
#define ZB_FRAME_H

#include <stddef.h>
#include <stdint.h>

/*
 * Ebyte ZigBee 3.0 "HEX" okviri (E18 moduli): cista logika bez HAL-a, testira se na racunaru.
 *
 *   55 LEN TIP KOD podaci... XOR
 *
 * LEN je broj bajtova od TIP do XOR (ukljucivo), XOR je exclusive-or svih bajtova od TIP do
 * zadnjeg bajta podataka. Okviri na UART-u dolaze u komadima, pa se sastavljaju parserom.
 * Little-endian su sva 16-bitna polja (kratka adresa, ID klastera).
 */

#define ZB_START 0x55
#define ZB_PARSER_MAX 96     /* najveci LEN koji parser prihvata (status modula ima 42) */
#define ZB_SEND_MAX 64       /* najvise korisnih bajtova u jednom zb_build_send_data */
#define ZB_SEND_FRAME_MAX 96 /* velicina bafera za zb_build_send_data */

/* Tipovi i kodovi koje koristimo. */
#define ZB_TYPE_CFG 0x00
#define ZB_TYPE_ZCL_SEND 0x02
#define ZB_TYPE_ZCL_IND 0x82
#define ZB_CODE_STATUS 0x00
#define ZB_CODE_ZCL_CMD 0x0F

/* Ebyte klaster za serijski prijenos podataka. */
#define ZB_CLUSTER_EBYTE 0xFC08
#define ZB_MFR_EBYTE 0x2000
#define ZB_CMD_SEND_DATA 0x00

/* Ispravan okvir; `data` pokazuje u bafer parsera (vazi do sljedeceg zb_parser_push). */
typedef struct {
  uint8_t type;
  uint8_t code;
  const uint8_t *data; /* bajtovi poslije KOD, bez XOR-a */
  uint8_t len;
} zb_frame_t;

typedef struct {
  uint8_t state;
  uint8_t need;   /* koliko bajtova tijela (TIP..XOR) jos treba */
  uint8_t total;  /* LEN trenutnog okvira */
  uint8_t buf[ZB_PARSER_MAX];
} zb_parser_t;

typedef struct {
  uint8_t networked; /* 1 ako je modul u mrezi */
  uint8_t role;      /* 0 koordinator, 1 router, 2 krajnji uredjaj */
  uint8_t channel;
  uint16_t panid;
  uint16_t short_addr;
} zb_status_t;

typedef struct {
  uint16_t src;           /* kratka adresa posiljaoca */
  uint8_t port;           /* port posiljaoca */
  uint8_t signal;         /* jacina signala (sirovi bajt) */
  const uint8_t *payload; /* korisni podaci (pokazuju u zb_frame_t) */
  uint8_t len;
} zb_rx_data_t;

/* XOR svih bajtova. */
uint8_t zb_checksum(const uint8_t *p, size_t n);

void zb_parser_init(zb_parser_t *p);

/*
 * Ubacuje jedan bajt sa UART-a. Vraca 1 kad je u `out` sastavljen ispravan okvir, -1 kad je
 * okvir odbacen (neispravan LEN ili XOR), inace 0. Bajtovi izvan okvira se preskacu do sljedeceg 0x55.
 * Pozivalac poziva zb_parser_init kad linija miruje duze nego sto traje okvir.
 */
int zb_parser_push(zb_parser_t *p, uint8_t byte, zb_frame_t *out);

/* Upit statusa modula: 55 03 00 00 00. Vraca broj bajtova (5) ili 0 ako ne stane. */
size_t zb_build_status_query(uint8_t *out, size_t cap);

/*
 * Slanje podataka drugom modulu (Ebyte klaster 0xFC08, naredba Send Data), bez promjene nacina rada.
 * `dst` je kratka adresa odredista, `port` port odredista (obicno 1), `seq` broj okvira.
 * Vraca duzinu okvira ili 0 ako je len == 0, len > ZB_SEND_MAX ili cap premalen.
 */
size_t zb_build_send_data(uint8_t *out, size_t cap, uint16_t dst, uint8_t port, uint8_t seq, const uint8_t *data,
                          size_t len);

/* Odgovor na upit statusa. Vraca 1 ako je okvir status modula. */
int zb_parse_status(const zb_frame_t *f, zb_status_t *st);

/* Primljeni podaci iz Ebyte klastera (82 0F, Send Data). Vraca 1 ako je okvir takav. */
int zb_parse_rx_data(const zb_frame_t *f, zb_rx_data_t *rx);

#endif /* ZB_FRAME_H */
