#ifndef HEX_UTIL_H
#define HEX_UTIL_H

#include <stddef.h>
#include <stdint.h>

/*
 * Pomocne funkcije za UART <-> MQTT most (Zigbee): cista logika bez HAL-a, testira se na racunaru.
 */

/*
 * Parsira tekst sa heksadecimalnim bajtovima ("FE 01 0a" ili "FE010A") u bajtove.
 * Razmaci, tabovi, CR i LF se preskacu. Vraca broj bajtova, ili -1 ako je nesto neispravno
 * (znak koji nije heks cifra, neparan broj cifara ili vise od max bajtova).
 */
int hex_parse(const uint8_t *text, uint16_t len, uint8_t *out, uint16_t max);

/*
 * Pise u dst: heks bajtovi razdvojeni razmakom, pa " | ", pa isti bajtovi kao tekst
 * (nestampani znakovi su '.'), npr. "48 65 6C | Hel". Uvijek zavrsava sa NUL ako je cap > 0.
 * Vraca duzinu teksta (bez NUL) ili 0 ako ne stane u cap.
 */
size_t hex_dump(char *dst, size_t cap, const uint8_t *data, uint8_t n);

#endif /* HEX_UTIL_H */
