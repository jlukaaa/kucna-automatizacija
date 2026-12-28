#ifndef THERMOSTAT_H
#define THERMOSTAT_H

#include <stdint.h>

/*
 * Termostat za grijac na releju: cista logika bez HAL-a, testira se na racunaru.
 *
 * Regulacija: relej se ukljuci kad je temperatura <= cilj - histereza, a iskljuci kad dostigne cilj.
 * Zastite (iskljucuju relej odmah, bez cekanja minimalnog vremena):
 *   - regulacija iskljucena (enabled = 0) ili zabranjena izvana (inhibit = 1),
 *   - nema ispravnog ocitanja temperature (senzor odspojen ili zastario),
 *   - temperatura je na ili iznad sigurnosne granice max_mC.
 * Zastite od cestog prekidanja i predugog rada:
 *   - najkrace vrijeme uklj. i isklj. (min_on_ms, min_off_ms) da se relej ne "mlati" oko cilja,
 *   - najduze neprekidno uklj. (max_on_ms): poslije toga se relej iskljuci, a ponovo ide tek poslije min_off_ms.
 */

#define THERMOSTAT_TARGET_MIN_MC 15000
#define THERMOSTAT_TARGET_MAX_MC 35000

typedef struct {
  /* postavke */
  int32_t target_mC;
  int32_t hyst_mC;
  int32_t max_mC;
  uint32_t min_on_ms, min_off_ms, max_on_ms;
  /* stanje */
  uint8_t enabled;
  uint8_t inhibit; /* spoljna zabrana (npr. ventilator hladi): relej se gasi odmah, kao pri zastitama */
  uint8_t relay;
  uint8_t switched_once; /* relej se bar jednom promijenio (prije toga nema cekanja min_off_ms) */
  uint32_t t_switch;     /* trenutak zadnje promjene releja */
} thermostat_t;

void thermostat_init(thermostat_t *t, int32_t target_mC, int32_t hyst_mC, int32_t max_mC, uint32_t min_on_ms,
                     uint32_t min_off_ms, uint32_t max_on_ms);

/* Postavlja cilj, ogranicen na THERMOSTAT_TARGET_MIN_MC..THERMOSTAT_TARGET_MAX_MC. */
void thermostat_set_target(thermostat_t *t, int32_t target_mC);

/*
 * Jedan korak regulacije. temp_valid = 0 znaci da nema ispravnog ocitanja. Vraca zeljeno stanje releja
 * (1 = ukljucen); isto stanje je i u t->relay.
 */
int thermostat_update(thermostat_t *t, uint32_t now_ms, int temp_valid, int32_t temp_mC);

/*
 * Parsira temperaturu iz MQTT poruke ("22", "22.5", "22,5", do dvije decimale; "22.50" je isto sto i "22.5").
 * Rezultat je u milistepenima (mC), ogranicen na dozvoljeni opseg cilja. Vraca 1 ako je ispravno,
 * 0 ako je prazno, predugo ili ima nedozvoljen znak.
 */
int thermostat_parse_temp(const uint8_t *text, uint16_t len, int32_t *out_mC);

/*
 * Hladjenje (ventilator) oko istog cilja: ukljuci kad je temperatura >= cilj + histereza, iskljuci kad padne na cilj.
 * Zajedno sa grijacem (ukljuci <= cilj - histereza, iskljuci na cilju) drzi temperaturu u pojasu cilj +- histereza.
 * Ventilator nema mehanicke kontakte, pa nema najkraceg vremena rada.
 */
typedef struct {
  int32_t hyst_mC;
  uint8_t enabled;
  uint8_t on;
} cooler_t;

void cooler_init(cooler_t *c, int32_t hyst_mC);

/* Vraca 1 ako ventilator treba da hladi. Bez ispravnog ocitanja ili sa iskljucenim hladjenjem uvijek 0. */
int cooler_update(cooler_t *c, int temp_valid, int32_t temp_mC, int32_t target_mC);

#endif /* THERMOSTAT_H */
