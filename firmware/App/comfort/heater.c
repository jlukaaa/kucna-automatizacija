#include "heater.h"

#include "climate.h"
#include "main.h"
#include "thermostat.h"

/*
 * Cilj 22 C, histereza 0,5 C (pojas cilj +- 0,5 C), sigurnosna granica 40 C, najkrace 10 s uklj. i isklj.,
 * najduze 30 min neprekidno. Mali grijac (par vati) ne treba duze pauze; relej ima oko 100000 prekida.
 */
#define HEATER_DEFAULT_TARGET_MC 22000
#define HEATER_HYST_MC 500
#define HEATER_MAX_MC 40000
#define HEATER_MIN_ON_MS 10000u
#define HEATER_MIN_OFF_MS 10000u
#define HEATER_MAX_ON_MS 1800000u

#define HEATER_PUB_ALL (HEATER_PUB_ENABLED | HEATER_PUB_TARGET | HEATER_PUB_RELAY | HEATER_PUB_COOLING)

static thermostat_t th;
static cooler_t cool;
static uint8_t cool_last;
static uint8_t pub_mask;

static void drive(int on) {
  HEATER_PORT->BSRR = on ? (uint32_t)HEATER_PIN : ((uint32_t)HEATER_PIN << 16);
}

void heater_init(void) {
  thermostat_init(&th, HEATER_DEFAULT_TARGET_MC, HEATER_HYST_MC, HEATER_MAX_MC, HEATER_MIN_ON_MS, HEATER_MIN_OFF_MS,
                  HEATER_MAX_ON_MS);
  __HAL_RCC_GPIOD_CLK_ENABLE();
  drive(0); /* prvo nivo, pa izlaz: relej ne smije kratko kliknuti */
  GPIO_InitTypeDef g = {0};
  g.Pin = HEATER_PIN;
  g.Mode = GPIO_MODE_OUTPUT_PP;
  g.Pull = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(HEATER_PORT, &g);
  cooler_init(&cool, HEATER_HYST_MC);
  cool_last = 0;
  pub_mask = HEATER_PUB_ALL;
}

void heater_process(uint32_t now) {
  int32_t temp_mC;
  uint32_t rh_milli;
  int valid = climate_get(&temp_mC, &rh_milli);
  uint8_t before = th.relay;
  cooler_update(&cool, valid, valid ? temp_mC : 0, th.target_mC);
  th.inhibit = cool.on; /* dok ventilator hladi, grijac je iskljucen (odmah, bez cekanja) */
  thermostat_update(&th, now, valid, valid ? temp_mC : 0);
  if (th.relay != before) {
    pub_mask |= HEATER_PUB_RELAY;
  }
  drive(th.relay);
}

void heater_set_enabled(int on) {
  th.enabled = (uint8_t)(on != 0);
  pub_mask |= HEATER_PUB_ENABLED;
}

int heater_set_target_text(const uint8_t *text, uint16_t len) {
  int32_t mC;
  if (!thermostat_parse_temp(text, len, &mC)) {
    return 0;
  }
  thermostat_set_target(&th, mC);
  pub_mask |= HEATER_PUB_TARGET;
  return 1;
}

void heater_set_target_mC(int32_t mC) {
  thermostat_set_target(&th, mC);
  pub_mask |= HEATER_PUB_TARGET;
}

int heater_enabled(void) { return th.enabled; }
int heater_relay(void) { return th.relay; }
int32_t heater_target_mC(void) { return th.target_mC; }

uint8_t heater_pub_pending(void) { return pub_mask; }
void heater_pub_done(uint8_t mask) { pub_mask &= (uint8_t)~mask; }
void heater_pub_all(void) { pub_mask = HEATER_PUB_ALL; }

void heater_set_cooling(int on) {
  cool.enabled = (uint8_t)(on != 0);
  pub_mask |= HEATER_PUB_COOLING;
}

int heater_cooling_enabled(void) { return cool.enabled; }

int heater_cool_changed(int *on) {
  if (cool.on == cool_last) {
    return 0;
  }
  cool_last = cool.on;
  *on = cool.on;
  return 1;
}
