#include <stdint.h>
#include <string.h>

#include "minitest.h"
#include "zb_frame.h"

/* Okviri snimljeni sa pravih E18 modula (zb1 router 0x475E, zb2 koordinator 0x0000, kanal 11, PANID 0xB58D). */
static const uint8_t STATUS_ZB1[] = {0x55, 0x2A, 0x00, 0x00, 0x00, 0x01, 0x69, 0xAA, 0x82, 0x28, 0x00, 0x4B, 0x12, 0x00,
                                     0x0B, 0x8D, 0xB5, 0x5E, 0x47, 0x1C, 0x49, 0x7D, 0x28, 0x00, 0x4B, 0x12, 0x00, 0x95,
                                     0xE1, 0x6C, 0x48, 0xAD, 0x96, 0xFE, 0x6E, 0x42, 0x8C, 0xF3, 0xA5, 0x04, 0xBB, 0x43,
                                     0x13, 0xCE};
static const uint8_t STATUS_ZB2[] = {0x55, 0x2A, 0x00, 0x00, 0x00, 0x00, 0x1C, 0x49, 0x7D, 0x28, 0x00, 0x4B, 0x12, 0x00,
                                     0x0B, 0x8D, 0xB5, 0x00, 0x00, 0x1C, 0x49, 0x7D, 0x28, 0x00, 0x4B, 0x12, 0x00, 0x95,
                                     0xE1, 0x6C, 0x48, 0xAD, 0x96, 0xFE, 0x6E, 0x42, 0x8C, 0xF3, 0xA5, 0x04, 0xBB, 0x43,
                                     0x13, 0xBF};
/* "zdravo" primljeno na zb2 od zb1 */
static const uint8_t RX_ZDRAVO[] = {0x55, 0x15, 0x82, 0x0F, 0x20, 0x5E, 0x47, 0x01, 0x01, 0x00, 0x08, 0xFC,
                                    0x00, 0x20, 0xD0, 0x00, 0x7A, 0x64, 0x72, 0x61, 0x76, 0x6F, 0xA4};
/* Redovni izvjestaj atributa zb1 -> zb2 (82 0A): nije prijenos podataka. */
static const uint8_t REPORT_LP[] = {0x55, 0x13, 0x82, 0x0A, 0x00, 0x5E, 0x47, 0x01, 0x01, 0x01, 0x08,
                                    0xFC, 0x00, 0x20, 0xFF, 0x01, 0x04, 0x00, 0x30, 0x00, 0x8E};
/* Okvir koji je zb1 poslao i koji je stigao do zb2 (snimljeno). */
static const uint8_t SEND_ZDRAVO[] = {0x55, 0x15, 0x02, 0x0F, 0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0x08, 0xFC,
                                      0x00, 0x20, 0x00, 0x00, 0x7A, 0x64, 0x72, 0x61, 0x76, 0x6F, 0xCD};

/* Ubacuje bajtove jedan po jedan; vraca broj ispravnih okvira, zadnji ostaje u *last. */
static int feed(zb_parser_t *p, const uint8_t *b, size_t n, zb_frame_t *last, int *bad) {
  int ok = 0;
  for (size_t i = 0; i < n; i++) {
    zb_frame_t f;
    int r = zb_parser_push(p, b[i], &f);
    if (r == 1) {
      ok++;
      *last = f;
    } else if (r < 0 && bad) {
      (*bad)++;
    }
  }
  return ok;
}

static void test_checksum_and_captured_frames(void) {
  CHECK_EQ(0xCE, zb_checksum(&STATUS_ZB1[2], sizeof(STATUS_ZB1) - 3));
  CHECK_EQ(0xBF, zb_checksum(&STATUS_ZB2[2], sizeof(STATUS_ZB2) - 3));
  CHECK_EQ(0xA4, zb_checksum(&RX_ZDRAVO[2], sizeof(RX_ZDRAVO) - 3));
  CHECK_EQ(0, zb_checksum(NULL, 0));
}

static void test_parse_status(void) {
  zb_parser_t p;
  zb_frame_t f;
  zb_status_t st;
  zb_parser_init(&p);

  CHECK_EQ(1, feed(&p, STATUS_ZB1, sizeof(STATUS_ZB1), &f, NULL));
  CHECK_EQ(1, zb_parse_status(&f, &st));
  CHECK_EQ(1, st.networked);
  CHECK_EQ(1, st.role); /* router */
  CHECK_EQ(11, st.channel);
  CHECK_EQ(0xB58D, st.panid);
  CHECK_EQ(0x475E, st.short_addr);

  CHECK_EQ(1, feed(&p, STATUS_ZB2, sizeof(STATUS_ZB2), &f, NULL));
  CHECK_EQ(1, zb_parse_status(&f, &st));
  CHECK_EQ(0, st.role); /* koordinator */
  CHECK_EQ(0x0000, st.short_addr);
  CHECK_EQ(0xB58D, st.panid);
}

