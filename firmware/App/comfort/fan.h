/*
 * Ventilator: PWM 25 kHz na PD12 (TIM4 CH1, AF2). Za 4-pinski PC ventilator signal ide na pin 4 (PWM),
 * a za 3-pinski ili za potpuno gasenje preko N-MOSFET-a (gejt na PD12). Duty ciklus = brzina.
 *
 * Tajmer se postavlja direktno preko registara (kao TIM6 u dali.c), pa nema izmjena u CubeMX-u.
 * Napajanje ventilatora (12 V ili 5 V) je odvojeno od ploce, ali masa mora biti zajednicka.
 */
#ifndef FAN_H
#define FAN_H

#include <stdint.h>

void fan_init(void);

/* Brzina 0..100 %: 0 = izlaz stalno nizak, 100 = stalno visok. */
void fan_set_percent(uint8_t pct);

#endif /* FAN_H */
