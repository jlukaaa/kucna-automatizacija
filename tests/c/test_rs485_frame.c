#include <stdint.h>
#include <string.h>

#include "minitest.h"
#include "rs485_frame.h"

/* Isti vektori su u tests/py/test_rs485.py (Python implementacija mora dati identicne bajtove). */
static void test_crc(void) {
  CHECK_EQ(0x4B37, rs_crc16((const uint8_t *)"123456789", 9)); /* poznati vektor CRC-16/MODBUS */
  const uint8_t a[] = {0x02, 0x02, 0x00};
  CHECK_EQ(0x60D1, rs_crc16(a, sizeof(a)));
  CHECK_EQ(0xFFFF, rs_crc16(a, 0));
}

static void test_build_golden(void) {
  uint8_t b[RS_FRAME_MAX];
  size_t n = rs_build(b, sizeof(b), 2, RS_CMD_READ, NULL, 0);
  const uint8_t want[] = {0xA5, 0x02, 0x02, 0x00, 0xD1, 0x60};
  CHECK_EQ((long long)sizeof(want), (long long)n);
  CHECK(memcmp(b, want, sizeof(want)) == 0);

  const uint8_t d[] = {RS_OUT_LED, 1};
  n = rs_build(b, sizeof(b), 5, RS_CMD_SET, d, sizeof(d));
  CHECK_EQ(8, n);
  CHECK_EQ(0xA5, b[0]);
  CHECK_EQ(2, b[3]);
  CHECK_EQ(rs_crc16(b + 1, 5), (uint16_t)(b[6] | (b[7] << 8)));
}

static void test_build_limits(void) {
  uint8_t big[RS_FRAME_MAX + 1], data[RS_DATA_MAX + 1] = {0};
  CHECK_EQ(RS_FRAME_MAX, rs_build(big, sizeof(big), 1, RS_CMD_PING, data, RS_DATA_MAX));
  CHECK_EQ(0, rs_build(big, sizeof(big), 1, RS_CMD_PING, data, RS_DATA_MAX + 1));
  CHECK_EQ(0, rs_build(big, 5, 1, RS_CMD_PING, data, 0)); /* bafer manji od okvira */
  CHECK_EQ(6, rs_build(big, 6, 1, RS_CMD_PING, data, 0));
}

static int feed(rs_parser_t *p, const uint8_t *b, size_t n, int *frames, int *errors) {
  int last = RS_PUSH_NONE;
  for (size_t i = 0; i < n; i++) {
    last = rs_parser_push(p, b[i]);
    if (last == RS_PUSH_FRAME) {
      (*frames)++;
    } else if (last == RS_PUSH_ERROR) {
      (*errors)++;
    }
  }
  return last;
}

static void test_parser_roundtrip(void) {
  rs_parser_t p;
  rs_parser_init(&p);
  for (unsigned len = 0; len <= RS_DATA_MAX; len++) {
    uint8_t data[RS_DATA_MAX], b[RS_FRAME_MAX];
    for (unsigned i = 0; i < len; i++) {
      data[i] = (uint8_t)(0xA5 + i * 7); /* podaci smiju sadrzavati A5 */
    }
    size_t n = rs_build(b, sizeof(b), 0x33, 0x42, data, (uint8_t)len);
    int frames = 0, errors = 0;
    int last = feed(&p, b, n, &frames, &errors);
    CHECK_EQ(RS_PUSH_FRAME, last);
    CHECK_EQ(1, frames);
    CHECK_EQ(0, errors);
    CHECK_EQ(0x33, p.f.addr);
    CHECK_EQ(0x42, p.f.cmd);
    CHECK_EQ(len, p.f.len);
    CHECK(memcmp(p.f.data, data, len) == 0);
  }
  CHECK_EQ(0, p.errors);
}

static void test_parser_noise_and_gap(void) {
  rs_parser_t p;
  rs_parser_init(&p);
  uint8_t b[RS_FRAME_MAX];
  size_t n = rs_build(b, sizeof(b), 7, RS_CMD_READ, NULL, 0);
  int frames = 0, errors = 0;

  const uint8_t junk[] = {0x00, 0xFF, 0x13, 0x37}; /* smece prije okvira se ignorise */
  feed(&p, junk, sizeof(junk), &frames, &errors);
  feed(&p, b, n, &frames, &errors);
  CHECK_EQ(1, frames);

  /* Dva okvira jedan za drugim. */
  frames = errors = 0;
  feed(&p, b, n, &frames, &errors);
  feed(&p, b, n, &frames, &errors);
  CHECK_EQ(2, frames);

  /* Okvir prekinut na pola, pauza (reset), pa ispravan okvir. */
  frames = errors = 0;
  feed(&p, b, 3, &frames, &errors);
  rs_parser_reset(&p);
  feed(&p, b, n, &frames, &errors);
  CHECK_EQ(1, frames);
  CHECK_EQ(0, errors);
}