static void test_status_not_networked(void) {
  uint8_t fr[sizeof(STATUS_ZB1)];
  memcpy(fr, STATUS_ZB1, sizeof(fr));
  fr[4] = 0xFF; /* mrezni status: nije u mrezi */
  fr[sizeof(fr) - 1] = zb_checksum(&fr[2], sizeof(fr) - 3);
  zb_parser_t p;
  zb_frame_t f;
  zb_status_t st;
  zb_parser_init(&p);
  CHECK_EQ(1, feed(&p, fr, sizeof(fr), &f, NULL));
  CHECK_EQ(1, zb_parse_status(&f, &st));
  CHECK_EQ(0, st.networked);
}

static void test_parse_rx_data(void) {
  zb_parser_t p;
  zb_frame_t f;
  zb_rx_data_t rx;
  zb_parser_init(&p);

  CHECK_EQ(1, feed(&p, RX_ZDRAVO, sizeof(RX_ZDRAVO), &f, NULL));
  CHECK_EQ(1, zb_parse_rx_data(&f, &rx));
  CHECK_EQ(0x475E, rx.src);
  CHECK_EQ(1, rx.port);
  CHECK_EQ(0xD0, rx.signal);
  CHECK_EQ(6, rx.len);
  CHECK(memcmp(rx.payload, "zdravo", 6) == 0);
  CHECK_EQ(0, zb_parse_status(&f, &(zb_status_t){0}));

  /* izvjestaj atributa i status nisu prijenos podataka */
  CHECK_EQ(1, feed(&p, REPORT_LP, sizeof(REPORT_LP), &f, NULL));
  CHECK_EQ(0, zb_parse_rx_data(&f, &rx));
  CHECK_EQ(1, feed(&p, STATUS_ZB1, sizeof(STATUS_ZB1), &f, NULL));
  CHECK_EQ(0, zb_parse_rx_data(&f, &rx));
}

static void test_rx_data_other_cluster_rejected(void) {
  uint8_t fr[sizeof(RX_ZDRAVO)];
  memcpy(fr, RX_ZDRAVO, sizeof(fr));
  fr[10] = 0x06; /* klaster 0xFC06 umjesto 0xFC08 */
  fr[sizeof(fr) - 1] = zb_checksum(&fr[2], sizeof(fr) - 3);
  zb_parser_t p;
  zb_frame_t f;
  zb_rx_data_t rx;
  zb_parser_init(&p);
  CHECK_EQ(1, feed(&p, fr, sizeof(fr), &f, NULL));
  CHECK_EQ(0, zb_parse_rx_data(&f, &rx));
}

static void test_split_chunks(void) {
  /* Most dijeli UART tok na komade od 32 B: sastavljanje ne smije zavisiti od granica. */
  for (size_t cut = 1; cut < sizeof(RX_ZDRAVO); cut++) {
    zb_parser_t p;
    zb_frame_t f = {0};
    zb_parser_init(&p);
    int ok = feed(&p, RX_ZDRAVO, cut, &f, NULL);
    CHECK_EQ(0, ok);
    ok = feed(&p, RX_ZDRAVO + cut, sizeof(RX_ZDRAVO) - cut, &f, NULL);
    CHECK_EQ(1, ok);
  }
}

static void test_back_to_back_and_garbage(void) {
  uint8_t stream[64];
  size_t n = 0;
  const uint8_t junk[] = {0x00, 0xFF, 0x12};
  memcpy(stream + n, junk, sizeof(junk));
  n += sizeof(junk);
  memcpy(stream + n, REPORT_LP, sizeof(REPORT_LP));
  n += sizeof(REPORT_LP);
  memcpy(stream + n, junk, sizeof(junk));
  n += sizeof(junk);
  memcpy(stream + n, RX_ZDRAVO, 23);
  n += 23;
  zb_parser_t p;
  zb_frame_t f;
  zb_parser_init(&p);
  CHECK_EQ(2, feed(&p, stream, n, &f, NULL));
  CHECK_EQ(0x82, f.type);
  CHECK_EQ(0x0F, f.code);
}

static void test_bad_checksum_and_resync(void) {
  uint8_t fr[sizeof(RX_ZDRAVO)];
  memcpy(fr, RX_ZDRAVO, sizeof(fr));
  fr[sizeof(fr) - 1] ^= 0x01; /* pokvaren XOR */
  zb_parser_t p;
  zb_frame_t f;
  int bad = 0;
  zb_parser_init(&p);
  CHECK_EQ(0, feed(&p, fr, sizeof(fr), &f, &bad));
  CHECK_EQ(1, bad);
  /* poslije odbacenog okvira sljedeci ispravan prolazi */
  CHECK_EQ(1, feed(&p, RX_ZDRAVO, sizeof(RX_ZDRAVO), &f, &bad));
}

static void test_bad_length(void) {
  zb_parser_t p;
  zb_frame_t f;
  int bad = 0;
  const uint8_t too_short[] = {0x55, 0x02, 0x00, 0x00};
  const uint8_t too_long[] = {0x55, 0xFF, 0x00};
  zb_parser_init(&p);
  CHECK_EQ(0, feed(&p, too_short, sizeof(too_short), &f, &bad));
  CHECK_EQ(1, bad);
  CHECK_EQ(0, feed(&p, too_long, sizeof(too_long), &f, &bad));
  CHECK_EQ(2, bad);
  CHECK_EQ(1, feed(&p, RX_ZDRAVO, sizeof(RX_ZDRAVO), &f, &bad));
}

