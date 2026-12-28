/*
 * Modul komfor: LED prekidac, uptime, temperatura cipa (ADC1), tasteri BTN1/BTN2, senzori prostorije,
 * DALI svjetlo, ventilator (PWM) i Zigbee UART most.
 * MQTT namespace: komfor/, uniq_id prefiks: komfor_ (vidi docs/mqtt-contract.md).
 */
#include "comfort.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ambient.h"
#include "climate.h"
#include "dali.h"
#include "dali_frame.h"
#include "fan.h"
#include "heater.h"
#include "strip.h"
#include "scene.h"
#include "scene_cfg.h"
#include "main.h"
#include "mqtt_app.h"
#include "pwm_util.h"
#include "sensor_math.h"
#include "tft.h"
#include "touch.h"
#include "zigbee.h"

extern ADC_HandleTypeDef hadc1;

#define CFG_SW  "{\"name\":\"Svjetlo\",\"uniq_id\":\"komfor_led\",\"cmd_t\":\"komfor/led/set\"," \
                "\"stat_t\":\"komfor/led/state\",\"avty_t\":\"komfor/status\"," \
                "\"dev\":{\"ids\":[\"komfor\"],\"name\":\"STM32 gateway\",\"mf\":\"MikroE\"}}"
#define CFG_UP  "{\"name\":\"Uptime\",\"uniq_id\":\"komfor_uptime\",\"stat_t\":\"komfor/uptime\"," \
                "\"unit_of_meas\":\"s\",\"avty_t\":\"komfor/status\"," \
                "\"dev\":{\"ids\":[\"komfor\"]}}"

#define CFG_TEMP "{\"name\":\"Temperatura\",\"uniq_id\":\"komfor_temp_chip\",\"stat_t\":\"komfor/temperature\"," \
                 "\"unit_of_meas\":\"°C\",\"dev_cla\":\"temperature\",\"avty_t\":\"komfor/status\"," \
                 "\"dev\":{\"ids\":[\"komfor\"]}}"

#define CFG_BTN1 "{\"name\":\"Taster 1\",\"uniq_id\":\"komfor_btn1\",\"stat_t\":\"komfor/button1\"," \
                 "\"avty_t\":\"komfor/status\"," \
                 "\"dev\":{\"ids\":[\"komfor\"]}}"

#define CFG_BTN2 "{\"name\":\"Taster 2\",\"uniq_id\":\"komfor_btn2\",\"stat_t\":\"komfor/button2\"," \
                 "\"avty_t\":\"komfor/status\"," \
                 "\"dev\":{\"ids\":[\"komfor\"]}}"

#define CFG_DALI "{\"name\":\"DALI\",\"uniq_id\":\"komfor_dali\",\"cmd_t\":\"komfor/dali/set\"," \
                 "\"stat_t\":\"komfor/dali/state\",\"bri_cmd_t\":\"komfor/dali/bri/set\",\"bri_scl\":100," \
                 "\"avty_t\":\"komfor/status\",\"dev\":{\"ids\":[\"komfor\"]}}"

#define CFG_FAN "{\"name\":\"Ventilator\",\"uniq_id\":\"komfor_fan\",\"cmd_t\":\"komfor/fan/set\"," \
                "\"stat_t\":\"komfor/fan\",\"pct_cmd_t\":\"komfor/fan/pct/set\",\"pct_stat_t\":\"komfor/fan/pct\"," \
                "\"avty_t\":\"komfor/status\",\"dev\":{\"ids\":[\"komfor\"]}}"

/* Ventilator: stanje i brzina (1..100 %) koje trazi Home Assistant. PWM se postavlja iz process(). */
static uint8_t fan_on;
static uint8_t fan_pct = 100;
static uint8_t fan_dirty;      /* treba postaviti PWM */
static uint8_t fan_pub;        /* bit0: objavi stanje (ON/OFF), bit1: objavi brzinu */

