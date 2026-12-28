/*
 * Grijac na releju (komfor, samostalna maketa): relej JQC-3FF-S-Z (zavojnica 12 V) preko tranzistora BC337,
 * pin HEATER_PIN. Regulacija je termostat sa histerezom i zastitama (common/lib/thermostat.c), a temperatura
 * dolazi sa sobnog senzora (HS3001). Poslije pokretanja je uvijek iskljucen.
 *
 * Spajanje (relej odlemljen sa NE555 modula):
 *   HEATER_PIN --[1 kOhm]-- baza BC337; baza --[10 kOhm]-- GND (relej ne klikne pri resetu i flesanju)
 *   emiter BC337 -- GND (zajednicka masa sa 12 V)
 *   +12 V -- zavojnica releja -- kolektor BC337; 1N4007 preko zavojnice (katoda na +12 V)
 *   +12 V (preko osiguraca) -- COM; NO -- grijac; drugi kraj grijaca -- GND adaptera
 *
 * Kad se maketa spoji u jedan sistem, relejem grijanja upravlja samo energija (docs/rezimi-rada.md,
 * pravilo 5); ovaj modul tada ostaje za samostalno testiranje komfora.
 */
#ifndef HEATER_H
#define HEATER_H

#include <stdint.h>

/* Pin za tranzistor releja (BC337, aktivan visok). Upisan u docs/pinout.md. */
#define HEATER_PORT GPIOD
#define HEATER_PIN GPIO_PIN_1

/* Discovery poruke (topic + payload mora stati u 240 B, vidi docs/mqtt-contract.md). */
#define CFG_HEATER "{\"name\":\"Grijac\",\"uniq_id\":\"komfor_heater\",\"cmd_t\":\"komfor/heater/set\"," \
                   "\"stat_t\":\"komfor/heater\",\"avty_t\":\"komfor/status\",\"dev\":{\"ids\":[\"komfor\"]}}"

#define CFG_HEATER_TGT "{\"name\":\"Grijac cilj C\",\"uniq_id\":\"komfor_heater_tgt\",\"cmd_t\":\"komfor/heater/tgt/set\"," \
                       "\"stat_t\":\"komfor/heater/tgt\",\"min\":15,\"max\":35,\"step\":0.5," \
                       "\"avty_t\":\"komfor/status\",\"dev\":{\"ids\":[\"komfor\"]}}"

#define CFG_HEATER_RELAY "{\"name\":\"Grijac relej\",\"uniq_id\":\"komfor_heater_relay\",\"stat_t\":\"komfor/heater/relay\"," \
                         "\"dev_cla\":\"heat\",\"avty_t\":\"komfor/status\",\"dev\":{\"ids\":[\"komfor\"]}}"

#define CFG_COOLING "{\"name\":\"Hladjenje\",\"uniq_id\":\"komfor_cooling\",\"cmd_t\":\"komfor/cooling/set\"," \
                    "\"stat_t\":\"komfor/cooling\",\"avty_t\":\"komfor/status\",\"dev\":{\"ids\":[\"komfor\"]}}"

/* Bitovi za objavu: sta se promijenilo od zadnje objave. */
#define HEATER_PUB_ENABLED 1u
#define HEATER_PUB_TARGET 2u
#define HEATER_PUB_RELAY 4u
#define HEATER_PUB_COOLING 8u

void heater_init(void);

/* Svaki prolaz glavne petlje: regulacija i postavljanje releja. */
void heater_process(uint32_t now_ms);

void heater_set_enabled(int on);

/* Cilj iz MQTT poruke ("22.5"); vraca 1 ako je ispravan. */
int heater_set_target_text(const uint8_t *text, uint16_t len);
/* Cilj u tisucinkama stepena (granice kao kod termostata 15..35 C); koristi ga izbor scene. */
void heater_set_target_mC(int32_t mC);

int heater_enabled(void);
int heater_relay(void);
int32_t heater_target_mC(void);

/*
 * Hladjenje ventilatorom oko istog cilja (komfor/cooling/set). Sam ventilator pokrece comfort.c: kad se
 * heater_cool_changed() vrati 1, ventilator treba ukljuciti ili iskljuciti prema *on.
 */
void heater_set_cooling(int on);
int heater_cooling_enabled(void);
int heater_cool_changed(int *on);

/* Maska promjena koje treba objaviti (HEATER_PUB_*); 0 ako nema. */
uint8_t heater_pub_pending(void);
void heater_pub_done(uint8_t mask);

/* Sve tri vrijednosti treba ponovo objaviti (pri spajanju na broker). */
void heater_pub_all(void);

#endif /* HEATER_H */
