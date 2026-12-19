#include "pwm_util.h"

uint32_t pwm_duty_ticks(uint8_t pct, uint32_t period_ticks) {
  if (pct > 100) {
    pct = 100;
  }
  return (uint32_t)(((uint64_t)period_ticks * pct) / 100u);
}

int parse_percent(const uint8_t *text, uint16_t len, uint8_t *out) {
  if (len == 0 || len > 3) {
    return 0;
  }
  unsigned v = 0;
  for (uint16_t i = 0; i < len; i++) {
    if (text[i] < '0' || text[i] > '9') {
      return 0;
    }
    v = v * 10u + (unsigned)(text[i] - '0');
  }
  *out = (uint8_t)(v > 100u ? 100u : v);
  return 1;
}
