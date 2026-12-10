#ifndef SENSOR_MATH_H
#define SENSOR_MATH_H

#include <stddef.h>
#include <stdint.h>

/*
 * Cista matematika bez HAL-a, pa se moze testirati na racunaru.
 *
 * Interni temperaturni senzor STM32F40x (RM0090, ADC1 kanal 16):
 *   T[C] = (Vsense - V25) / Avg_Slope + 25,  V25 = 0.76 V, Avg_Slope = 2.5 mV/C
 * Tipicna tacnost je losa (oko +-1.5 C, izmedju cipova i vise), pa je to
 * orijentaciona vrijednost, ne mjerni instrument.
 */

/* 12-bitni ADC odbirak -> napon u mikrovoltima za dati VREF u mV. */
int32_t sm_adc_to_vsense_uv(uint16_t raw, uint32_t vref_mv);

/* 12-bitni ADC odbirak internog senzora -> temperatura u milistepenima Celzijusa. */
int32_t sm_temp_mC_from_adc(uint16_t raw, uint32_t vref_mv);

/*
 * Formatira milli-vrijednost kao decimalni tekst s tri decimale ("23.456",
 * "-0.500") bez float printf-a (newlib-nano ga ne podrzava po defaultu).
 * Ponasanje povratne vrijednosti isto kao snprintf.
 */
int sm_format_milli(char *buf, size_t size, int32_t milli);

/*
 * Stvarni VREF+ (mV) iz ocitanja internog referenta VREFINT (ADC1 kanal 17,
 * tipicno 1.21 V, tolerancija oko +-2%). Vraca 0 ako je ocitanje 0.
 */
uint32_t sm_vref_mv_from_vrefint(uint16_t raw_vrefint);

/*
 * Renesas HS3001 (Temp&Hum 17 click, I2C adresa 0x44): odgovor na "data fetch" su 4 bajta.
 *   bajt 0-1: bitovi 15:14 = status (0 = vazeci podatak, 1 = zastarjeli), 13:0 = vlaznost (14 bita)
 *   bajt 2-3: bitovi 15:2 = temperatura (14 bita), bitovi 1:0 se ne koriste
 *   RH[%] = vlaznost / (2^14 - 1) * 100,  T[C] = temperatura / (2^14 - 1) * 165 - 40
 * Vraca 1 i popunjava izlaz samo ako je status "vazeci podatak", inace 0.
 */
int sm_hs3001_decode(const uint8_t buf[4], int32_t *temp_mC, uint32_t *rh_milli);

/*
 * Vishay VEML6035 (Ambient 11 click, I2C adresa 0x29), ALS registar 0x04 (16 bita).
 * Rezolucija pri postavkama koje koristimo (SENS = 1 [1/8], DG = 0, GAIN = 0, IT = 100 ms)
 * je 0.1024 lx po odbirku, maksimum oko 6710 lx. Vraca osvijetljenost u milli-luksima.
 */
int32_t sm_veml6035_lux_milli(uint16_t counts);

#endif /* SENSOR_MATH_H */
