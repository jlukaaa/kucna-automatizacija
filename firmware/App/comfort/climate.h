/*
 * Klima prostorije: temperatura i vlaznost sa HS3001 (Temp&Hum 17 click, adresa 0x44, I2C1 ili I2C2).
 * Senzor moze biti odspojen: tada nema vrijednosti i nista se ne objavljuje.
 */
#ifndef CLIMATE_H
#define CLIMATE_H

#include <stdint.h>

/* Discovery poruke (JSON se provjerava u tests/py, duzina topic+payload mora stati u lwIP bafer). */
#define CFG_ROOM_TEMP "{\"name\":\"Temperatura sobe\",\"uniq_id\":\"komfor_temp_room\",\"stat_t\":\"komfor/room_temp\"," \
                      "\"unit_of_meas\":\"°C\",\"dev_cla\":\"temperature\",\"avty_t\":\"komfor/status\"," \
                      "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

#define CFG_ROOM_HUM "{\"name\":\"Vlaznost sobe\",\"uniq_id\":\"komfor_hum_room\",\"stat_t\":\"komfor/room_humidity\"," \
                     "\"unit_of_meas\":\"%\",\"dev_cla\":\"humidity\",\"avty_t\":\"komfor/status\"," \
                     "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

/* Jednom pri startu: skenira I2C1 i I2C2 i pamti adrese koje odgovaraju. */
void climate_init(void);

/* Tekst sa adresama nadjenih uredjaja ("i2c1:29,i2c2:44"), prazan ako nema nijednog. */
const char *climate_scan_result(void);

/* Svaki prolaz glavne petlje: zahtjev za mjerenje, pa ocitavanje poslije ~50 ms. Bez blokiranja. */
void climate_process(uint32_t now_ms);

/* Zadnje vazece mjerenje (temperatura u mC, vlaznost u milli-%). Vraca 0 ako nema svjeze vrijednosti. */
int climate_get(int32_t *temp_mC, uint32_t *rh_milli);

#endif /* CLIMATE_H */
