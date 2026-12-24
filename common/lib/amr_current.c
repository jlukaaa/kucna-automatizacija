#include "amr_current.h"

#include <stdio.h>

uint16_t amr_mcp3221_decode(const uint8_t raw[2]) {
  return (uint16_t)(((uint16_t)(raw[0] & 0x0Fu) << 8) | raw[1]);
}

int32_t amr_counts_to_ma(uint16_t counts, uint16_t zero_counts) {
  /* (counts - zero) * 5000 * 1000 / (4096 * 100) = (counts - zero) * 50000 / 4096 */
  int32_t num = ((int32_t)counts - (int32_t)zero_counts) * 50000;
  return num >= 0 ? (num + 2048) / 4096 : -((-num + 2048) / 4096);
}

uint32_t amr_power_mw(int32_t ma, uint32_t mv) {
  uint32_t a = (uint32_t)(ma < 0 ? -ma : ma);
  return (uint32_t)(((uint64_t)a * mv + 500u) / 1000u);
}

void amr_avg_reset(amr_avg_t *a) {
  a->sum = 0;
  a->count = 0;
}

void amr_avg_add(amr_avg_t *a, uint16_t counts) {
  if (a->count < UINT16_MAX) {
    a->sum += counts;
    a->count++;
  }
}

uint16_t amr_avg_value(const amr_avg_t *a) {
  if (a->count == 0) {
    return 0;
  }
  return (uint16_t)((a->sum + a->count / 2u) / a->count);
}

int amr_format_milli(int32_t milli, uint8_t decimals, char *buf, uint16_t size) {
  if (decimals < 1 || decimals > 3 || buf == 0 || size == 0) {
    return 0;
  }
  uint32_t div = decimals == 1 ? 100u : decimals == 2 ? 10u : 1u;
  int neg = milli < 0;
  uint32_t v = (uint32_t)(neg ? -milli : milli);
  v = (v + div / 2u) / div; /* zaokruzi na trazeni broj decimala */
  uint32_t scale = decimals == 1 ? 10u : decimals == 2 ? 100u : 1000u;
  int n = snprintf(buf, size, "%s%lu.%0*lu", (neg && v) ? "-" : "", (unsigned long)(v / scale), (int)decimals,
                   (unsigned long)(v % scale));
  if (n < 0 || n >= (int)size) {
    buf[0] = 0;
    return 0;
  }
  return n;
}