/* DALI svjetlo: stanje i svjetlina (1..100 %) koje trazi Home Assistant. Slanje ide iz process(). */
static uint8_t dali_on;
static uint8_t dali_pct = 100;
static uint8_t dali_dirty;     /* treba poslati okvir */
static uint8_t dali_pub;       /* treba objaviti stanje (ON/OFF) */

/* Izabrana scena: indeks + 1 dok cekamo da se objavi (0 = nista za objaviti). */
static uint8_t scene_pub;
static int8_t cur_scene = -1; /* zadnja izabrana scena (HA ili displej), -1 = nijedna */

/* Primjena scene (isti kod za MQTT i dodir): cilj temperature, DALI i traka; ne dira prekidace regulacije. */
static void apply_scene(int idx) {
  const scene_t *sc = scene_get(idx);
  if (sc == NULL) {
    return;
  }
  heater_set_target_mC(sc->target_mC);
  if (sc->dali_pct > 0) {
    dali_pct = sc->dali_pct;
  }
  dali_on = (sc->dali_pct > 0);
  dali_dirty = 1;
  strip_set_percent(sc->strip_pct);
  cur_scene = (int8_t)idx;
  scene_pub = (uint8_t)(idx + 1);
}

static const mqtt_discovery_t discovery[] = {
    {"homeassistant/switch/komfor_led/config", CFG_SW},
    {"homeassistant/sensor/komfor_uptime/config", CFG_UP},
    {"homeassistant/sensor/komfor_temp_chip/config", CFG_TEMP},
    {"homeassistant/binary_sensor/komfor_btn1/config", CFG_BTN1},
    {"homeassistant/binary_sensor/komfor_btn2/config", CFG_BTN2},
    {"homeassistant/sensor/komfor_temp_room/config", CFG_ROOM_TEMP},
    {"homeassistant/sensor/komfor_hum_room/config", CFG_ROOM_HUM},
    {"homeassistant/sensor/komfor_lux_room/config", CFG_ROOM_LUX},
    {"homeassistant/light/komfor_dali/config", CFG_DALI},
    {"homeassistant/fan/komfor_fan/config", CFG_FAN},
    {"homeassistant/light/komfor_strip/config", CFG_STRIP},
    {"homeassistant/select/komfor_scene/config", CFG_SCENE},
    {"homeassistant/switch/komfor_heater/config", CFG_HEATER},
    {"homeassistant/number/komfor_heater_tgt/config", CFG_HEATER_TGT},
    {"homeassistant/binary_sensor/komfor_heater_relay/config", CFG_HEATER_RELAY},
    {"homeassistant/switch/komfor_cooling/config", CFG_COOLING},
    {"homeassistant/sensor/komfor_zb1_rx/config", CFG_ZB1_RX},
    {"homeassistant/sensor/komfor_zb2_rx/config", CFG_ZB2_RX},
    {"homeassistant/sensor/komfor_zb1_data/config", CFG_ZB1_DATA},
    {"homeassistant/sensor/komfor_zb2_data/config", CFG_ZB2_DATA},
    {"homeassistant/text/komfor_zb1_send/config", CFG_ZB1_SEND},
    {"homeassistant/text/komfor_zb2_send/config", CFG_ZB2_SEND},
};

static const char *const subscriptions[] = {
    "komfor/led/set",
    "komfor/dali/set",
    "komfor/dali/bri/set",
    "komfor/fan/set",
    "komfor/fan/pct/set",
    "komfor/strip/set",
    "komfor/strip/bri/set",
    "komfor/scene/set",
    "komfor/heater/set",
    "komfor/heater/tgt/set",
    "komfor/cooling/set",
    ZIGBEE_SUBSCRIPTIONS,
};

/*
 * ADC1: interni temperaturni senzor. VREF+ na kartici dolazi preko R24 sa mreze VREF
 * (nije 3.3 V), pa se stvarni VREF+ svaki put mjeri preko internog referenta VREFINT.
 */
