#include <stdint.h>

#include "minitest.h"
#include "sensor_math.h"

static void test_vsense(void) {
  CHECK_EQ(0, sm_adc_to_vsense_uv(0, 3300));
  CHECK_EQ(3300000, sm_adc_to_vsense_uv(4095, 3300));
  CHECK_EQ(3000000, sm_adc_to_vsense_uv(4095, 3000));
  /* vrijednost iznad 12 bita se ogranicava */
  CHECK_EQ(3300000, sm_adc_to_vsense_uv(65535, 3300));
}

static void test_temperature(void) {
  /* 760 mV -> 25 C (raw 943 pri 3.3 V je 759.9 mV) */
  CHECK_NEAR(25000, sm_temp_mC_from_adc(943, 3300), 100);
  /* +2.5 mV po stepenu: 1 LSB = 0.806 mV = 0.32 C */
  int32_t t0 = sm_temp_mC_from_adc(943, 3300);
  int32_t t1 = sm_temp_mC_from_adc(944, 3300);
  CHECK_NEAR(322, t1 - t0, 5);
  /* granice */
  CHECK_EQ(-279000, sm_temp_mC_from_adc(0, 3300));
  CHECK_EQ(1041000, sm_temp_mC_from_adc(4095, 3300));
  /* drugi VREF mijenja rezultat */
  CHECK(sm_temp_mC_from_adc(943, 3000) != sm_temp_mC_from_adc(943, 3300));
}

static void test_format(void) {
  char b[24];
  CHECK_EQ(6, sm_format_milli(b, sizeof(b), 23456));
  CHECK_STR("23.456", b);
  sm_format_milli(b, sizeof(b), 25000);
  CHECK_STR("25.000", b);
  sm_format_milli(b, sizeof(b), 5);
  CHECK_STR("0.005", b);
  sm_format_milli(b, sizeof(b), 0);
  CHECK_STR("0.000", b);
  sm_format_milli(b, sizeof(b), -500);
  CHECK_STR("-0.500", b);
  sm_format_milli(b, sizeof(b), -12345);
  CHECK_STR("-12.345", b);
  sm_format_milli(b, sizeof(b), INT32_MIN);
  CHECK_STR("-2147483.648", b);
}

static void test_format_truncation(void) {
  char b[4];
  /* kao snprintf: vraca potrebnu duzinu, a bafer je uvijek zavrsen nulom */
  CHECK_EQ(6, sm_format_milli(b, sizeof(b), 23456));
  CHECK_STR("23.", b);
}

int main(void) {
  test_vsense();
  test_temperature();
  test_format();
  test_format_truncation();
  return MT_RESULT();
}
