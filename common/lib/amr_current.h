#ifndef AMR_CURRENT_H
#define AMR_CURRENT_H

#include <stdint.h>

/*
 * AMR Current click (MIKROE-3812): senzor MCR1101-20-5 (+-20 A, 100 mV/A, nula na pola napajanja)
 * i 12-bitni ADC MCP3221 na I2C-u. ADC i senzor su na istom napajanju od 5 V, pa je mjerenje
 * ratiometricno: bez struje ADC daje oko 2048, a 1 A pomjera ocitanje za oko 82.
 * Cista logika bez HAL-a, testira se na racunaru (tests/c/test_amr_current.c).
 */

#define AMR_ADC_MAX 4095u
#define AMR_ADC_ZERO_NOMINAL 2048u

/* MCP3221 salje dva bajta: gornja 4 bita prvog bajta su nule, ostalih 12 bita je rezultat. */
uint16_t amr_mcp3221_decode(const uint8_t raw[2]);

/*
 * Struja u mA iz prosjecnog ocitanja ADC-a i ocitanja pri nultoj struji.
 * mA = (counts - zero) * 5000 mV / 4096 / 100 mV/A * 1000, zaokruzeno na najblize.
 * Predznak zavisi od smjera struje kroz senzor (kako je kabl proveden).
 */
int32_t amr_counts_to_ma(uint16_t counts, uint16_t zero_counts);

/* Snaga u mW za struju ma i napon mv; koristi se apsolutna vrijednost struje. */
uint32_t amr_power_mw(int32_t ma, uint32_t mv);

/* Prosjek vise ocitanja (senzor je sum, a struja grijaca je mala u odnosu na opseg). */
typedef struct {
  uint32_t sum;
  uint16_t count;
} amr_avg_t;

void amr_avg_reset(amr_avg_t *a);
void amr_avg_add(amr_avg_t *a, uint16_t counts);
/* Zaokruzeni prosjek; 0 ako nema ocitanja. */
uint16_t amr_avg_value(const amr_avg_t *a);

/*
 * Formatira hiljaditi dio kao decimalni broj sa tackom (npr. 812 -> "0.812", -50 -> "-0.050",
 * 9744 sa 1 decimalom -> "9.7"). decimals je 1..3. Vraca broj upisanih znakova (bez nule na kraju),
 * ili 0 ako bafer nije dovoljan.
 */
int amr_format_milli(int32_t milli, uint8_t decimals, char *buf, uint16_t size);

#endif /* AMR_CURRENT_H */
