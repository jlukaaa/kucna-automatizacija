#include <stdint.h>
#include <string.h>

#include "hex_util.h"
#include "minitest.h"

static int parse(const char *s, uint8_t *out, uint16_t max) {
  return hex_parse((const uint8_t *)s, (uint16_t)strlen(s), out, max);
}

static void test_parse_ok(void) {
  uint8_t b[8];
  CHECK_EQ(3, parse("FE 01 0a", b, sizeof(b)));
  CHECK_EQ(0xFE, b[0]);
  CHECK_EQ(0x01, b[1]);
  CHECK_EQ(0x0A, b[2]);
  CHECK_EQ(3, parse("FE010A", b, sizeof(b)));
  CHECK_EQ(0x0A, b[2]);
  CHECK_EQ(2, parse("  00\tff\r\n", b, sizeof(b)));
  CHECK_EQ(0xFF, b[1]);
  CHECK_EQ(0, parse("", b, sizeof(b)));
  CHECK_EQ(0, parse("   ", b, sizeof(b)));
}

static void test_parse_errors(void) {
  uint8_t b[2];
  CHECK_EQ(-1, parse("F", b, sizeof(b)));        /* neparan broj cifara */
  CHECK_EQ(-1, parse("FE 0", b, sizeof(b)));
  CHECK_EQ(-1, parse("F E", b, sizeof(b)));      /* razmak usred bajta */
  CHECK_EQ(-1, parse("GG", b, sizeof(b)));       /* nije heks */
  CHECK_EQ(-1, parse("0x01", b, sizeof(b)));
  CHECK_EQ(-1, parse("01 02 03", b, sizeof(b))); /* vise od max */
  CHECK_EQ(2, parse("01 02", b, sizeof(b)));     /* tacno max */
}

static void test_dump(void) {
  char out[64];
  const uint8_t d[] = {0x48, 0x65, 0x6C, 0x00, 0xFF};
  CHECK_EQ(strlen("48 65 6C 00 FF | Hel.."), hex_dump(out, sizeof(out), d, 5));
  CHECK_EQ(0, strcmp(out, "48 65 6C 00 FF | Hel.."));
  CHECK_EQ(0, hex_dump(out, sizeof(out), d, 0));
  CHECK_EQ(0, out[0]);
  CHECK_EQ(strlen("41 | A"), hex_dump(out, sizeof(out), (const uint8_t *)"A", 1));
  CHECK_EQ(0, strcmp(out, "41 | A"));
}

static void test_dump_small_buffer(void) {
  char out[8];
  const uint8_t d[] = {0x41, 0x42};
  memset(out, 'x', sizeof(out));
  CHECK_EQ(0, hex_dump(out, 8, d, 2)); /* treba 3*2-1+3+2+1 = 11 */
  CHECK_EQ(0, out[0]);
  CHECK_EQ(0, hex_dump(out, 0, d, 2));
  char ok[11];
  CHECK_EQ(10, hex_dump(ok, sizeof(ok), d, 2)); /* "41 42 | AB" */
  CHECK_EQ(0, strcmp(ok, "41 42 | AB"));
}

int main(void) {
  test_parse_ok();
  test_parse_errors();
  test_dump();
  test_dump_small_buffer();
  return MT_RESULT();
}
