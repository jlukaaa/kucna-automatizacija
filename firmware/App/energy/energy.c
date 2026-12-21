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
 *  - AMR Current click (#59): struja grijaca preko ADC-a MCP3221 na I2C-u (adresa 0x48-0x4F,
 *    trazi se na I2C1 i I2C2). Racun je u common/lib/amr_current. U HA "Struja grijaca" (A)
 *    i "Snaga grijaca" (W, za nazivni napon 12 V).
 */
#include "energy.h"

#include <stdio.h>
#include <string.h>

#include "amr_current.h"
#include "main.h"
#include "mqtt_app.h"

extern I2C_HandleTypeDef hi2c1;
extern I2C_HandleTypeDef hi2c2;

#define ENERGY_STATUS "energija/status"
#define ENERGY_UPTIME "energija/ploca/uptime/state"
#define RELE1_SET "energija/rele1/stanje/set"
#define RELE1_STATE "energija/rele1/stanje/state"
#define RELE2_SET "energija/rele2/stanje/set"
#define RELE2_STATE "energija/rele2/stanje/state"
#define PRISUSTVO "energija/soba/prisustvo/state"
#define STRUJA "energija/grijac/struja/state"
#define SNAGA "energija/grijac/snaga/state"
#define AMR_ADC "energija/grijac/adc/state" /* dijagnostika: prosjek ADC-a i nula, bez HA entiteta */
#define PUB_PERIOD_MS 10000u
#define PIR_POLL_MS 50u    /* koliko cesto se cita izlaz senzora */
#define PIR_STABLE_MS 200u /* promjena se prihvata tek kad traje ovoliko (zastita od smetnji) */
#define AMR_SAMPLE_MS 100u /* jedno citanje ADC-a */
#define AMR_WINDOW 50u     /* prosjek 50 citanja = jedna objava svakih 5 s */
#define AMR_PROBE_MS 200u  /* dok AMR nije nadjen, jedna adresa po ovom intervalu */
#define AMR_I2C_TIMEOUT_MS 2u
#define AMR_ERRORS_BEFORE_LOST 3u
#define HEATER_MV 12000u   /* nazivni napon grijaca za racun snage */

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

#define CFG_STRUJA "{\"name\":\"Struja grijaca\",\"uniq_id\":\"energija_struja\",\"dev_cla\":\"current\"," \
                   "\"unit_of_meas\":\"A\",\"stat_t\":\"energija/grijac/struja/state\"," \
                   "\"avty_t\":\"energija/status\",\"dev\":{\"ids\":[\"energija\"]}}"
#define CFG_SNAGA "{\"name\":\"Snaga grijaca\",\"uniq_id\":\"energija_snaga\",\"dev_cla\":\"power\"," \
                  "\"unit_of_meas\":\"W\",\"stat_t\":\"energija/grijac/snaga/state\"," \
                  "\"avty_t\":\"energija/status\",\"dev\":{\"ids\":[\"energija\"]}}"

