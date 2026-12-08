/*
 * Interfejs modula aplikacije.
 *
 * Svaki podsistem (komfor, sigurnost, energija) je jedan modul koji pise svoj
 * vlasnik u App/<podsistem>/. Modul ne drzi MQTT klijent: samo opisuje sta
 * objavljuje (discovery), na sta se pretplacuje i kako reaguje, a o vezi sa
 * brokerom brine zajednicki sloj mqtt_app.
 */
#ifndef APP_MODULE_H
#define APP_MODULE_H

#include <stddef.h>
#include <stdint.h>

/* Jedna Home Assistant discovery poruka (topic + JSON payload). */
typedef struct {
  const char *topic;
  const char *payload;
} mqtt_discovery_t;

typedef struct {
  const char *name;

  /* Jednom pri startu, poslije inicijalizacije periferija. */
  void (*init)(void);

  /* Poziva se u svakom prolazu glavne petlje (bez blokiranja, bez HAL_Delay). */
  void (*process)(uint32_t now_ms);

  /* Poziva se jednom poslije svake (re)konekcije, kad su pretplate i discovery
   * poslani. Ovdje modul objavljuje pocetno stanje. Moze biti NULL. */
  void (*on_ready)(void);

  /* Dolazna poruka. Vraca 1 ako ju je modul obradio. Moze biti NULL. */
  int (*on_message)(const char *topic, const uint8_t *data, uint16_t len);

  const mqtt_discovery_t *discovery;
  size_t discovery_count;

  const char *const *subscriptions;
  size_t subscription_count;
} app_module_t;

#endif /* APP_MODULE_H */
