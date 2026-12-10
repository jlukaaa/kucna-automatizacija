/*
 * Modul komfor: LED prekidac, uptime, temperatura cipa (ADC1) i tasteri BTN1/BTN2.
 * MQTT namespace: komfor/, uniq_id prefiks: komfor_ (vidi docs/mqtt-contract.md).
 */
#include "comfort.h"

#include <stdio.h>
#include <string.h>

#include "climate.h"
#include "main.h"
#include "mqtt_app.h"
#include "sensor_math.h"

extern ADC_HandleTypeDef hadc1;

#define CFG_SW  "{\"name\":\"Svjetlo\",\"uniq_id\":\"stm32_led\",\"cmd_t\":\"komfor/led/set\"," \
                "\"stat_t\":\"komfor/led/state\",\"avty_t\":\"komfor/status\"," \
                "\"dev\":{\"ids\":[\"stm32_komfor\"],\"name\":\"STM32 gateway\",\"mf\":\"MikroE\"}}"
#define CFG_UP  "{\"name\":\"Uptime\",\"uniq_id\":\"stm32_uptime\",\"stat_t\":\"komfor/uptime\"," \
                "\"unit_of_meas\":\"s\",\"avty_t\":\"komfor/status\"," \
                "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

#define CFG_TEMP "{\"name\":\"Temperatura\",\"uniq_id\":\"komfor_temp_chip\",\"stat_t\":\"komfor/temperature\"," \
                 "\"unit_of_meas\":\"°C\",\"dev_cla\":\"temperature\",\"avty_t\":\"komfor/status\"," \
                 "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

#define CFG_BTN1 "{\"name\":\"Taster 1\",\"uniq_id\":\"komfor_btn1\",\"stat_t\":\"komfor/button1\"," \
                 "\"avty_t\":\"komfor/status\"," \
                 "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

#define CFG_BTN2 "{\"name\":\"Taster 2\",\"uniq_id\":\"komfor_btn2\",\"stat_t\":\"komfor/button2\"," \
                 "\"avty_t\":\"komfor/status\"," \
                 "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

static const mqtt_discovery_t discovery[] = {
    {"homeassistant/switch/stm32_led/config", CFG_SW},
    {"homeassistant/sensor/stm32_uptime/config", CFG_UP},
    {"homeassistant/sensor/komfor_temp_chip/config", CFG_TEMP},
    {"homeassistant/binary_sensor/komfor_btn1/config", CFG_BTN1},
    {"homeassistant/binary_sensor/komfor_btn2/config", CFG_BTN2},
    {"homeassistant/sensor/komfor_temp_room/config", CFG_ROOM_TEMP},
    {"homeassistant/sensor/komfor_hum_room/config", CFG_ROOM_HUM},
};

static const char *const subscriptions[] = {
    "komfor/led/set",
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
}

static void comfort_process(uint32_t now) {
  static uint32_t t_pub;

  buttons_scan(now);
  climate_process(now);
  if (!mqtt_app_ready()) {
    return;
  }
  buttons_publish();

  if (now - t_pub >= 5000) {
    t_pub = now;
    char b[16];
    snprintf(b, sizeof(b), "%lu", (unsigned long)(now / 1000));
    mqtt_app_publish("komfor/uptime", b, 0);
    int32_t t_mC;
    uint32_t vref_mv;
    if (adc_temp_read(&t_mC, &vref_mv)) {
      sm_format_milli(b, sizeof(b), t_mC);
      mqtt_app_publish("komfor/temperature", b, 0);
      snprintf(b, sizeof(b), "%lu", (unsigned long)vref_mv);
      mqtt_app_publish("komfor/vref_mv", b, 0);
    }
    uint32_t rh_milli;
    if (climate_get(&t_mC, &rh_milli)) {
      sm_format_milli(b, sizeof(b), t_mC);
      mqtt_app_publish("komfor/room_temp", b, 0);
      sm_format_milli(b, sizeof(b), (int32_t)rh_milli);
      mqtt_app_publish("komfor/room_humidity", b, 0);
    }
  }
}

static void comfort_on_ready(void) {
  publish_led_state();
  mqtt_app_publish("komfor/i2c_scan", climate_scan_result(), 1); /* dijagnostika: adrese nadjene na I2C1 */
  btn_pending = (1u << BTN_COUNT) - 1; /* objavi pocetno stanje oba tastera */
}

static int comfort_on_message(const char *topic, const uint8_t *data, uint16_t len) {
  if (strcmp(topic, "komfor/led/set") == 0 && len >= 2) {
    int on = (data[0] == 'O' && data[1] == 'N');
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_0, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
    publish_led_state();
    return 1;
  }
  return 0;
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