static void test_parser_bad_crc_and_len(void) {
  rs_parser_t p;
  rs_parser_init(&p);
  uint8_t b[RS_FRAME_MAX];
  size_t n = rs_build(b, sizeof(b), 7, RS_CMD_READ, NULL, 0);
  int frames = 0, errors = 0;

  b[n - 1] ^= 0x01; /* pokvaren CRC */
  feed(&p, b, n, &frames, &errors);
  CHECK_EQ(0, frames);
  CHECK_EQ(1, errors);
  CHECK_EQ(1, p.errors);

  for (int bit = 0; bit < 8; bit++) { /* svaka promjena jednog bita u zaglavlju se uhvati */
    n = rs_build(b, sizeof(b), 9, RS_CMD_SET, (const uint8_t[]){RS_OUT_LED, 1}, 2);
    b[2] ^= (uint8_t)(1u << bit);
    frames = errors = 0;
    feed(&p, b, n, &frames, &errors);
    CHECK_EQ(0, frames);
  }

  /* LEN veci od RS_DATA_MAX odmah odbacuje okvir, pa sljedeci ispravan prolazi. */
  const uint8_t badlen[] = {RS_SOF, 1, 2, RS_DATA_MAX + 1};
  frames = errors = 0;
  feed(&p, badlen, sizeof(badlen), &frames, &errors);
  CHECK_EQ(1, errors);
  n = rs_build(b, sizeof(b), 7, RS_CMD_READ, NULL, 0);
  feed(&p, b, n, &frames, &errors);
  CHECK_EQ(1, frames);
}

static void test_status(void) {
  rs_status_t s = {RS_NODE_MOTION, RS_FLAG_MOTION | RS_FLAG_ENABLED, 0x1234, 0x01020304u}, t;
  uint8_t d[RS_STATUS_LEN];
  rs_status_encode(&s, d);
  const uint8_t want[] = {0x01, 0x05, 0x34, 0x12, 0x04, 0x03, 0x02, 0x01};
  CHECK(memcmp(d, want, sizeof(want)) == 0);
  CHECK_EQ(1, rs_status_decode(d, RS_STATUS_LEN, &t));
  CHECK_EQ(s.node_type, t.node_type);
  CHECK_EQ(s.flags, t.flags);
  CHECK_EQ(s.events, t.events);
  CHECK_EQ(s.uptime_s, t.uptime_s);
  CHECK_EQ(0, rs_status_decode(d, RS_STATUS_LEN - 1, &t));
  CHECK_EQ(0, rs_status_decode(d, RS_STATUS_LEN + 1, &t));
}

static void test_events_delta(void) {
  CHECK_EQ(0, rs_events_delta(10, 10));
  CHECK_EQ(5, rs_events_delta(15, 10));
  CHECK_EQ(3, rs_events_delta(1, 65534)); /* prelazak preko 65535 */
}

static rs_frame_t req(uint8_t addr, uint8_t cmd, const uint8_t *d, uint8_t len) {
  rs_frame_t f = {0};
  f.addr = addr;
  f.cmd = cmd;
  f.len = len;
  if (len) {
    memcpy(f.data, d, len);
  }
  return f;
}

static void test_slave_ping_read(void) {
  rs_status_t st = {RS_NODE_MOTION, RS_FLAG_ENABLED, 7, 100};
  rs_frame_t r, resp;

  r = req(3, RS_CMD_PING, NULL, 0);
  CHECK_EQ(1, rs_slave_handle(&r, 3, &st, &resp));
  CHECK_EQ(3, resp.addr);
  CHECK_EQ(RS_CMD_PING | RS_CMD_RESP, resp.cmd);
  CHECK_EQ(2, resp.len);
  CHECK_EQ(RS_NODE_MOTION, resp.data[0]);
  CHECK_EQ(RS_PROTO_VERSION, resp.data[1]);

  r = req(3, RS_CMD_READ, NULL, 0);
  CHECK_EQ(1, rs_slave_handle(&r, 3, &st, &resp));
  CHECK_EQ(RS_CMD_READ | RS_CMD_RESP, resp.cmd);
  rs_status_t got;
  CHECK_EQ(1, rs_status_decode(resp.data, resp.len, &got));
  CHECK_EQ(7, got.events);
  CHECK_EQ(100, got.uptime_s);

  r = req(3, RS_CMD_READ, (const uint8_t[]){1}, 1); /* READ ne prima podatke */
  CHECK_EQ(1, rs_slave_handle(&r, 3, &st, &resp));
  CHECK_EQ(RS_CMD_ERROR, resp.cmd);
  CHECK_EQ(RS_ERR_LEN, resp.data[0]);
}

