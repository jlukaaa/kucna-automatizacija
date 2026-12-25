#ifndef TFT_UI_H
#define TFT_UI_H

#include <stdint.h>

/*
 * Dashboard za 320x240 displej (landscape): zaglavlje sa vremenom rada i 6 plocica
 * (temperatura, vlaznost, svjetlo, ventilator, DALI, MQTT). Bez HAL-a: crta preko tri funkcije
 * koje daje drajver displeja (tft.c), a na racunaru ih zamjenjuje test (tests/c/test_tft_ui.c).
 * Iscrtava se samo ono sto se promijenilo, pa je osvjezavanje jeftino.
 */

#define UI_WIDTH 320u
#define UI_HEIGHT 240u

/* Funkcije koje daje drajver displeja. Prozor se popunjava piksel po piksel, red po red, s lijeva na desno. */
void tft_hw_fill(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t rgb565);
void tft_hw_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void tft_hw_pixel(uint16_t rgb565);

typedef struct {
  uint8_t temp_ok;      /* 1 ako je temperatura soba vazeca */
  int32_t temp_mC;      /* milli-stepeni Celzijusa */
  uint8_t hum_ok;
  uint32_t rh_milli;    /* milli-posto */
  uint8_t lux_ok;
  int32_t lux_milli;    /* milli-luksi */
  uint8_t fan_pct;      /* 0 = ugasen */
  uint8_t dali_pct;     /* 0 = ugasen */
  uint8_t mqtt_ok;
  uint32_t uptime_s;
} ui_view_t;

/* Prvi poziv iscrta cijeli ekran, svaki sljedeci samo izmijenjena polja. */
void ui_update(const ui_view_t *v);

/* Natjera sljedeci ui_update() da iscrta sve ispocetka. */
void ui_invalidate(void);

/* Pomocne funkcije za formatiranje (bez printf-a), vracaju duzinu teksta. */
int ui_fmt_tenths(char *buf, int32_t milli); /* 23456 -> "23.5", -300 -> "-0.3" */
int ui_fmt_int(char *buf, int32_t v);        /* -5 -> "-5" */
int ui_fmt_clock(char *buf, uint32_t secs);  /* 3725 -> "01:02:05", iznad 99 sati ostaje 99:59:59 */

#endif /* TFT_UI_H */
