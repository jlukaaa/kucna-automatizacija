#include <stdint.h>
#include "amr_current.h"
#include "minitest.h"

static void test_decode(void) {
  const uint8_t a[2] = {0x08, 0x00};
  const uint8_t b[2] = {0xFF, 0xFF}; /* gornja 4 bita se ignorisu */
  const uint8_t c[2] = {0x00, 0x2A};
  CHECK_EQ(2048, amr_mcp3221_decode(a));
  CHECK_EQ(4095, amr_mcp3221_decode(b));
  CHECK_EQ(42, amr_mcp3221_decode(c));
}

static void test_counts_to_ma(void) {
  CHECK_EQ(0, amr_counts_to_ma(2048, 2048));
  CHECK_EQ(12, amr_counts_to_ma(2049, 2048));    /* 1 korak ADC-a = 12,2 mA */
  CHECK_EQ(1001, amr_counts_to_ma(2130, 2048));  /* 82 koraka ~ 1 A */
  CHECK_EQ(-1001, amr_counts_to_ma(1966, 2048)); /* suprotan smjer */
  CHECK_EQ(806, amr_counts_to_ma(2101, 2035));   /* grijac ~0,8 A, nula izmjerena na 2035 */
  CHECK_EQ(24988, amr_counts_to_ma(4095, 2048)); /* kraj opsega ADC-a */
}

static void test_power(void) {
  CHECK_EQ(9672, amr_power_mw(806, 12000));
  CHECK_EQ(9672, amr_power_mw(-806, 12000));
  CHECK_EQ(0, amr_power_mw(0, 12000));
}

static void test_avg(void) {
  amr_avg_t a;
  amr_avg_reset(&a);
  CHECK_EQ(0, amr_avg_value(&a));
  amr_avg_add(&a, 2048);
  amr_avg_add(&a, 2049);
  CHECK_EQ(2049, amr_avg_value(&a)); /* 2048,5 se zaokruzuje navise */
  amr_avg_add(&a, 2046);
  CHECK_EQ(2048, amr_avg_value(&a));
  amr_avg_reset(&a);
  CHECK_EQ(0, a.count);
}

static void test_format(void) {
  char b[16];
  CHECK_EQ(5, amr_format_milli(812, 3, b, sizeof b));
  CHECK_STR("0.812", b);
  amr_format_milli(-50, 3, b, sizeof b);
  CHECK_STR("-0.050", b);
  amr_format_milli(9672, 1, b, sizeof b);
  CHECK_STR("9.7", b);
  amr_format_milli(-4, 2, b, sizeof b); /* zaokruzi se na nulu, bez minusa */
  CHECK_STR("0.00", b);
  amr_format_milli(0, 3, b, sizeof b);
  CHECK_STR("0.000", b);
  CHECK_EQ(0, amr_format_milli(812, 3, b, 4)); /* premali bafer */
  CHECK_EQ(0, amr_format_milli(812, 4, b, sizeof b));
}

int main(void) {
  test_decode();
  test_counts_to_ma();
  test_power();
  test_avg();
  test_format();
  return MT_RESULT();
}
