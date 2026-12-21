/*
 * Modul energija (energetska efikasnost, zonsko grijanje).
 * MQTT namespace: energija/, uniq_id prefiks: energija_ (vidi docs/mqtt-contract.md).
 *
 * Sadrzi:
 *  - probni senzor uptime (kostur, #20);
 *  - Relay 3 click (#56): dva releja kao prekidaci u HA. Relej 1 je grijac, relej 2 rezerva.
 *    Pinovi RELAY1 (PE15) i RELAY2 (PD7) su u CubeMX-u (komfor.ioc), pocetno stanje Low = iskljuceno.
 *  - Motion click (#57): PIR senzor prisustva. Izlaz BISS0001 na PIR_OUT (PD2, socket 3 INT),
 *    ukljucenje senzora na PIR_EN (PB4, socket 3 CS). U HA binary_sensor "Prisustvo".
 */
#include "energy.h"

#include <stdio.h>
#include <string.h>

#include "main.h"
#include "mqtt_app.h"

#define ENERGY_STATUS "energija/status"
#define ENERGY_UPTIME "energija/ploca/uptime/state"
#define RELE1_SET "energija/rele1/stanje/set"
#define RELE1_STATE "energija/rele1/stanje/state"
#define RELE2_SET "energija/rele2/stanje/set"
#define RELE2_STATE "energija/rele2/stanje/state"
#define PRISUSTVO "energija/soba/prisustvo/state"
#define PUB_PERIOD_MS 10000u
#define PIR_POLL_MS 50u    /* koliko cesto se cita izlaz senzora */
#define PIR_STABLE_MS 200u /* promjena se prihvata tek kad traje ovoliko (zastita od smetnji) */

/* Discovery JSON je pisan doslovno (bez makroa u stringu), jer tests/py cita topice iz izvornog koda.
 * Topic + payload moraju stati u lwIP MQTT bafer od 256 B. */
#define CFG_UPTIME "{\"name\":\"Uptime\",\"uniq_id\":\"energija_uptime\"," \
                   "\"stat_t\":\"energija/ploca/uptime/state\",\"unit_of_meas\":\"s\"," \
                   "\"avty_t\":\"energija/status\"," \
                   "\"dev\":{\"ids\":[\"energija\"],\"name\":\"STM32 energija\"}}"
#define CFG_RELE1 "{\"name\":\"Grijac\",\"uniq_id\":\"energija_rele1\"," \
                  "\"cmd_t\":\"energija/rele1/stanje/set\",\"stat_t\":\"energija/rele1/stanje/state\"," \
                  "\"avty_t\":\"energija/status\",\"dev\":{\"ids\":[\"energija\"]}}"
#define CFG_RELE2 "{\"name\":\"Rele 2\",\"uniq_id\":\"energija_rele2\"," \
                  "\"cmd_t\":\"energija/rele2/stanje/set\",\"stat_t\":\"energija/rele2/stanje/state\"," \
                  "\"avty_t\":\"energija/status\",\"dev\":{\"ids\":[\"energija\"]}}"
#define CFG_PIR "{\"name\":\"Prisustvo\",\"uniq_id\":\"energija_prisustvo\",\"dev_cla\":\"motion\"," \
                "\"stat_t\":\"energija/soba/prisustvo/state\"," \
                "\"avty_t\":\"energija/status\",\"dev\":{\"ids\":[\"energija\"]}}"

static const mqtt_discovery_t discovery[] = {
    {"homeassistant/sensor/energija_uptime/config", CFG_UPTIME},
    {"homeassistant/switch/energija_rele1/config", CFG_RELE1},
    {"homeassistant/switch/energija_rele2/config", CFG_RELE2},
    {"homeassistant/binary_sensor/energija_prisustvo/config", CFG_PIR},
};

static const char *const subscriptions[] = {
    RELE1_SET,
    RELE2_SET,
};

/* Sta jos treba objaviti. Objavljuje se jedna poruka po prolazu petlje, a bit se brise
 * tek kad objava uspije (izlazni bafer MQTT-a je mali). */
#define PEND_STATUS (1u << 0)
#define PEND_RELE1 (1u << 1)
#define PEND_RELE2 (1u << 2)
#define PEND_PIR (1u << 3)
static uint8_t pending;

typedef struct {
  GPIO_TypeDef *port;
  uint16_t pin;
  const char *state_topic;
  uint8_t pend_bit;
} relay_t;

static const relay_t relays[] = {
    {RELAY1_GPIO_Port, RELAY1_Pin, RELE1_STATE, PEND_RELE1},
    {RELAY2_GPIO_Port, RELAY2_Pin, RELE2_STATE, PEND_RELE2},
};
#define RELAY_COUNT (sizeof(relays) / sizeof(relays[0]))