static const mqtt_discovery_t discovery[] = {
    {"homeassistant/sensor/energija_uptime/config", CFG_UPTIME},
    {"homeassistant/switch/energija_rele1/config", CFG_RELE1},
    {"homeassistant/switch/energija_rele2/config", CFG_RELE2},
    {"homeassistant/binary_sensor/energija_prisustvo/config", CFG_PIR},
    {"homeassistant/sensor/energija_struja/config", CFG_STRUJA},
    {"homeassistant/sensor/energija_snaga/config", CFG_SNAGA},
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
#define PEND_STRUJA (1u << 4)
#define PEND_SNAGA (1u << 5)
#define PEND_ADC (1u << 6)
static uint8_t pending;

typedef struct {
  GPIO_TypeDef *port;
  uint16_t pin;
  const char *set_topic;
  const char *state_topic;
  uint8_t pend_bit;
} relay_t;

static const relay_t relays[] = {
    {RELAY1_GPIO_Port, RELAY1_Pin, RELE1_SET, RELE1_STATE, PEND_RELE1},
    {RELAY2_GPIO_Port, RELAY2_Pin, RELE2_SET, RELE2_STATE, PEND_RELE2},
};
#define RELAY_COUNT (sizeof(relays) / sizeof(relays[0]))

/* Prisustvo: prihvaceno stanje i kandidat za promjenu (vidi pir_poll). */
static uint8_t pir_state;
static uint8_t pir_candidate;
static uint32_t pir_candidate_since;

/* AMR Current: na kojoj magistrali i adresi je ADC, prosjek tekuceg prozora i zadnji rezultat. */
static I2C_HandleTypeDef *const amr_buses[2] = {&hi2c1, &hi2c2};
static I2C_HandleTypeDef *amr_bus; /* NULL dok ADC nije nadjen */
static uint16_t amr_addr;          /* 7-bitna adresa pomjerena ulijevo, kako trazi HAL */
static uint8_t amr_probe_idx;      /* sljedeca kombinacija magistrala/adresa za pretragu */
static uint8_t amr_errors;
static amr_avg_t amr_window;
static uint8_t amr_window_heater_off; /* rele 1 je bio iskljucen cijeli prozor */
static uint16_t amr_zero = AMR_ADC_ZERO_NOMINAL;
static uint16_t amr_last_counts;
static int32_t amr_last_ma;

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

/* Trazi MCP3221 na I2C1 i I2C2 (adrese 0x48-0x4F), jednu kombinaciju po pozivu, da ne blokira petlju. */
static void amr_probe(void) {
  uint8_t bus = amr_probe_idx / 8u;
  uint16_t addr = (uint16_t)((0x48u + amr_probe_idx % 8u) << 1);
  amr_probe_idx = (uint8_t)((amr_probe_idx + 1u) % 16u);
  if (HAL_I2C_IsDeviceReady(amr_buses[bus], addr, 1, AMR_I2C_TIMEOUT_MS) == HAL_OK) {
    amr_bus = amr_buses[bus];
    amr_addr = addr;
    amr_errors = 0;
    amr_avg_reset(&amr_window);
    amr_window_heater_off = 1;
  }
}

/* Cita ADC svakih AMR_SAMPLE_MS; poslije AMR_WINDOW citanja izracuna struju i snagu.
 * Nula (ocitanje bez struje) se osvjezava iz prozora u kojem je rele 1 bio iskljucen cijelo vrijeme. */
static void amr_poll(uint32_t now) {
  static uint32_t t_sample;
  if (now - t_sample < (amr_bus ? AMR_SAMPLE_MS : AMR_PROBE_MS)) {
    return;
  }
  t_sample = now;

  if (amr_bus == NULL) {
    amr_probe();
    return;
  }

  uint8_t raw[2];
  if (HAL_I2C_Master_Receive(amr_bus, amr_addr, raw, 2, AMR_I2C_TIMEOUT_MS) != HAL_OK) {
    if (++amr_errors >= AMR_ERRORS_BEFORE_LOST) {
      amr_bus = NULL; /* click izvadjen ili sabirnica zaglavljena: trazi ponovo */
    }
    return;
  }
  amr_errors = 0;
  amr_avg_add(&amr_window, amr_mcp3221_decode(raw));
  if (HAL_GPIO_ReadPin(RELAY1_GPIO_Port, RELAY1_Pin) == GPIO_PIN_SET) {
    amr_window_heater_off = 0;
  }

  if (amr_window.count >= AMR_WINDOW) {
    amr_last_counts = amr_avg_value(&amr_window);
    if (amr_window_heater_off) {
      amr_zero = amr_last_counts;
    }
    amr_last_ma = amr_counts_to_ma(amr_last_counts, amr_zero);
    amr_avg_reset(&amr_window);
    amr_window_heater_off = 1;
    pending |= PEND_STRUJA | PEND_SNAGA | PEND_ADC;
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
  if (pending & (PEND_STRUJA | PEND_SNAGA | PEND_ADC)) {
    char b[24];
    const char *topic;
    uint8_t bit;
    if (pending & PEND_STRUJA) {
      int32_t ma = amr_last_ma < 0 ? -amr_last_ma : amr_last_ma;
      amr_format_milli(ma, 3, b, sizeof(b));
      topic = STRUJA;
      bit = PEND_STRUJA;
    } else if (pending & PEND_SNAGA) {
      amr_format_milli((int32_t)amr_power_mw(amr_last_ma, HEATER_MV), 1, b, sizeof(b));
      topic = SNAGA;
      bit = PEND_SNAGA;
    } else {
      snprintf(b, sizeof(b), "%u %u", (unsigned)amr_last_counts, (unsigned)amr_zero);
      topic = AMR_ADC;
      bit = PEND_ADC;
    }
    if (mqtt_app_publish(topic, b, 0)) {
      pending &= (uint8_t)~bit;
    }
    return 1;
  }
  return 0;
}

static void energy_process(uint32_t now) {
  static uint32_t t_pub;

  pir_poll(now);
  amr_poll(now);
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
  for (size_t i = 0; i < RELAY_COUNT; i++) {
    if (strcmp(topic, relays[i].set_topic) == 0) {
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
