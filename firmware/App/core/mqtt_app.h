/*
 * Zajednicki MQTT sloj: jedan klijent, LWT, pretplate i discovery poruke
 * modula (jedna po jedna zbog lwIP bafera od 256 B).
 */
#ifndef MQTT_APP_H
#define MQTT_APP_H

#include "app_module.h"

void mqtt_app_init(const app_module_t *const *modules, size_t count);
void mqtt_app_process(uint32_t now_ms);

/* 1 kad je klijent spojen i pretplate + discovery poslani. */
int mqtt_app_ready(void);

/* Objavljuje poruku; vraca 1 ako je prihvacena za slanje. */
int mqtt_app_publish(const char *topic, const char *payload, uint8_t retain);

#endif /* MQTT_APP_H */