static uint16_t adc_read_channel(uint32_t channel) {
  ADC_ChannelConfTypeDef c = {0};
  c.Channel = channel;
  c.Rank = 1;
  c.SamplingTime = ADC_SAMPLETIME_480CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &c) != HAL_OK) {
    return 0;
  }
  uint16_t raw = 0;
  HAL_ADC_Start(&hadc1);
  if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
    raw = (uint16_t)HAL_ADC_GetValue(&hadc1);
  }
  HAL_ADC_Stop(&hadc1);
  return raw;
}

static int adc_temp_read(int32_t *mC, uint32_t *vref_mv) {
  uint16_t raw_ref = adc_read_channel(ADC_CHANNEL_VREFINT);
  uint16_t raw_t = adc_read_channel(ADC_CHANNEL_TEMPSENSOR);
  *vref_mv = sm_vref_mv_from_vrefint(raw_ref);
  if (*vref_mv == 0 || raw_t == 0) {
    return 0;
  }
  *mC = sm_temp_mC_from_adc(raw_t, *vref_mv);
  return 1;
}

/* Tasteri BTN1/BTN2 (PB0/PB1, pull-up): pritisnut = pin na 0. Debounce 30 ms. */
#define BTN_COUNT 2
#define BTN_DEBOUNCE_MS 30
static uint8_t btn_raw[BTN_COUNT], btn_state[BTN_COUNT], btn_pending;
static uint32_t btn_t[BTN_COUNT];

static void buttons_scan(uint32_t now) {
  static const uint16_t btn_pin[BTN_COUNT] = {BTN1_Pin, BTN2_Pin};
  for (int i = 0; i < BTN_COUNT; i++) {
    uint8_t pressed = (HAL_GPIO_ReadPin(GPIOB, btn_pin[i]) == GPIO_PIN_RESET);
    if (pressed != btn_raw[i]) {
      btn_raw[i] = pressed;
      btn_t[i] = now;
    } else if (pressed != btn_state[i] && now - btn_t[i] >= BTN_DEBOUNCE_MS) {
      btn_state[i] = pressed;
      btn_pending |= (uint8_t)(1u << i);
    }
  }
}

static void buttons_publish(void) {
  for (int i = 0; i < BTN_COUNT; i++) {
    if (btn_pending & (1u << i)) {
      char t[] = "komfor/button1";
      t[13] = (char)('1' + i);
      if (mqtt_app_publish(t, btn_state[i] ? "ON" : "OFF", 1)) {
        btn_pending &= (uint8_t)~(1u << i);
      }
      break; /* jedna objava po prolazu */
    }
  }
}

static void publish_led_state(void) {
  mqtt_app_publish("komfor/led/state", HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_0) ? "ON" : "OFF", 1);
}

static void comfort_init(void) {
  climate_init();
  dali_init();
  fan_init();
  strip_init(); /* poslije fan_init(): dijele TIM4 */
  heater_init();
  zigbee_init();
  tft_init();
  touch_init();
}

static uint32_t chip_vref_mv;
static uint32_t room_rh_milli = UINT32_MAX;

/* Periodicne objave: jedna po prolazu petlje (lwIP bafer je mali), neuspjela se ponavlja. */
enum { PUB_UPTIME, PUB_CHIP_TEMP, PUB_VREF, PUB_ROOM_TEMP, PUB_ROOM_HUM, PUB_ROOM_LUX, PUB_DONE };