static void test_stray_start_byte_needs_reset(void) {
  /* Zalutali 0x55 pred okvirom se cita kao pocetak okvira (0x55 je tada LEN) i guta stvarni okvir.
     Zato firmver resetuje parser kad linija miruje (ZB_PARSER_IDLE_MS u zigbee.c). */
  zb_parser_t p;
  zb_frame_t f;
  const uint8_t stray[] = {0x55};
  zb_parser_init(&p);
  CHECK_EQ(0, feed(&p, stray, 1, &f, NULL));
  CHECK_EQ(0, feed(&p, RX_ZDRAVO, sizeof(RX_ZDRAVO), &f, NULL));
  zb_parser_init(&p);
  CHECK_EQ(1, feed(&p, RX_ZDRAVO, sizeof(RX_ZDRAVO), &f, NULL));
}

static void test_parser_reset_drops_partial(void) {
  zb_parser_t p;
  zb_frame_t f;
  zb_parser_init(&p);
  CHECK_EQ(0, feed(&p, RX_ZDRAVO, 10, &f, NULL)); /* pola okvira, linija zatim miruje */
  zb_parser_init(&p);                              /* pozivalac resetuje parser na tisini */
  CHECK_EQ(1, feed(&p, RX_ZDRAVO, sizeof(RX_ZDRAVO), &f, NULL));
}

static void test_build_status_query(void) {
  uint8_t out[8];
  const uint8_t expect[] = {0x55, 0x03, 0x00, 0x00, 0x00};
  CHECK_EQ(5, zb_build_status_query(out, sizeof(out)));
  CHECK(memcmp(out, expect, 5) == 0);
  CHECK_EQ(0, zb_build_status_query(out, 4));
}

static void test_build_send_data(void) {
  uint8_t out[ZB_SEND_FRAME_MAX];
  size_t n = zb_build_send_data(out, sizeof(out), 0x0000, 1, 1, (const uint8_t *)"zdravo", 6);
  CHECK_EQ(sizeof(SEND_ZDRAVO), n); /* identican okviru koji je prosao izmedju pravih modula */
  CHECK(memcmp(out, SEND_ZDRAVO, sizeof(SEND_ZDRAVO)) == 0);

  /* odrediste zb1 (0x475E, little-endian) i drugi broj okvira */
  n = zb_build_send_data(out, sizeof(out), 0x475E, 1, 7, (const uint8_t *)"AB", 2);
  CHECK_EQ(19, n);
  CHECK_EQ(0x5E, out[5]);
  CHECK_EQ(0x47, out[6]);
  CHECK_EQ(7, out[8]);
  CHECK_EQ(17, out[1]); /* LEN = 15 + 2 */
  CHECK_EQ(zb_checksum(&out[2], n - 3), out[n - 1]);
}

static void test_build_send_data_limits(void) {
  uint8_t out[ZB_SEND_FRAME_MAX];
  uint8_t data[ZB_SEND_MAX + 1];
  memset(data, 'x', sizeof(data));
  CHECK_EQ(0, zb_build_send_data(out, sizeof(out), 0, 1, 1, data, 0));
  CHECK_EQ(0, zb_build_send_data(out, sizeof(out), 0, 1, 1, data, ZB_SEND_MAX + 1));
  CHECK_EQ(17 + ZB_SEND_MAX, zb_build_send_data(out, sizeof(out), 0, 1, 1, data, ZB_SEND_MAX));
  CHECK_EQ(0, zb_build_send_data(out, 20, 0, 1, 1, (const uint8_t *)"zdravo", 6)); /* bafer premalen */
}

static void test_send_roundtrip(void) {
  /* Ono sto se posalje, prijemna strana mora razumjeti istim parserom (bez klastera i izvora, samo okvir). */
  uint8_t out[ZB_SEND_FRAME_MAX];
  size_t n = zb_build_send_data(out, sizeof(out), 0x1234, 1, 3, (const uint8_t *)"T=23.7", 6);
  zb_parser_t p;
  zb_frame_t f;
  zb_parser_init(&p);
  CHECK_EQ(1, feed(&p, out, n, &f, NULL));
  CHECK_EQ(ZB_TYPE_ZCL_SEND, f.type);
  CHECK_EQ(ZB_CODE_ZCL_CMD, f.code);
  CHECK_EQ(18, f.len); /* od moda slanja do zadnjeg korisnog bajta, bez XOR-a */
}

int main(void) {
  test_checksum_and_captured_frames();
  test_parse_status();
  test_status_not_networked();
  test_parse_rx_data();
  test_rx_data_other_cluster_rejected();
  test_split_chunks();
  test_back_to_back_and_garbage();
  test_bad_checksum_and_resync();
  test_bad_length();
  test_stray_start_byte_needs_reset();
  test_parser_reset_drops_partial();
  test_build_status_query();
  test_build_send_data();
  test_build_send_data_limits();
  test_send_roundtrip();
  return MT_RESULT();
}
