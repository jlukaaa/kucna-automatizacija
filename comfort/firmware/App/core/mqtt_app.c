#include "mqtt_app.h"

#include <string.h>

#include "lwip/apps/mqtt.h"
#include "lwip/netif.h"
#include "main.h"

#define APP_BROKER_A 192
#define APP_BROKER_B 168
#define APP_BROKER_C 50
#define APP_BROKER_D 1
#define APP_BROKER_PORT 1883
#define APP_RETRY_MS 3000
#define APP_STAGE_GAP_MS 300 /* razmak izmedju pretplata i discovery poruka */

extern struct netif gnetif;

typedef enum { PH_IDLE, PH_SUBS, PH_DISC, PH_READY } phase_t;

static const app_module_t *const *mods;
static size_t n_mods;

static mqtt_client_t *client;
static volatile uint8_t connected;
static phase_t phase = PH_IDLE;
static char in_topic[64];
static uint32_t t_try, t_stage;
static size_t stage_mod, stage_item;

int mqtt_app_ready(void) { return connected && phase == PH_READY; }

int mqtt_app_publish(const char *topic, const char *payload, uint8_t retain) {
  if (!connected) {
    return 0;
  }
  return mqtt_publish(client, topic, payload, (u16_t)strlen(payload), 0, retain, NULL, NULL) == ERR_OK;
}

static void in_pub_cb(void *arg, const char *topic, u32_t tot_len) {
  (void)arg;
  (void)tot_len;
  strncpy(in_topic, topic, sizeof(in_topic) - 1);
  in_topic[sizeof(in_topic) - 1] = 0;
}

/* Dolazne poruke su kratke komande (ON/OFF); fragmentirane poruke se ne slazu. */
static void in_data_cb(void *arg, const u8_t *data, u16_t len, u8_t flags) {
  (void)arg;
  (void)flags;
  for (size_t i = 0; i < n_mods; i++) {
    if (mods[i]->on_message && mods[i]->on_message(in_topic, data, len)) {
      return;
    }
  }
}

static void sub_cb(void *arg, err_t err) {
  (void)arg;
  (void)err;
}

static void conn_cb(mqtt_client_t *c, void *arg, mqtt_connection_status_t st) {
  (void)arg;
  if (st == MQTT_CONNECT_ACCEPTED) {
    connected = 1;
    mqtt_set_inpub_callback(c, in_pub_cb, in_data_cb, NULL);
    mqtt_app_publish("komfor/status", "online", 1);
    phase = PH_SUBS;
    stage_mod = 0;
    stage_item = 0;
    t_stage = HAL_GetTick();
  } else {
    connected = 0;
    phase = PH_IDLE;
  }
}

static size_t item_count(const app_module_t *m, phase_t p) {
  return p == PH_SUBS ? m->subscription_count : m->discovery_count;
}

/* Jedna pretplata ili jedna discovery poruka; vraca 0 kad nema vise sta slati. */
static int staged_step(void) {
  for (;;) {
    if (stage_mod >= n_mods) {
      if (phase == PH_SUBS) {
        phase = PH_DISC;
        stage_mod = 0;
        stage_item = 0;
        continue;
      }
      return 0;
    }
    const app_module_t *m = mods[stage_mod];
    if (stage_item >= item_count(m, phase)) {
      stage_mod++;
      stage_item = 0;
      continue;
    }
    if (phase == PH_SUBS) {
      mqtt_subscribe(client, m->subscriptions[stage_item], 0, sub_cb, NULL);
    } else {
      const mqtt_discovery_t *d = &m->discovery[stage_item];
      mqtt_app_publish(d->topic, d->payload, 1);
    }
    stage_item++;
    return 1;
  }
}

void mqtt_app_init(const app_module_t *const *modules, size_t count) {
  mods = modules;
  n_mods = count;
}

void mqtt_app_process(uint32_t now) {
  if (!connected) {
    if (client == NULL) {
      client = mqtt_client_new();
    }
    if (client && netif_is_up(&gnetif) && now - t_try >= APP_RETRY_MS) {
      t_try = now;
      ip_addr_t broker;
      IP_ADDR4(&broker, APP_BROKER_A, APP_BROKER_B, APP_BROKER_C, APP_BROKER_D);
      struct mqtt_connect_client_info_t ci;
      memset(&ci, 0, sizeof(ci));
      ci.client_id = "stm32-komfor";
      ci.keep_alive = 30;
      ci.will_topic = "komfor/status";
      ci.will_msg = "offline";
      ci.will_retain = 1;
      mqtt_client_connect(client, &broker, APP_BROKER_PORT, conn_cb, NULL, &ci);
    }
    return;
  }
  if (!mqtt_client_is_connected(client)) {
    connected = 0;
    phase = PH_IDLE;
    return;
  }

  if ((phase == PH_SUBS || phase == PH_DISC) && now - t_stage >= APP_STAGE_GAP_MS) {
    t_stage = now;
    if (!staged_step()) {
      phase = PH_READY;
      for (size_t i = 0; i < n_mods; i++) {
        if (mods[i]->on_ready) {
          mods[i]->on_ready();
        }
      }
    }
  }
}
