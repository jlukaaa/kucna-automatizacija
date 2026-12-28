/*
 * LED traka 12 V (jednobojna): PWM na PD13 (TIM4 CH2, AF2) upravlja N-MOSFET-om (logic-level, npr. IRLZ44N ili
 * STB45NF3LL), a traka je izmedju +12 V i drejna (low-side sklopka). Frekvencija je ista kao kod ventilatora
 * (25 kHz, isti tajmer TIM4), pa treperenja nema.
 *
 * Spajanje:
 *   STRIP_PIN (PD13) --[100 Ohm]-- gejt;  gejt --[10 kOhm]-- GND  (traka ne svijetli pri resetu i flesanju)
 *   sors -- GND adaptera i GND ploce (zajednicka masa!)
 *   +12 V (preko osiguraca 2-3 A) -- plus trake;  minus trake -- drejn
 *
 * strip_init() se poziva poslije fan_init(): ventilator podesi tajmer, a ovdje se dodaje drugi kanal.
 * Poslije pokretanja je traka uvijek ugasena.
 */
#ifndef STRIP_H
#define STRIP_H

#include <stddef.h>
#include <stdint.h>

/* Pin za gejt MOSFET-a. Upisan u docs/pinout.md. */
#define STRIP_PORT GPIOD
#define STRIP_PIN GPIO_PIN_13

/* Discovery poruka (topic + payload mora stati u 240 B, vidi docs/mqtt-contract.md). */
#define CFG_STRIP "{\"name\":\"LED traka\",\"uniq_id\":\"komfor_strip\",\"cmd_t\":\"komfor/strip/set\"," \
                  "\"stat_t\":\"komfor/strip\",\"bri_cmd_t\":\"komfor/strip/bri/set\",\"bri_scl\":100," \
                  "\"avty_t\":\"komfor/status\",\"dev\":{\"ids\":[\"komfor\"]}}"

void strip_init(void);

void strip_set_on(int on);
/* Sjajnost 1..100 %. 0 gasi traku (a zadnja sjajnost se pamti za sljedece paljenje). */
/* Sjajnost iz scene: 0 gasi, 1..100 pali na toj sjajnosti. */
void strip_set_percent(uint8_t percent);
void strip_set_brightness_text(const uint8_t *text, uint16_t len);

int strip_on(void);
uint8_t strip_percent(void); /* trenutna sjajnost (0 kad je ugasena) */

/* Objavljuje se samo ON/OFF (poruka sa sjajnoscu ne stane u discovery od 240 B); sjajnost HA pamti sam. */
int strip_pub_pending(void);
void strip_pub_done(void);
void strip_pub_all(void);

#endif /* STRIP_H */
