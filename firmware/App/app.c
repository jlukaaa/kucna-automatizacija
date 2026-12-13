#include "app.h"

#include "comfort.h"
#include "energy.h"
#include "main.h"
#include "mqtt_app.h"

/* Svaki podsistem je jedan modul; ovdje se dodaju novi (sigurnost, energija). */
static const app_module_t *const modules[] = {
    &comfort_module,
    &energy_module,
};
#define MODULE_COUNT (sizeof(modules) / sizeof(modules[0]))

void app_init(void) {
  for (size_t i = 0; i < MODULE_COUNT; i++) {
    if (modules[i]->init) {
      modules[i]->init();
    }
  }
  mqtt_app_init(modules, MODULE_COUNT);
}

void app_process(void) {
  uint32_t now = HAL_GetTick();
  mqtt_app_process(now);
  for (size_t i = 0; i < MODULE_COUNT; i++) {
    if (modules[i]->process) {
      modules[i]->process(now);
    }
  }
}