static int publish_next(uint8_t step) {
  char b[16];
  int32_t t_mC;
  uint32_t vref_mv, rh_milli;
  switch (step) {
    case PUB_UPTIME:
      snprintf(b, sizeof(b), "%lu", (unsigned long)(HAL_GetTick() / 1000));
      return mqtt_app_publish("komfor/uptime", b, 0);
    case PUB_CHIP_TEMP:
      if (!adc_temp_read(&t_mC, &vref_mv)) {
        return 1; /* nema ocitanja: preskoci i temperaturu i VREF */
      }
      sm_format_milli(b, sizeof(b), t_mC);
      chip_vref_mv = vref_mv;
      return mqtt_app_publish("komfor/temperature", b, 0);
    case PUB_VREF:
      snprintf(b, sizeof(b), "%lu", (unsigned long)chip_vref_mv);
      return mqtt_app_publish("komfor/vref_mv", b, 0);
    case PUB_ROOM_TEMP:
      if (!climate_get(&t_mC, &rh_milli)) {
        return 1; /* senzor nije spojen: preskoci i temperaturu i vlaznost */
      }
      room_rh_milli = rh_milli;
      sm_format_milli(b, sizeof(b), t_mC);
      return mqtt_app_publish("komfor/room_temp", b, 0);
    case PUB_ROOM_HUM:
      if (room_rh_milli == UINT32_MAX) {
        return 1;
      }
      sm_format_milli(b, sizeof(b), (int32_t)room_rh_milli);
      return mqtt_app_publish("komfor/room_humidity", b, 0);
    case PUB_ROOM_LUX:
      if (!ambient_get(&t_mC)) {
        return 1; /* senzor nije spojen */
      }
      sm_format_milli(b, sizeof(b), t_mC);
      return mqtt_app_publish("komfor/room_lux", b, 0);
    default:
      return 1;
  }
}

#if TFT_ENABLE
#if TOUCH_ENABLE
/* Dodir na dugme: isto kao komanda iz Home Assistanta (HA dobija novo stanje preko uobicajenih objava). */
static void ui_event(ui_event_t ev) {
  switch (ev) {
    case UI_EV_STRIP:
      strip_set_on(!strip_on());
      break;
    case UI_EV_HEATER:
      heater_set_enabled(!heater_enabled());
      break;
    case UI_EV_COOLING:
      heater_set_cooling(!heater_cooling_enabled());
      break;
    case UI_EV_FAN:
      fan_on = !fan_on;
      fan_dirty = 1;
      break;
    case UI_EV_TARGET_DEC:
      heater_set_target_mC(heater_target_mC() - 500); /* granice 15..35 C drzi termostat */
      break;
    case UI_EV_TARGET_INC:
      heater_set_target_mC(heater_target_mC() + 500);
      break;
    default:
      if (ev >= UI_EV_SCENE0 && ev < UI_EV_SCENE0 + SCENE_COUNT) {
        apply_scene((int)(ev - UI_EV_SCENE0));
      }
      break;
  }
}
#endif

/* Dashboard na TFT-u: vrijednosti koje vec imamo, osvjezavanje dvaput u sekundi. */
static void tft_refresh(uint32_t now) {
  static uint32_t t_ui;
  touch_process(now);
  if (touch_busy()) {
    return; /* kalibracija ili provjera dodira drzi ekran */
  }
#if TOUCH_ENABLE
  uint16_t tx = 0, ty = 0;
  uint8_t td = (uint8_t)touch_get(&tx, &ty);
  ui_touch_info(td, tx, ty);
  ui_event_t ev = ui_touch(now, td, tx, ty);
  if (ev != UI_EV_NONE) {
    ui_event(ev);
    t_ui = now - 500u; /* odmah osvjezi ekran poslije dodira */
  }
#endif
  if (now - t_ui < 500u) {
    return;
  }
  t_ui = now;
  ui_view_t v = {0};
  int32_t lux_milli;
  v.temp_ok = (uint8_t)climate_get(&v.temp_mC, &v.rh_milli);
  v.hum_ok = v.temp_ok;
  v.lux_ok = (uint8_t)ambient_get(&lux_milli);
  v.lux_milli = v.lux_ok ? lux_milli : 0;
  v.fan_pct = fan_on ? fan_pct : 0;
  v.dali_pct = dali_on ? dali_pct : 0;
  v.mqtt_ok = (uint8_t)mqtt_app_ready();
  v.uptime_s = now / 1000u;
  v.scene = cur_scene;
  v.target_mC = heater_target_mC();
  v.heater_on = (uint8_t)heater_enabled();
  v.relay_on = (uint8_t)heater_relay();
  v.cooling_on = (uint8_t)heater_cooling_enabled();
  v.strip_pct = strip_percent();
  tft_dashboard(&v);
}
#endif

