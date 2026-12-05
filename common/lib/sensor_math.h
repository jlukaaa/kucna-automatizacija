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

#endif /* SENSOR_MATH_H */
