#include "hex_util.h"

static int hex_val(uint8_t c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'A' && c <= 'F') {
    return c - 'A' + 10;
  }
  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }
  return -1;
}

int hex_parse(const uint8_t *text, uint16_t len, uint8_t *out, uint16_t max) {
  int count = 0;
  int hi = -1; /* prva cifra para, -1 = nema */
  for (uint16_t i = 0; i < len; i++) {
    uint8_t c = text[i];
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      if (hi >= 0) {
        return -1; /* razmak usred bajta */
      }
      continue;
    }
    int v = hex_val(c);
    if (v < 0) {
      return -1;
    }
    if (hi < 0) {
      hi = v;
    } else {
      if (count >= max) {
        return -1;
      }
      out[count++] = (uint8_t)((hi << 4) | v);
      hi = -1;
    }
  }
  return hi >= 0 ? -1 : count;
}

size_t hex_dump(char *dst, size_t cap, const uint8_t *data, uint8_t n) {
  static const char digits[] = "0123456789ABCDEF";
  /* n bajta: 3*n (heks + razmak, bez zadnjeg razmaka: 3n-1) + 3 (" | ") + n teksta + NUL */
  size_t need = (n == 0) ? 1 : (size_t)n * 3 - 1 + 3 + n + 1;
  if (cap == 0) {
    return 0;
  }
  if (cap < need) {
    dst[0] = '\0';
    return 0;
  }
  size_t p = 0;
  for (uint8_t i = 0; i < n; i++) {
    if (i) {
      dst[p++] = ' ';
    }
    dst[p++] = digits[data[i] >> 4];
    dst[p++] = digits[data[i] & 0x0F];
  }
  if (n) {
    dst[p++] = ' ';
    dst[p++] = '|';
    dst[p++] = ' ';
    for (uint8_t i = 0; i < n; i++) {
      dst[p++] = (data[i] >= 0x20 && data[i] < 0x7F) ? (char)data[i] : '.';
    }
  }
  dst[p] = '\0';
  return p;
}
