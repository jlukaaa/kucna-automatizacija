#ifndef PWM_UTIL_H
#define PWM_UTIL_H

#include <stdint.h>

/*
 * Pomocne funkcije za PWM izlaz (ventilator): cista logika bez HAL-a, testira se na racunaru.
 */

/*
 * Broj otkucaja tajmera u kojima je izlaz visok, za duty ciklus pct (0..100 %) pri periodi od
 * period_ticks otkucaja (ARR + 1). pct iznad 100 se svodi na 100. 0 daje 0 (izlaz stalno nizak),
 * 100 daje period_ticks (izlaz stalno visok).
 */
uint32_t pwm_duty_ticks(uint8_t pct, uint32_t period_ticks);

/*
 * Parsira procenat iz MQTT poruke ("0".."100", do 3 cifre). Vrijednost iznad 100 se svodi na 100.
 * Vraca 1 ako je ispravno (rezultat u *out), 0 ako je prazno, predugo ili ima znak koji nije cifra.
 */
int parse_percent(const uint8_t *text, uint16_t len, uint8_t *out);

#endif /* PWM_UTIL_H */
