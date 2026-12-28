#ifndef TFT_UI_H
#define TFT_UI_H

#include <stdint.h>

/*
 * Dashboard za 320x240 displej (landscape): zaglavlje sa vremenom rada, dvije stranice i traka sa dva taba:
 *   STANJE    6 plocica (temperatura, vlaznost, svjetlo, ventilator, DALI, MQTT)
 *   KONTROLE  dugmad: 5 scena, traka, cilj temperature (- / +), grijac, hladjenje, ventilator
 * Dodir se pretvara u dogadjaj (ui_touch), a posao oko njega radi pozivalac. Bez HAL-a: crta preko tri funkcije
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
  int8_t scene;         /* izabrana scena 0..UI_SCENE_COUNT-1, -1 = nijedna */
  int32_t target_mC;    /* cilj temperature u milli-stepenima */
  uint8_t heater_on;    /* regulacija grijanja ukljucena */
  uint8_t relay_on;     /* relej grijaca stvarno drzi */
  uint8_t cooling_on;   /* hladjenje ukljuceno */
  uint8_t strip_pct;    /* LED traka, 0 = ugasena */
} ui_view_t;

#define UI_SCENE_COUNT 5 /* mora biti jednako SCENE_COUNT u scene.h (provjerava test) */

/* Dogadjaji sa dodira. Scene su UI_EV_SCENE0 + indeks scene. */
typedef enum {
  UI_EV_NONE = 0,
  UI_EV_TAB_STATE = 1,
  UI_EV_TAB_CONTROLS = 2,
  UI_EV_STRIP = 3,
  UI_EV_HEATER = 4,
  UI_EV_COOLING = 5,
  UI_EV_FAN = 6,
  UI_EV_TARGET_DEC = 7,
  UI_EV_TARGET_INC = 8,
  UI_EV_SCENE0 = 16
} ui_event_t;

/* Prvi poziv iscrta cijeli ekran, svaki sljedeci samo izmijenjena polja. */
void ui_update(const ui_view_t *v);

/* Koji dogadjaj pogadja tacka (x, y) na datoj stranici (0 = STANJE, 1 = KONTROLE); UI_EV_NONE izvan dugmadi. */
ui_event_t ui_hit_test(uint8_t page, uint16_t x, uint16_t y);

/*
 * Poziva se iz glavne petlje u svakom prolazu (sa now_ms, stanjem dodira i koordinatama). Dogadjaj se vraca
 * jednom, kad se prst podigne: dodir mora trajati bar 30 ms (sitni sum se ignorise) i najvise 2 s, a tacka je
 * ona sa pocetka dodira. Tabovi mijenjaju stranicu sami i vracaju UI_EV_NONE.
 */
ui_event_t ui_touch(uint32_t now_ms, uint8_t down, uint16_t x, uint16_t y);

/* Trenutna stranica (0 ili 1); ui_set_page() je za testove i povratak na pocetnu stranicu. */
uint8_t ui_page(void);
void ui_set_page(uint8_t p);

/* Dodir u zaglavlju ("123,045" dok je ekran dodirnut, inace prazno); ne radi nista dok dashboard nije iscrtan. */
void ui_touch_info(uint8_t down, uint16_t x, uint16_t y);

/* Tekst velikim slovima i ciframa (font 5x7) na proizvoljnom mjestu, za ekrane van dashboarda. */
void ui_text(uint16_t x, uint16_t y, const char *text, uint8_t scale, uint16_t fg, uint16_t bg);

/* Natjera sljedeci ui_update() da iscrta sve ispocetka. */
void ui_invalidate(void);

/* Pomocne funkcije za formatiranje (bez printf-a), vracaju duzinu teksta. */
int ui_fmt_tenths(char *buf, int32_t milli); /* 23456 -> "23.5", -300 -> "-0.3" */
int ui_fmt_int(char *buf, int32_t v);        /* -5 -> "-5" */
int ui_fmt_clock(char *buf, uint32_t secs);  /* 3725 -> "01:02:05", iznad 99 sati ostaje 99:59:59 */

#endif /* TFT_UI_H */
