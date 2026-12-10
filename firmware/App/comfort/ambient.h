/*
 * Osvijetljenost sa VEML6035 (Ambient 11 click, adresa 0x29, I2C1 ili I2C2).
 * Senzor moze biti odspojen: tada nema vrijednosti i nista se ne objavljuje.
 */
#ifndef AMBIENT_H
#define AMBIENT_H

#include <stdint.h>

#define CFG_ROOM_LUX "{\"name\":\"Osvijetljenost sobe\",\"uniq_id\":\"komfor_lux_room\",\"stat_t\":\"komfor/room_lux\"," \
                     "\"unit_of_meas\":\"lx\",\"dev_cla\":\"illuminance\",\"avty_t\":\"komfor/status\"," \
                     "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

/* Svaki prolaz glavne petlje: trazi senzor na obje magistrale, konfigurise ga i povremeno cita. */
void ambient_process(uint32_t now_ms);

/* Zadnje svjeze ocitanje u milli-luksima. Vraca 0 ako nema vrijednosti. */
int ambient_get(int32_t *lux_milli);

#endif /* AMBIENT_H */
