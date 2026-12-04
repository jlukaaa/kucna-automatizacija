/* Primjer izvora u stilu comfort/firmware/Core/Src/main.c */
#include <string.h>

#define CFG_SW  "{\"name\":\"Svjetlo\",\"uniq_id\":\"komfor_led\",\"cmd_t\":\"komfor/led/set\"," \
                "\"stat_t\":\"komfor/led/state\",\"avty_t\":\"komfor/status\"," \
                "\"dev\":{\"ids\":[\"komfor_gateway\"],\"name\":\"STM32 gateway\",\"mf\":\"MikroE\"}}"
#define CFG_UP  "{\"name\":\"Uptime\",\"uniq_id\":\"komfor_uptime\",\"stat_t\":\"komfor/uptime\"," \
                "\"unit_of_meas\":\"s\",\"avty_t\":\"komfor/status\"," \
                "\"dev\":{\"ids\":[\"komfor_gateway\"]}}"

static void publish_all(void) {
  mq_pub("homeassistant/switch/komfor_led/config", CFG_SW, 1);
  mq_pub("homeassistant/sensor/komfor_uptime/config", CFG_UP, 1);
  mq_pub("komfor/status", "online", 1);
}

static void connect(void) {
  struct mqtt_connect_client_info_t ci;
  memset(&ci, 0, sizeof(ci));
  ci.client_id = "stm32-komfor";
  ci.will_topic = "komfor/status";
}