static void comfort_process(uint32_t now) {
  static uint32_t t_pub;
  static uint8_t pub_step = PUB_DONE;

  buttons_scan(now);
  climate_process(now);
  ambient_process(now);
  zigbee_process(now);
  heater_process(now);
  int cool_on;
  if (heater_cool_changed(&cool_on)) { /* hladjenje ventilatorom (brzina je zadnja zadana brzina ventilatora) */
    fan_on = (uint8_t)cool_on;
    fan_dirty = 1;
  }
#if TFT_ENABLE
  tft_refresh(now);
#endif
  if (dali_dirty && dali_set_level(dali_on ? dali_percent_to_level(dali_pct) : 0)) {
    dali_dirty = 0;
    dali_pub = 1;
  }
  if (fan_dirty) {
    fan_set_percent(fan_on ? fan_pct : 0);
    fan_dirty = 0;
    fan_pub = 3;
  }
  if (!mqtt_app_ready()) {
    return;
  }
  buttons_publish();
  if (zigbee_publish_pending()) {
    return;
  }
  if (dali_pub) {
    if (mqtt_app_publish("komfor/dali/state", dali_on ? "ON" : "OFF", 1)) {
      dali_pub = 0;
    }
    return;
  }

  uint8_t hp = heater_pub_pending();
  if (hp) {
    char b[16];
    if (hp & HEATER_PUB_ENABLED) {
      if (mqtt_app_publish("komfor/heater", heater_enabled() ? "ON" : "OFF", 1)) {
        heater_pub_done(HEATER_PUB_ENABLED);
      }
    } else if (hp & HEATER_PUB_TARGET) {
      sm_format_milli(b, sizeof(b), heater_target_mC());
      if (mqtt_app_publish("komfor/heater/tgt", b, 1)) {
        heater_pub_done(HEATER_PUB_TARGET);
      }
    } else if (hp & HEATER_PUB_RELAY) {
      if (mqtt_app_publish("komfor/heater/relay", heater_relay() ? "ON" : "OFF", 1)) {
        heater_pub_done(HEATER_PUB_RELAY);
      }
    } else if (mqtt_app_publish("komfor/cooling", heater_cooling_enabled() ? "ON" : "OFF", 1)) {
      heater_pub_done(HEATER_PUB_COOLING);
    }
    return; /* jedna objava po prolazu */
  }

  if (scene_pub) {
    const scene_t *sc = scene_get(scene_pub - 1);
    if (sc == NULL || mqtt_app_publish("komfor/scene", sc->name, 0)) {
      scene_pub = 0;
    }
    return; /* jedna objava po prolazu */
  }

  if (strip_pub_pending()) {
    if (mqtt_app_publish("komfor/strip", strip_on() ? "ON" : "OFF", 1)) {
      strip_pub_done();
    }
    return; /* jedna objava po prolazu */
  }

  if (fan_pub) {
    char b[8];
    if (fan_pub & 1) {
      if (mqtt_app_publish("komfor/fan", fan_on ? "ON" : "OFF", 1)) {
        fan_pub &= (uint8_t)~1u;
      }
    } else {
      snprintf(b, sizeof(b), "%u", (unsigned)(fan_on ? fan_pct : 0));
      if (mqtt_app_publish("komfor/fan/pct", b, 1)) {
        fan_pub &= (uint8_t)~2u;
      }
    }
    return; /* jedna objava po prolazu */
  }

  if (pub_step == PUB_DONE && now - t_pub >= 1000) {
    t_pub = now;
    pub_step = PUB_UPTIME;
    chip_vref_mv = 0;
    room_rh_milli = UINT32_MAX;
  }
  if (pub_step != PUB_DONE && publish_next(pub_step)) {
    pub_step++;
  }
}

