/*
 * Modul energija (energetska efikasnost, zonsko grijanje).
 * MQTT namespace: energija/, uniq_id prefiks: energija_ (vidi docs/mqtt-contract.md).
 *
 * Za sada samo kostur: jedan probni senzor (uptime) da se provjeri da modul
 * radi kroz cijeli lanac ploca -> MQTT -> Home Assistant. Click moduli
 * (rele, struja, prisustvo, temperatura) dolaze u svojim issue-ima.
 */
#include "energy.h"

#include <stdio.h>

#include "main.h"
#include "mqtt_app.h"

#define ENERGY_STATUS "energija/status"
#define ENERGY_UPTIME "energija/ploca/uptime/state"
#define PUB_PERIOD_MS 10000u

/* Discovery JSON je pisan doslovno (bez makroa u stringu), jer tests/py cita topice iz izvornog koda.
 * Topic + payload moraju stati u lwIP MQTT bafer od 256 B (sada oko 230 B). */
#define CFG_UPTIME "{\"name\":\"Uptime\",\"uniq_id\":\"energija_uptime\"," \
                   "\"stat_t\":\"energija/ploca/uptime/state\",\"unit_of_meas\":\"s\"," \
                   "\"avty_t\":\"energija/status\"," \
                   "\"dev\":{\"ids\":[\"energija\"],\"name\":\"STM32 energija\"}}"

static const mqtt_discovery_t discovery[] = {
    {"homeassistant/sensor/energija_uptime/config", CFG_UPTIME},
};

/* Dostupnost: zajednicki klijent ima LWT samo na komfor/status (vidi #37), pa energija
 * po svakoj konekciji sama objavljuje "online" na svoj status topic. */
static uint8_t status_pending;

static void energy_init(void) {
}

static void energy_on_ready(void) {
  status_pending = 1;
}

static void energy_process(uint32_t now) {
  static uint32_t t_pub;

  if (!mqtt_app_ready()) {
    return;
  }
  if (status_pending) {
    if (mqtt_app_publish(ENERGY_STATUS, "online", 1)) {
      status_pending = 0;
    }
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

const app_module_t energy_module = {
    .name = "energija",
    .init = energy_init,
    .process = energy_process,
    .on_ready = energy_on_ready,
    .on_message = NULL,
    .discovery = discovery,
    .discovery_count = sizeof(discovery) / sizeof(discovery[0]),
    .subscriptions = NULL,
    .subscription_count = 0,
};
