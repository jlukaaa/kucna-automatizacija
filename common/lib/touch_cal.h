#ifndef TOUCH_CAL_H
#define TOUCH_CAL_H

#include <stdint.h>

/*
 * Otporni touch (4 zice): cista matematika bez HAL-a, testira se na racunaru.
 * Sirove vrijednosti ADC-a se pretvaraju u piksele afinim preslikavanjem koje se racuna iz tacaka
 * dodira (kalibracija, metoda najmanjih kvadrata, najmanje 3 tacke). Afino preslikavanje pokriva i
 * zamijenjene ose i okrenut smjer, pa orijentacija panela ne mora biti poznata unaprijed.
 */

#define TOUCH_CAL_MAX_POINTS 9

typedef struct {
  int32_t x, y;
} touch_pt_t;

typedef struct {
  float a, b, c; /* x_px = a*rx + b*ry + c */
  float d, e, f; /* y_px = d*rx + e*ry + f */
  uint8_t valid;
} touch_cal_t;

/*
 * Racuna kalibraciju iz n (3..TOUCH_CAL_MAX_POINTS) sirovih tacaka i odgovarajucih tacaka na ekranu.
 * Sa 3 tacke je preslikavanje tacno, a sa vise se greska rasporedi (usrednjavanje suma dodira).
 * Vraca 0 ako su tacke (skoro) na istoj liniji ili ih je premalo/previse.
 */
int touch_cal_fit(const touch_pt_t *raw, const touch_pt_t *scr, unsigned n, touch_cal_t *cal);

/* Isto kao touch_cal_fit za tacno tri tacke. */
int touch_cal_compute(const touch_pt_t raw[3], const touch_pt_t scr[3], touch_cal_t *cal);

/* Sirovu tacku pretvara u piksele i ogranicava na ekran (0..w-1, 0..h-1). */
touch_pt_t touch_cal_apply(const touch_cal_t *cal, touch_pt_t raw, int32_t w, int32_t h);

/* Najveca greska (u pikselima, po osi) preslikavanja na zadatim tackama; govori koliko je kalibracija dobra. */
int32_t touch_cal_max_error(const touch_cal_t *cal, const touch_pt_t *raw, const touch_pt_t *scr, unsigned n);

/* Medijana n (do 15) uzoraka; v se sortira na mjestu. */
uint16_t touch_median(uint16_t *v, unsigned n);

/* Pritisak iz dva ocitanja (12-bit): sto je veci, to je jaci dodir; bez dodira je blizu 0. */
uint16_t touch_pressure(uint16_t z1, uint16_t z2);

/*
 * ADC ove kartice ima VREF+ oko 2,05 V, a ploca panela se napaja sa 3,3 V, pa ocitanje u gornjih ~60% opsega
 * zasiti (4095). Zato se svaka osa mjeri dvaput: normalno (rn) i sa obrnutim polaritetom ploce (rr); jedno od
 * ta dva ocitanja je uvijek ispod zasicenja. Spoj daje vrijednost od 0 do `span` (zbir rn + rr kad su oba
 * ispravna), pa `span` sam uci iz tih uzoraka i ne treba znati stvarni VREF.
 */
#define TOUCH_ADC_VALID_MAX 4000 /* iznad ovoga se ocitanje smatra zasicenim */

typedef struct {
  int32_t span;   /* broj ADC koraka koji odgovara punom naponu ploce */
  uint8_t learned; /* span je izmjeren (a ne pocetna procjena) */
} touch_axis_t;

void touch_axis_init(touch_axis_t *a, int32_t span_guess);
int32_t touch_axis_merge(touch_axis_t *a, uint16_t rn, uint16_t rr);

#endif /* TOUCH_CAL_H */