static void comfort_on_ready(void) {
  publish_led_state();
  const char *scan = climate_scan_result();
  mqtt_app_publish("komfor/i2c_scan", scan[0] ? scan : "none", 1); /* dijagnostika: adrese nadjene na I2C1 */
  btn_pending = (1u << BTN_COUNT) - 1; /* objavi pocetno stanje oba tastera */
  fan_pub = 3;                         /* i stanje ventilatora */
  heater_pub_all();                    /* i stanje grijaca */
  strip_pub_all();                     /* i stanje trake */
}

static int comfort_on_message(const char *topic, const uint8_t *data, uint16_t len) {
  if (strcmp(topic, "komfor/led/set") == 0 && len >= 2) {
    int on = (data[0] == 'O' && data[1] == 'N');
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_0, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
    publish_led_state();
    return 1;
  }
  if (strcmp(topic, "komfor/dali/set") == 0 && len >= 2) {
    dali_on = (data[0] == 'O' && data[1] == 'N');
    dali_dirty = 1;
    return 1;
  }
  if (strcmp(topic, "komfor/dali/bri/set") == 0 && len >= 1 && len <= 3) {
    unsigned v = 0;
    for (uint16_t i = 0; i < len; i++) {
      if (data[i] < '0' || data[i] > '9') {
        return 1; /* nije broj: ignorisi */
      }
      v = v * 10 + (unsigned)(data[i] - '0');
    }
    if (v > 100) {
      v = 100;
    }
    dali_pct = (uint8_t)v;
    dali_on = (v > 0);
    dali_dirty = 1;
    return 1;
  }
  if (strcmp(topic, "komfor/fan/set") == 0 && len >= 2) {
    fan_on = (data[0] == 'O' && data[1] == 'N');
    fan_dirty = 1;
    return 1;
  }
  if (strcmp(topic, "komfor/fan/pct/set") == 0) {
    uint8_t v;
    if (parse_percent(data, len, &v)) {
      fan_on = (v > 0);
      if (v > 0) {
        fan_pct = v;
      }
      fan_dirty = 1;
    }
    return 1;
  }
  if (strcmp(topic, "komfor/scene/set") == 0) {
    apply_scene(scene_find(data, len)); /* nepoznato ime se ignorise */
    return 1;
  }
  if (strcmp(topic, "komfor/strip/set") == 0 && len >= 2) {
    strip_set_on(data[0] == 'O' && data[1] == 'N');
    return 1;
  }
  if (strcmp(topic, "komfor/strip/bri/set") == 0) {
    strip_set_brightness_text(data, len);
    return 1;
  }
  if (strcmp(topic, "komfor/heater/set") == 0 && len >= 2) {
    heater_set_enabled(data[0] == 'O' && data[1] == 'N');
    return 1;
  }
  if (strcmp(topic, "komfor/cooling/set") == 0 && len >= 2) {
    heater_set_cooling(data[0] == 'O' && data[1] == 'N');
    return 1;
  }
  if (strcmp(topic, "komfor/heater/tgt/set") == 0) {
    (void)heater_set_target_text(data, len); /* neispravan tekst se ignorise */
    return 1;
  }
  return zigbee_on_message(topic, data, len);
}

const app_module_t comfort_module = {
    .name = "comfort",
    .init = comfort_init,
    .process = comfort_process,
    .on_ready = comfort_on_ready,
    .on_message = comfort_on_message,
    .discovery = discovery,
    .discovery_count = sizeof(discovery) / sizeof(discovery[0]),
    .subscriptions = subscriptions,
    .subscription_count = sizeof(subscriptions) / sizeof(subscriptions[0]),
};
