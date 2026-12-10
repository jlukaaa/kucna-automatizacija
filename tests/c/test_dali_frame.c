#include <stdint.h>

#include "dali_frame.h"
#include "minitest.h"

/* Dekodira nivoe nazad u bitove: 17 bita Manchestera + 4 poluperiode mirovanja. */
static int decode(const uint8_t *lv, uint8_t *addr, uint8_t *data) {
  uint32_t v = 0;
  for (int i = 0; i < 17; i++) {
    uint8_t a = lv[2 * i], b = lv[2 * i + 1];
    if (a == b) {
      return 0; /* nema ivice usred bita: nije Manchester */
    }
    v = (v << 1) | (b ? 1u : 0u); /* rastuca ivica = 1 */
  }
  if ((v >> 16) != 1) {
    return 0; /* start bit mora biti 1 */
  }
  *addr = (uint8_t)((v >> 8) & 0xFF);
  *data = (uint8_t)(v & 0xFF);
  return 1;
}

static void test_addresses(void) {
  CHECK_EQ(0x00, dali_addr_short(0, 0));
  CHECK_EQ(0x01, dali_addr_short(0, 1));
  CHECK_EQ(0x7E, dali_addr_short(63, 0));
  CHECK_EQ(0x7F, dali_addr_short(63, 1));
  CHECK_EQ(0x80, dali_addr_group(0, 0));
  CHECK_EQ(0x81, dali_addr_group(0, 1));
  CHECK_EQ(0x9F, dali_addr_group(15, 1));
  /* maskiranje van opsega */
  CHECK_EQ(dali_addr_short(1, 0), dali_addr_short(65, 0));
}

static void test_known_frame(void) {
  uint8_t lv[DALI_HALF_BITS];
  CHECK_EQ(DALI_HALF_BITS, dali_encode_forward(0xFE, 0x80, lv));
  /* start bit 1: nisko, visoko */
  CHECK_EQ(0, lv[0]);
  CHECK_EQ(1, lv[1]);
  /* prvi bit adrese 0xFE je 1 -> nisko, visoko */
  CHECK_EQ(0, lv[2]);
  CHECK_EQ(1, lv[3]);
  /* zadnji bit naredbe 0x80 je 0 -> visoko, nisko */
  CHECK_EQ(1, lv[30]);
  CHECK_EQ(0, lv[31]);
  /* stop bitovi: mirna linija (visoko) 4 poluperiode */
  for (int i = 34; i < 38; i++) {
    CHECK_EQ(1, lv[i]);
  }
}

static void test_roundtrip(void) {
  uint8_t lv[DALI_HALF_BITS], a, d;
  for (int addr = 0; addr < 256; addr += 5) {
    for (int data = 0; data < 256; data += 7) {
      CHECK_EQ(DALI_HALF_BITS, dali_encode_forward((uint8_t)addr, (uint8_t)data, lv));
      CHECK(decode(lv, &a, &d));
      CHECK_EQ(addr, a);
      CHECK_EQ(data, d);
    }
  }
}

static void test_duration(void) {
  /* 38 poluperioda * 417 us ~ 15.85 ms (protokol: 38 Te = 15.83 ms) */
  CHECK_NEAR(15830, DALI_HALF_BITS * 417, 50);
}

static void test_null(void) { CHECK_EQ(0, dali_encode_forward(0, 0, NULL)); }

static void test_percent(void) {
  CHECK_EQ(0, dali_percent_to_level(0));
  CHECK_EQ(1, dali_percent_to_level(1));
  CHECK_EQ(254, dali_percent_to_level(100));
  CHECK_EQ(254, dali_percent_to_level(255));
  /* monotono rastuce */
  uint8_t prev = 0;
  for (int p = 1; p <= 100; p++) {
    uint8_t l = dali_percent_to_level((uint8_t)p);
    CHECK(l >= prev);
    CHECK(l >= 1 && l <= 254);
    prev = l;
  }
}

int main(void) {
  test_addresses();
  test_known_frame();
  test_roundtrip();
  test_duration();
  test_null();
  test_percent();
  return MT_RESULT();
}
