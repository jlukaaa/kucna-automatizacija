#include <stdint.h>
#include <string.h>

#include "minitest.h"
#include "pwm_util.h"

static int parse(const char *s, uint8_t *out) {
  return parse_percent((const uint8_t *)s, (uint16_t)strlen(s), out);
}

static void test_duty_ticks(void) {
  CHECK_EQ(0, pwm_duty_ticks(0, 3360));
  CHECK_EQ(1680, pwm_duty_ticks(50, 3360));
  CHECK_EQ(3360, pwm_duty_ticks(100, 3360));
  CHECK_EQ(3360, pwm_duty_ticks(200, 3360)); /* iznad 100 se svodi na 100 */
  CHECK_EQ(33, pwm_duty_ticks(1, 3360));     /* 33.6 zaokruzeno nadolje */
  CHECK_EQ(0, pwm_duty_ticks(100, 0));
}

static void test_parse_ok(void) {
  uint8_t v = 99;
  CHECK_EQ(1, parse("0", &v));
  CHECK_EQ(0, v);
  CHECK_EQ(1, parse("75", &v));
  CHECK_EQ(75, v);
  CHECK_EQ(1, parse("100", &v));
  CHECK_EQ(100, v);
  CHECK_EQ(1, parse("150", &v)); /* iznad 100 se svodi na 100 */
  CHECK_EQ(100, v);
  CHECK_EQ(1, parse("007", &v));
  CHECK_EQ(7, v);
}

static void test_parse_errors(void) {
  uint8_t v = 42;
  CHECK_EQ(0, parse("", &v));
  CHECK_EQ(0, parse("abc", &v));
  CHECK_EQ(0, parse("1x", &v));
  CHECK_EQ(0, parse("-5", &v));
  CHECK_EQ(0, parse("1000", &v)); /* predugo */
  CHECK_EQ(0, parse(" 5", &v));
  CHECK_EQ(42, v);                /* greska ne mijenja rezultat */
}

int main(void) {
  test_duty_ticks();
  test_parse_ok();
  test_parse_errors();
  return MT_RESULT();
}
