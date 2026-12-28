#include "rs485_frame.h"

#include <string.h>

enum { S_IDLE, S_ADDR, S_CMD, S_LEN, S_DATA, S_CRC_L, S_CRC_H };

static uint16_t crc_step(uint16_t crc, uint8_t byte) {
  crc ^= byte;
  for (int b = 0; b < 8; b++) {
    crc = (crc & 1u) ? (uint16_t)((crc >> 1) ^ 0xA001u) : (uint16_t)(crc >> 1);
  }
  return crc;
}

uint16_t rs_crc16(const uint8_t *buf, size_t len) {
  uint16_t crc = 0xFFFFu;
  for (size_t i = 0; i < len; i++) {
    crc = crc_step(crc, buf[i]);
  }
  return crc;
}

size_t rs_build(uint8_t *out, size_t cap, uint8_t addr, uint8_t cmd, const uint8_t *data, uint8_t len) {
  size_t total = 4u + len + 2u;
  if (len > RS_DATA_MAX || cap < total) {
    return 0;
  }
  out[0] = RS_SOF;
  out[1] = addr;
  out[2] = cmd;
  out[3] = len;
  if (len) {
    memcpy(out + 4, data, len);
  }
  uint16_t crc = rs_crc16(out + 1, 3u + len);
  out[4 + len] = (uint8_t)crc;
  out[5 + len] = (uint8_t)(crc >> 8);
  return total;
}

void rs_parser_init(rs_parser_t *p) {
  memset(p, 0, sizeof(*p));
}

void rs_parser_reset(rs_parser_t *p) {
  p->state = S_IDLE;
}

int rs_parser_push(rs_parser_t *p, uint8_t byte) {
  switch (p->state) {
    case S_IDLE:
      if (byte == RS_SOF) {
        p->crc = 0xFFFFu;
        p->state = S_ADDR;
      }
      return RS_PUSH_NONE;
    case S_ADDR:
      p->f.addr = byte;
      p->crc = crc_step(p->crc, byte);
      p->state = S_CMD;
      return RS_PUSH_NONE;
    case S_CMD:
      p->f.cmd = byte;
      p->crc = crc_step(p->crc, byte);
      p->state = S_LEN;
      return RS_PUSH_NONE;
    case S_LEN:
      if (byte > RS_DATA_MAX) {
        p->errors++;
        p->state = S_IDLE;
        return RS_PUSH_ERROR;
      }
      p->f.len = byte;
      p->idx = 0;
      p->crc = crc_step(p->crc, byte);
      p->state = byte ? S_DATA : S_CRC_L;
      return RS_PUSH_NONE;
    case S_DATA:
      p->f.data[p->idx++] = byte;
      p->crc = crc_step(p->crc, byte);
      if (p->idx == p->f.len) {
        p->state = S_CRC_L;
      }
      return RS_PUSH_NONE;
    case S_CRC_L:
      p->rx_crc = byte;
      p->state = S_CRC_H;
      return RS_PUSH_NONE;
    case S_CRC_H:
      p->rx_crc |= (uint16_t)((uint16_t)byte << 8);
      p->state = S_IDLE;
      if (p->rx_crc != p->crc) {
        p->errors++;
        return RS_PUSH_ERROR;
      }
      return RS_PUSH_FRAME;
    default:
      p->state = S_IDLE;
      return RS_PUSH_NONE;
  }
}

void rs_status_encode(const rs_status_t *s, uint8_t out[RS_STATUS_LEN]) {
  out[0] = s->node_type;
  out[1] = s->flags;
  out[2] = (uint8_t)s->events;
  out[3] = (uint8_t)(s->events >> 8);
  out[4] = (uint8_t)s->uptime_s;
  out[5] = (uint8_t)(s->uptime_s >> 8);
  out[6] = (uint8_t)(s->uptime_s >> 16);
  out[7] = (uint8_t)(s->uptime_s >> 24);
}

int rs_status_decode(const uint8_t *d, uint8_t len, rs_status_t *s) {
  if (len != RS_STATUS_LEN) {
    return 0;
  }
  s->node_type = d[0];
  s->flags = d[1];
  s->events = (uint16_t)(d[2] | (d[3] << 8));
  s->uptime_s = (uint32_t)d[4] | ((uint32_t)d[5] << 8) | ((uint32_t)d[6] << 16) | ((uint32_t)d[7] << 24);
  return 1;
}

uint16_t rs_events_delta(uint16_t now, uint16_t before) {
  return (uint16_t)(now - before);
}

static void reply_error(rs_frame_t *resp, uint8_t addr, uint8_t code) {
  resp->addr = addr;
  resp->cmd = RS_CMD_ERROR;
  resp->len = 1;
  resp->data[0] = code;
}

static void reply_status(rs_frame_t *resp, uint8_t addr, uint8_t cmd, const rs_status_t *st) {
  resp->addr = addr;
  resp->cmd = (uint8_t)(cmd | RS_CMD_RESP);
  resp->len = RS_STATUS_LEN;
  rs_status_encode(st, resp->data);
}

int rs_slave_handle(const rs_frame_t *req, uint8_t my_addr, rs_status_t *st, rs_frame_t *resp) {
  int broadcast = (req->addr == RS_ADDR_BROADCAST);
  if (!broadcast && req->addr != my_addr) {
    return 0;
  }
  if (req->cmd & RS_CMD_RESP) { /* odgovor (ili greska) drugog cvora, ne zahtjev */
    return 0;
  }

  switch (req->cmd) {
    case RS_CMD_PING:
      if (broadcast) {
        return 0;
      }
      if (req->len != 0) {
        reply_error(resp, my_addr, RS_ERR_LEN);
        return 1;
      }
      resp->addr = my_addr;
      resp->cmd = RS_CMD_PING | RS_CMD_RESP;
      resp->len = 2;
      resp->data[0] = st->node_type;
      resp->data[1] = RS_PROTO_VERSION;
      return 1;
    case RS_CMD_READ:
      if (broadcast) {
        return 0;
      }
      if (req->len != 0) {
        reply_error(resp, my_addr, RS_ERR_LEN);
        return 1;
      }
      reply_status(resp, my_addr, RS_CMD_READ, st);
      return 1;
    case RS_CMD_SET: {
      uint8_t err = 0;
      if (req->len != 2) {
        err = RS_ERR_LEN;
      } else if (req->data[1] > 1) {
        err = RS_ERR_PARAM;
      } else if (req->data[0] == RS_OUT_LED) {
        st->flags = (uint8_t)(req->data[1] ? (st->flags | RS_FLAG_LED) : (st->flags & ~RS_FLAG_LED));
      } else if (req->data[0] == RS_OUT_ENABLE) {
        st->flags = (uint8_t)(req->data[1] ? (st->flags | RS_FLAG_ENABLED) : (st->flags & ~RS_FLAG_ENABLED));
      } else {
        err = RS_ERR_PARAM;
      }
      if (broadcast) {
        return 0;
      }
      if (err) {
        reply_error(resp, my_addr, err);
      } else {
        reply_status(resp, my_addr, RS_CMD_SET, st);
      }
      return 1;
    }
    default:
      if (broadcast) {
        return 0;
      }
      reply_error(resp, my_addr, RS_ERR_CMD);
      return 1;
  }
}
