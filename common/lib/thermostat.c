#include "thermostat.h"

void thermostat_init(thermostat_t *t, int32_t target_mC, int32_t hyst_mC, int32_t max_mC, uint32_t min_on_ms,
                     uint32_t min_off_ms, uint32_t max_on_ms) {
  t->hyst_mC = hyst_mC;
  t->max_mC = max_mC;
  t->min_on_ms = min_on_ms;
  t->min_off_ms = min_off_ms;
  t->max_on_ms = max_on_ms;
  t->inhibit = 0;
  t->enabled = 0; /* poslije pokretanja uvijek iskljuceno, dok ga korisnik ne ukljuci */
  t->relay = 0;
  t->switched_once = 0;
  t->t_switch = 0;
  t->target_mC = 0;
  thermostat_set_target(t, target_mC);
}

void thermostat_set_target(thermostat_t *t, int32_t target_mC) {
  if (target_mC < THERMOSTAT_TARGET_MIN_MC) {
    target_mC = THERMOSTAT_TARGET_MIN_MC;
  }
  if (target_mC > THERMOSTAT_TARGET_MAX_MC) {
    target_mC = THERMOSTAT_TARGET_MAX_MC;
  }
  t->target_mC = target_mC;
}

static void set_relay(thermostat_t *t, uint32_t now, int on) {
  t->relay = (uint8_t)(on != 0);
  t->t_switch = now;
  t->switched_once = 1;
}

int thermostat_update(thermostat_t *t, uint32_t now, int temp_valid, int32_t temp_mC) {
  if (!t->enabled || t->inhibit || !temp_valid || temp_mC >= t->max_mC) {
    if (t->relay) {
      set_relay(t, now, 0); /* zastite djeluju odmah */
    }
    return t->relay;
  }
  uint32_t since = now - t->t_switch; /* radi i kad brojac predje preko 2^32 */
  if (t->relay) {
    if (since >= t->max_on_ms) {
      set_relay(t, now, 0);
    } else if (temp_mC >= t->target_mC && since >= t->min_on_ms) {
      set_relay(t, now, 0);
    }
  } else if (temp_mC <= t->target_mC - t->hyst_mC && (!t->switched_once || since >= t->min_off_ms)) {
    set_relay(t, now, 1);
  }
  return t->relay;
}

int thermostat_parse_temp(const uint8_t *text, uint16_t len, int32_t *out_mC) {
  if (len == 0 || len > 6) {
    return 0;
  }
  uint16_t i = 0;
  int32_t whole = 0;
  uint16_t whole_digits = 0;
  while (i < len && text[i] >= '0' && text[i] <= '9') {
    whole = whole * 10 + (text[i] - '0');
    whole_digits++;
    i++;
  }
  if (whole_digits == 0 || whole_digits > 2) {
    return 0;
  }
  int32_t frac = 0;
  if (i < len) {
    if (text[i] != '.' && text[i] != ',') {
      return 0;
    }
    i++;
    uint16_t frac_digits = 0;
    int32_t scale = 100; /* prva decimala = 100 mC, druga = 10 mC */
    while (i < len && text[i] >= '0' && text[i] <= '9') {
      if (frac_digits >= 2) {
        return 0;
      }
      frac += (text[i] - '0') * scale;
      scale /= 10;
      frac_digits++;
      i++;
    }
    if (frac_digits == 0 || i != len) {
      return 0;
    }
  }
  int32_t mC = whole * 1000 + frac;
  if (mC < THERMOSTAT_TARGET_MIN_MC) {
    mC = THERMOSTAT_TARGET_MIN_MC;
  }
  if (mC > THERMOSTAT_TARGET_MAX_MC) {
    mC = THERMOSTAT_TARGET_MAX_MC;
  }
  *out_mC = mC;
  return 1;
}

void cooler_init(cooler_t *c, int32_t hyst_mC) {
  c->hyst_mC = hyst_mC;
  c->enabled = 0;
  c->on = 0;
}

int cooler_update(cooler_t *c, int temp_valid, int32_t temp_mC, int32_t target_mC) {
  if (!c->enabled || !temp_valid) {
    c->on = 0;
  } else if (temp_mC >= target_mC + c->hyst_mC) {
    c->on = 1;
  } else if (temp_mC <= target_mC) {
    c->on = 0;
  }
  return c->on;
}