/* Prisustvo: prihvaceno stanje i kandidat za promjenu (vidi pir_poll). */
static uint8_t pir_state;
static uint8_t pir_candidate;
static uint32_t pir_candidate_since;

static void energy_init(void) {
  for (size_t i = 0; i < RELAY_COUNT; i++) {
    HAL_GPIO_WritePin(relays[i].port, relays[i].pin, GPIO_PIN_RESET); /* releji iskljuceni */
  }
  HAL_GPIO_WritePin(PIR_EN_GPIO_Port, PIR_EN_Pin, GPIO_PIN_SET); /* PIR ukljucen */
  pir_state = HAL_GPIO_ReadPin(PIR_OUT_GPIO_Port, PIR_OUT_Pin) == GPIO_PIN_SET;
  pir_candidate = pir_state;
}

/* Cita izlaz PIR-a i prihvata promjenu tek kad je stabilna PIR_STABLE_MS.
 * Radi i kad MQTT nije spojen, pa je stanje uvijek tacno; objava ide preko pending. */
static void pir_poll(uint32_t now) {
  static uint32_t t_poll;
  if (now - t_poll < PIR_POLL_MS) {
    return;
  }
  t_poll = now;

  uint8_t raw = HAL_GPIO_ReadPin(PIR_OUT_GPIO_Port, PIR_OUT_Pin) == GPIO_PIN_SET;
  if (raw != pir_candidate) {
    pir_candidate = raw;
    pir_candidate_since = now;
  } else if (raw != pir_state && now - pir_candidate_since >= PIR_STABLE_MS) {
    pir_state = raw;
    pending |= PEND_PIR;
  }
}

static void energy_on_ready(void) {
  /* Dostupnost: zajednicki klijent ima LWT samo na komfor/status (#37), pa energija
   * po svakoj konekciji sama objavljuje "online" na svoj status topic. */
  pending = PEND_STATUS | PEND_RELE1 | PEND_RELE2 | PEND_PIR;
}

static int publish_one_pending(void) {
  if (pending & PEND_STATUS) {
    if (mqtt_app_publish(ENERGY_STATUS, "online", 1)) {
      pending &= (uint8_t)~PEND_STATUS;
    }
    return 1;
  }
  for (size_t i = 0; i < RELAY_COUNT; i++) {
    if (pending & relays[i].pend_bit) {
      int on = HAL_GPIO_ReadPin(relays[i].port, relays[i].pin) == GPIO_PIN_SET;
      if (mqtt_app_publish(relays[i].state_topic, on ? "ON" : "OFF", 1)) {
        pending &= (uint8_t)~relays[i].pend_bit;
      }
      return 1;
    }
  }
  if (pending & PEND_PIR) {
    if (mqtt_app_publish(PRISUSTVO, pir_state ? "ON" : "OFF", 1)) {
      pending &= (uint8_t)~PEND_PIR;
    }
    return 1;
  }
  return 0;
}

static void energy_process(uint32_t now) {
  static uint32_t t_pub;

  pir_poll(now);
  if (!mqtt_app_ready()) {
    return;
  }
  if (publish_one_pending()) {
    return; /* jedna objava po prolazu */
  }
  if (now - t_pub >= PUB_PERIOD_MS) {
    char b[16];
    snprintf(b, sizeof(b), "%lu", (unsigned long)(now / 1000));
    if (mqtt_app_publish(ENERGY_UPTIME, b, 0)) {
      t_pub = now;
    }
  }
}

/* Payload "ON" ili "OFF" (docs/mqtt-contract.md). Vraca 1 za ON, 0 za OFF, -1 za nepoznato. */
static int parse_on_off(const uint8_t *data, uint16_t len) {
  if (len == 2 && memcmp(data, "ON", 2) == 0) {
    return 1;
  }
  if (len == 3 && memcmp(data, "OFF", 3) == 0) {
    return 0;
  }
  return -1;
}

static int energy_on_message(const char *topic, const uint8_t *data, uint16_t len) {
  const char *const set_topics[RELAY_COUNT] = {RELE1_SET, RELE2_SET};

  for (size_t i = 0; i < RELAY_COUNT; i++) {
    if (strcmp(topic, set_topics[i]) == 0) {
      int on = parse_on_off(data, len);
      if (on >= 0) {
        HAL_GPIO_WritePin(relays[i].port, relays[i].pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
      }
      pending |= relays[i].pend_bit; /* potvrdi stvarno stanje i za nepoznat payload */
      return 1;
    }
  }
  return 0;
}

const app_module_t energy_module = {
    .name = "energija",
    .init = energy_init,
    .process = energy_process,
    .on_ready = energy_on_ready,
    .on_message = energy_on_message,
    .discovery = discovery,
    .discovery_count = sizeof(discovery) / sizeof(discovery[0]),
    .subscriptions = subscriptions,
    .subscription_count = sizeof(subscriptions) / sizeof(subscriptions[0]),
};
