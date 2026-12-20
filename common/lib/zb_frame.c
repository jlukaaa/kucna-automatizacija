#include "zb_frame.h"

enum { ST_START, ST_LEN, ST_BODY };

#define STATUS_DATA_LEN 39 /* mrezni status, tip, MAC(8), kanal, PANID(2), kratka adresa(2), prosireni PANID(8), kljuc(16) */
#define RX_HEADER_LEN 12   /* od moda prijema do ID naredbe ukljucivo */

uint8_t zb_checksum(const uint8_t *p, size_t n) {
  uint8_t x = 0;
  for (size_t i = 0; i < n; i++) {
    x ^= p[i];
  }
  return x;
}

void zb_parser_init(zb_parser_t *p) {
  p->state = ST_START;
  p->need = 0;
  p->total = 0;
}

int zb_parser_push(zb_parser_t *p, uint8_t byte, zb_frame_t *out) {
  switch (p->state) {
    case ST_START:
      if (byte == ZB_START) {
        p->state = ST_LEN;
      }
      return 0;
    case ST_LEN:
      if (byte < 3 || byte > ZB_PARSER_MAX) {
        /* neispravna duzina: ako je ovo novi pocetak, ostaje se u ST_LEN */
        p->state = (byte == ZB_START) ? ST_LEN : ST_START;
        return -1;
      }
      p->total = byte;
      p->need = byte;
      p->state = ST_BODY;
      return 0;
    default:
      p->buf[p->total - p->need] = byte;
      p->need--;
      if (p->need > 0) {
        return 0;
      }
      p->state = ST_START;
      if (zb_checksum(p->buf, (size_t)p->total - 1) != p->buf[p->total - 1]) {
        return -1;
      }
      out->type = p->buf[0];
      out->code = p->buf[1];
      out->data = &p->buf[2];
      out->len = (uint8_t)(p->total - 3);
      return 1;
  }
}

size_t zb_build_status_query(uint8_t *out, size_t cap) {
  if (cap < 5) {
    return 0;
  }
  out[0] = ZB_START;
  out[1] = 0x03;
  out[2] = ZB_TYPE_CFG;
  out[3] = ZB_CODE_STATUS;
  out[4] = zb_checksum(&out[2], 2);
  return 5;
}

size_t zb_build_send_data(uint8_t *out, size_t cap, uint16_t dst, uint8_t port, uint8_t seq, const uint8_t *data,
                          size_t len) {
  if (len == 0 || len > ZB_SEND_MAX || cap < 17 + len) {
    return 0;
  }
  uint8_t *b = &out[2];
  b[0] = ZB_TYPE_ZCL_SEND;
  b[1] = ZB_CODE_ZCL_CMD;
  b[2] = 0x00; /* nacin slanja: izvorni port 0, bez enkripcije */
  b[3] = (uint8_t)(dst & 0xFF);
  b[4] = (uint8_t)(dst >> 8);
  b[5] = port;
  b[6] = seq;
  b[7] = 0x00; /* smjer: klijent -> server */
  b[8] = (uint8_t)(ZB_CLUSTER_EBYTE & 0xFF);
  b[9] = (uint8_t)(ZB_CLUSTER_EBYTE >> 8);
  b[10] = (uint8_t)(ZB_MFR_EBYTE & 0xFF);
  b[11] = (uint8_t)(ZB_MFR_EBYTE >> 8);
  b[12] = 0x00; /* odgovor: Default Response */
  b[13] = ZB_CMD_SEND_DATA;
  for (size_t i = 0; i < len; i++) {
    b[14 + i] = data[i];
  }
  b[14 + len] = zb_checksum(b, 14 + len);
  out[0] = ZB_START;
  out[1] = (uint8_t)(15 + len);
  return 17 + len;
}

int zb_parse_status(const zb_frame_t *f, zb_status_t *st) {
  if (f->type != ZB_TYPE_CFG || f->code != ZB_CODE_STATUS || f->len != STATUS_DATA_LEN) {
    return 0;
  }
  const uint8_t *d = f->data;
  st->networked = (d[0] == 0x00);
  st->role = d[1];
  st->channel = d[10];
  st->panid = (uint16_t)(d[11] | (d[12] << 8));
  st->short_addr = (uint16_t)(d[13] | (d[14] << 8));
  return 1;
}

int zb_parse_rx_data(const zb_frame_t *f, zb_rx_data_t *rx) {
  if (f->type != ZB_TYPE_ZCL_IND || f->code != ZB_CODE_ZCL_CMD || f->len < RX_HEADER_LEN) {
    return 0;
  }
  const uint8_t *d = f->data;
  uint16_t cluster = (uint16_t)(d[6] | (d[7] << 8));
  uint16_t mfr = (uint16_t)(d[8] | (d[9] << 8));
  if (cluster != ZB_CLUSTER_EBYTE || mfr != ZB_MFR_EBYTE || d[11] != ZB_CMD_SEND_DATA) {
    return 0;
  }
  rx->src = (uint16_t)(d[1] | (d[2] << 8));
  rx->port = d[3];
  rx->signal = d[10];
  rx->payload = &d[RX_HEADER_LEN];
  rx->len = (uint8_t)(f->len - RX_HEADER_LEN);
  return 1;
}
