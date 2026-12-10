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

static void test_vref(void) {
  /* VREFINT 1.21 V pri VREF+ 3.3 V daje raw ~1502 */
  CHECK_NEAR(3300, sm_vref_mv_from_vrefint(1502), 5);
  /* pri VREF+ 2.048 V raw je ~2420 */
  CHECK_NEAR(2048, sm_vref_mv_from_vrefint(2420), 5);
  CHECK_EQ(0, sm_vref_mv_from_vrefint(0));
  /* temperatura s izmjerenim VREF+ ostaje u razumnom rasponu */
  CHECK_NEAR(25000, sm_temp_mC_from_adc(1520, 2048), 300);
}

static void test_hs3001(void) {
  int32_t t;
  uint32_t rh;
  /* donja granica: sve nule -> -40 C, 0 %RH */
  const uint8_t lo[4] = {0x00, 0x00, 0x00, 0x00};
  CHECK_EQ(1, sm_hs3001_decode(lo, &t, &rh));
  CHECK_EQ(-40000, t);
  CHECK_EQ(0, rh);
  /* gornja granica: 14 jedinica -> +125 C, 100 %RH (nizi bitovi temperature se ignorisu) */
  const uint8_t hi[4] = {0x3F, 0xFF, 0xFF, 0xFF};
  CHECK_EQ(1, sm_hs3001_decode(hi, &t, &rh));
  CHECK_EQ(125000, t);
  CHECK_EQ(100000, rh);
  /* 25 C: raw = (25+40)/165*16383 = 6454 (lijevo poravnato, <<2 = 0x64D8); 50 %RH: raw 8192 = 0x2000 */
  const uint8_t mid[4] = {0x20, 0x00, 0x64, 0xD8};
  CHECK_EQ(1, sm_hs3001_decode(mid, &t, &rh));
  CHECK_NEAR(25000, t, 20);
  CHECK_NEAR(50000, rh, 20);
  /* nizi bitovi temperature (1:0) ne mijenjaju rezultat */
  const uint8_t mid2[4] = {0x20, 0x00, 0x64, 0xDB};
  int32_t t2;
  uint32_t rh2;
  CHECK_EQ(1, sm_hs3001_decode(mid2, &t2, &rh2));
  CHECK_EQ(t, t2);
  /* status bitovi 15:14 razliciti od nule = nevazeci podatak, izlaz se ne dira */
  const uint8_t stale[4] = {0x60, 0x00, 0x64, 0xD8};
  t = 7;
  rh = 7;
  CHECK_EQ(0, sm_hs3001_decode(stale, &t, &rh));
  CHECK_EQ(7, t);
  CHECK_EQ(7, rh);
  const uint8_t status_hi[4] = {0xC0, 0x00, 0x64, 0xD8};
  CHECK_EQ(0, sm_hs3001_decode(status_hi, &t, &rh));
}

static void test_veml6035(void) {
  CHECK_EQ(0, sm_veml6035_lux_milli(0));
  CHECK_EQ(102, sm_veml6035_lux_milli(1));
  /* 1480 odbiraka * 0.1024 = 151.552 lx */
  CHECK_NEAR(151552, sm_veml6035_lux_milli(1480), 1);
  /* maksimum 16 bita: oko 6710 lx */
  CHECK_NEAR(6710000, sm_veml6035_lux_milli(65535), 1000);
}

int main(void) {
  test_vsense();
  test_temperature();
  test_format();
  test_format_truncation();
  test_vref();
  test_hs3001();
  test_veml6035();
  return MT_RESULT();
}