static void test_slave_set(void) {
  rs_status_t st = {RS_NODE_MOTION, 0, 0, 0};
  rs_frame_t r, resp;

  r = req(3, RS_CMD_SET, (const uint8_t[]){RS_OUT_LED, 1}, 2);
  CHECK_EQ(1, rs_slave_handle(&r, 3, &st, &resp));
  CHECK_EQ(RS_CMD_SET | RS_CMD_RESP, resp.cmd);
  CHECK_EQ(RS_FLAG_LED, st.flags);
  CHECK_EQ(RS_FLAG_LED, resp.data[1]);

  r = req(3, RS_CMD_SET, (const uint8_t[]){RS_OUT_ENABLE, 1}, 2);
  rs_slave_handle(&r, 3, &st, &resp);
  CHECK_EQ(RS_FLAG_LED | RS_FLAG_ENABLED, st.flags);

  r = req(3, RS_CMD_SET, (const uint8_t[]){RS_OUT_LED, 0}, 2);
  rs_slave_handle(&r, 3, &st, &resp);
  CHECK_EQ(RS_FLAG_ENABLED, st.flags);

  r = req(3, RS_CMD_SET, (const uint8_t[]){9, 1}, 2); /* nepoznat izlaz */
  CHECK_EQ(1, rs_slave_handle(&r, 3, &st, &resp));
  CHECK_EQ(RS_CMD_ERROR, resp.cmd);
  CHECK_EQ(RS_ERR_PARAM, resp.data[0]);
  r = req(3, RS_CMD_SET, (const uint8_t[]){RS_OUT_LED, 2}, 2); /* vrijednost nije 0 ili 1 */
  CHECK_EQ(1, rs_slave_handle(&r, 3, &st, &resp));
  CHECK_EQ(RS_ERR_PARAM, resp.data[0]);
  r = req(3, RS_CMD_SET, (const uint8_t[]){RS_OUT_LED}, 1);
  CHECK_EQ(1, rs_slave_handle(&r, 3, &st, &resp));
  CHECK_EQ(RS_ERR_LEN, resp.data[0]);
  CHECK_EQ(RS_FLAG_ENABLED, st.flags); /* greske ne mijenjaju stanje */
}

static void test_slave_ignores(void) {
  rs_status_t st = {RS_NODE_MOTION, 0, 0, 0};
  rs_frame_t r, resp;

  r = req(4, RS_CMD_READ, NULL, 0); /* drugi cvor */
  CHECK_EQ(0, rs_slave_handle(&r, 3, &st, &resp));

  r = req(3, RS_CMD_READ | RS_CMD_RESP, NULL, 0); /* odgovor, ne zahtjev */
  CHECK_EQ(0, rs_slave_handle(&r, 3, &st, &resp));
  r = req(3, RS_CMD_ERROR, (const uint8_t[]){1}, 1);
  CHECK_EQ(0, rs_slave_handle(&r, 3, &st, &resp));

  /* Broadcast izvrsava SET, ali nikad ne odgovara (inace bi svi cvorovi govorili istovremeno). */
  r = req(RS_ADDR_BROADCAST, RS_CMD_SET, (const uint8_t[]){RS_OUT_LED, 1}, 2);
  CHECK_EQ(0, rs_slave_handle(&r, 3, &st, &resp));
  CHECK_EQ(RS_FLAG_LED, st.flags);
  r = req(RS_ADDR_BROADCAST, RS_CMD_READ, NULL, 0);
  CHECK_EQ(0, rs_slave_handle(&r, 3, &st, &resp));
  r = req(RS_ADDR_BROADCAST, 0x55, NULL, 0);
  CHECK_EQ(0, rs_slave_handle(&r, 3, &st, &resp));

  r = req(3, 0x55, NULL, 0); /* nepoznata naredba za ovaj cvor */
  CHECK_EQ(1, rs_slave_handle(&r, 3, &st, &resp));
  CHECK_EQ(RS_CMD_ERROR, resp.cmd);
  CHECK_EQ(RS_ERR_CMD, resp.data[0]);
}

/* Cijeli put: master gradi zahtjev, cvor ga parsira i odgovara, master parsira odgovor. */
static void test_end_to_end(void) {
  rs_status_t node = {RS_NODE_MOTION, RS_FLAG_MOTION, 42, 3600};
  rs_parser_t node_p, master_p;
  rs_parser_init(&node_p);
  rs_parser_init(&master_p);
  uint8_t wire[RS_FRAME_MAX];
  int frames = 0, errors = 0;

  size_t n = rs_build(wire, sizeof(wire), 6, RS_CMD_READ, NULL, 0);
  feed(&node_p, wire, n, &frames, &errors);
  CHECK_EQ(1, frames);

  rs_frame_t resp;
  CHECK_EQ(1, rs_slave_handle(&node_p.f, 6, &node, &resp));
  n = rs_build(wire, sizeof(wire), resp.addr, resp.cmd, resp.data, resp.len);
  frames = 0;
  feed(&master_p, wire, n, &frames, &errors);
  CHECK_EQ(1, frames);
  CHECK_EQ(6, master_p.f.addr);
  rs_status_t got;
  CHECK_EQ(1, rs_status_decode(master_p.f.data, master_p.f.len, &got));
  CHECK_EQ(42, got.events);
  CHECK_EQ(3600, got.uptime_s);
}

int main(void) {
  test_crc();
  test_build_golden();
  test_build_limits();
  test_parser_roundtrip();
  test_parser_noise_and_gap();
  test_parser_bad_crc_and_len();
  test_status();
  test_events_delta();
  test_slave_ping_read();
  test_slave_set();
  test_slave_ignores();
  test_end_to_end();
  return MT_RESULT();
}
