#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "minitest.h"
#include "scene.h"
#include "tft_ui.h"

/* Lazni displej: framebuffer 320x240 + provjera da se nikad ne pise izvan prozora i ekrana. */
static uint16_t fb[UI_HEIGHT][UI_WIDTH];
static unsigned calls, oob, win_errors;
static unsigned wx0, wy0, wx1, wy1, wcur, warea;

static void put(unsigned x, unsigned y, uint16_t c) {
  if (x >= UI_WIDTH || y >= UI_HEIGHT) {
    oob++;
    return;
  }
  fb[y][x] = c;
}

void tft_hw_fill(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c) {
  calls++;
  if (x + w > UI_WIDTH || y + h > UI_HEIGHT) {
    oob++;
    return;
  }
  for (unsigned j = 0; j < h; j++) {
    for (unsigned i = 0; i < w; i++) {
      fb[y + j][x + i] = c;
    }
  }
}

void tft_hw_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  calls++;
  if (warea && wcur != warea) {
    win_errors++; /* prethodni prozor nije do kraja popunjen */
  }
  wx0 = x0;
  wy0 = y0;
  wx1 = x1;
  wy1 = y1;
  wcur = 0;
  warea = (unsigned)(x1 - x0 + 1u) * (y1 - y0 + 1u);
  if (x1 >= UI_WIDTH || y1 >= UI_HEIGHT || x1 < x0 || y1 < y0) {
    oob++;
  }
}

void tft_hw_pixel(uint16_t c) {
  calls++;
  if (wcur >= warea) {
    win_errors++; /* vise piksela nego sto staje u prozor */
    return;
  }
  unsigned w = wx1 - wx0 + 1u;
  put(wx0 + wcur % w, wy0 + wcur / w, c);
  wcur++;
}

static void reset_fb(void) {
  memset(fb, 0xAA, sizeof(fb));
  calls = oob = win_errors = 0;
  warea = wcur = 0;
}

static void test_fmt(void) {
  char b[16];
  ui_fmt_tenths(b, 23456);
  CHECK(strcmp(b, "23.5") == 0);
  ui_fmt_tenths(b, 23449);
  CHECK(strcmp(b, "23.4") == 0);
  ui_fmt_tenths(b, -300);
  CHECK(strcmp(b, "-0.3") == 0);
  ui_fmt_tenths(b, -20);
  CHECK(strcmp(b, "0.0") == 0);
  ui_fmt_tenths(b, 0);
  CHECK(strcmp(b, "0.0") == 0);
  ui_fmt_tenths(b, 100000);
  CHECK(strcmp(b, "100.0") == 0);
  ui_fmt_tenths(b, -12345);
  CHECK(strcmp(b, "-12.3") == 0);
  CHECK_EQ(4, ui_fmt_tenths(b, 21000));
  CHECK(strcmp(b, "21.0") == 0);

  ui_fmt_int(b, 0);
  CHECK(strcmp(b, "0") == 0);
  ui_fmt_int(b, 7);
  CHECK(strcmp(b, "7") == 0);
  ui_fmt_int(b, -5);
  CHECK(strcmp(b, "-5") == 0);
  ui_fmt_int(b, 65535);
  CHECK(strcmp(b, "65535") == 0);
  CHECK_EQ(11, ui_fmt_int(b, INT32_MIN));
  CHECK(strcmp(b, "-2147483648") == 0);

  ui_fmt_clock(b, 0);
  CHECK(strcmp(b, "00:00:00") == 0);
  ui_fmt_clock(b, 3725);
  CHECK(strcmp(b, "01:02:05") == 0);
  ui_fmt_clock(b, 99u * 3600u + 3599u);
  CHECK(strcmp(b, "99:59:59") == 0);
  ui_fmt_clock(b, 1000000u);
  CHECK(strcmp(b, "99:59:59") == 0);
}

static ui_view_t sample(void) {
  ui_view_t v = {0};
  v.temp_ok = 1;
  v.temp_mC = 23456;
  v.hum_ok = 1;
  v.rh_milli = 48200;
  v.lux_ok = 1;
  v.lux_milli = 312400;
  v.fan_pct = 60;
  v.dali_pct = 0;
  v.mqtt_ok = 1;
  v.uptime_s = 3725;
  return v;
}

static void test_draw_in_bounds(void) {
  ui_invalidate();
  reset_fb();
  ui_view_t v = sample();
  ui_update(&v);
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
  CHECK(calls > 1000);
}

static void test_no_redraw_when_unchanged(void) {
  ui_invalidate();
  ui_view_t v = sample();
  ui_update(&v);
  reset_fb();
  ui_update(&v);
  CHECK_EQ(0, calls); /* nista se nije promijenilo, nema upisa u displej */
}

static void test_partial_update(void) {
  ui_invalidate();
  ui_view_t v = sample();
  ui_update(&v);
  reset_fb();
  v.temp_mC = 24500;
  ui_update(&v);
  CHECK(calls > 0);
  CHECK(calls < 6000); /* jedna vrijednost, ne cijeli ekran */
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
}

static void test_invalidate_redraws(void) {
  ui_view_t v = sample();
  ui_update(&v);
  ui_invalidate();
  reset_fb();
  ui_update(&v);
  CHECK(calls > 1000);
}

/* Najduze vrijednosti ne smiju izaci iz plocice: razmaci izmedju plocica ostaju boje ekrana. */
static void test_values_stay_in_tiles(void) {
  ui_view_t v = sample();
  v.temp_mC = -12345;
  v.lux_milli = 999999999;
  v.rh_milli = 200000;
  v.fan_pct = 100;
  v.dali_pct = 100;
  ui_invalidate();
  reset_fb();
  ui_update(&v);
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
  for (unsigned y = 34; y < 198; y++) {
    for (unsigned x = 157; x < 163; x++) { /* uspravni razmak izmedju kolona */
      CHECK_EQ(0, fb[y][x]);
    }
  }
  for (unsigned row = 0; row < 2; row++) {
    unsigned gy = 34 + 52 + row * 56;
    for (unsigned y = gy; y < gy + 4; y++) { /* vodoravni razmaci izmedju redova */
      for (unsigned x = 6; x < 314; x++) {
        CHECK_EQ(0, fb[y][x]);
      }
    }
  }
}

static void test_missing_sensors(void) {
  ui_view_t v = sample();
  v.temp_ok = v.hum_ok = v.lux_ok = 0;
  v.mqtt_ok = 0;
  ui_invalidate();
  reset_fb();
  ui_update(&v);
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
}

static void test_touch_info(void) {
  ui_view_t v = sample();
  ui_invalidate();
  reset_fb();
  ui_touch_info(1, 10, 20); /* dashboard jos nije iscrtan: nista se ne crta */
  CHECK_EQ(0, calls);

  ui_update(&v);
  reset_fb();
  ui_touch_info(1, 123, 45);
  CHECK(calls > 0);
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
  reset_fb();
  ui_touch_info(1, 123, 45); /* isto, bez novog upisa */
  CHECK_EQ(0, calls);
  ui_touch_info(1, 9999, 9999); /* ogranicava se na 999,999 i ostaje u zaglavlju */
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
  ui_touch_info(0, 0, 0);
  CHECK(calls > 0);

  /* poslije ponovnog iscrtavanja dashboarda tekst dodira se mora opet moci pojaviti */
  ui_touch_info(1, 7, 8);
  ui_invalidate();
  ui_update(&v);
  reset_fb();
  ui_touch_info(1, 7, 8);
  CHECK(calls > 0);
}

/* ---- stranica KONTROLE i dodir ---- */

typedef struct { unsigned x, y, w, h; } rect_t;

/* Dugmad i polje cilja: ocekivani pravougaonici (isti redoslijed kao ocekivani dogadjaji). */
static const struct { rect_t r; int ev; } expect[] = {
    {{6, 34, 100, 38}, UI_EV_SCENE0 + 0}, {{110, 34, 100, 38}, UI_EV_SCENE0 + 1}, {{214, 34, 100, 38}, UI_EV_SCENE0 + 2},
    {{6, 76, 100, 38}, UI_EV_SCENE0 + 3}, {{110, 76, 100, 38}, UI_EV_SCENE0 + 4}, {{214, 76, 100, 38}, UI_EV_STRIP},
    {{6, 118, 100, 38}, UI_EV_TARGET_DEC},                                        {{214, 118, 100, 38}, UI_EV_TARGET_INC},
    {{6, 160, 100, 40}, UI_EV_HEATER},    {{110, 160, 100, 40}, UI_EV_COOLING},   {{214, 160, 100, 40}, UI_EV_FAN},
};
#define NEXPECT (sizeof(expect) / sizeof(expect[0]))

static void test_scene_count_matches(void) {
  CHECK_EQ(SCENE_COUNT, UI_SCENE_COUNT);
}

static void test_hit_test(void) {
  for (unsigned i = 0; i < NEXPECT; i++) {
    const rect_t *r = &expect[i].r;
    CHECK_EQ(expect[i].ev, ui_hit_test(1, r->x + r->w / 2, r->y + r->h / 2));
    CHECK_EQ(expect[i].ev, ui_hit_test(1, r->x, r->y));                         /* gornji lijevi ugao je unutra */
    CHECK_EQ(expect[i].ev, ui_hit_test(1, r->x + r->w - 1, r->y + r->h - 1));   /* donji desni je unutra */
    CHECK_EQ(UI_EV_NONE, ui_hit_test(0, r->x + r->w / 2, r->y + r->h / 2));     /* na stranici STANJE nema dugmadi */
  }
  CHECK_EQ(UI_EV_NONE, ui_hit_test(1, 108, 50));   /* razmak izmedju kolona */
  CHECK_EQ(UI_EV_NONE, ui_hit_test(1, 50, 73));    /* razmak izmedju redova */
  CHECK_EQ(UI_EV_NONE, ui_hit_test(1, 160, 137));  /* polje cilja nije dugme */
  CHECK_EQ(UI_EV_NONE, ui_hit_test(1, 160, 10));   /* zaglavlje */
  CHECK_EQ(UI_EV_NONE, ui_hit_test(1, 400, 400));  /* izvan ekrana */
  /* tabovi rade na obje stranice */
  for (unsigned pg = 0; pg < 2; pg++) {
    CHECK_EQ(UI_EV_TAB_STATE, ui_hit_test(pg, 80, 220));
    CHECK_EQ(UI_EV_TAB_CONTROLS, ui_hit_test(pg, 240, 220));
    CHECK_EQ(UI_EV_NONE, ui_hit_test(pg, 159, 220)); /* razmak izmedju tabova */
    CHECK_EQ(UI_EV_NONE, ui_hit_test(pg, 2, 220));
  }
}

static void test_layout_no_overlap(void) {
  for (unsigned i = 0; i < NEXPECT; i++) {
    const rect_t *a = &expect[i].r;
    CHECK(a->x + a->w <= UI_WIDTH);
    CHECK(a->y >= 34 && a->y + a->h <= 204); /* iznad trake sa tabovima */
    for (unsigned j = i + 1; j < NEXPECT; j++) {
      const rect_t *b = &expect[j].r;
      int overlap = a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h;
      CHECK(!overlap);
    }
  }
}

static ui_view_t sample_controls(void) {
  ui_view_t v = sample();
  v.scene = 1;
  v.target_mC = 28000;
  v.heater_on = 1;
  v.relay_on = 0;
  v.cooling_on = 0;
  v.strip_pct = 40;
  v.fan_pct = 0;
  return v;
}

static void test_controls_draw(void) {
  ui_set_page(1);
  ui_view_t v = sample_controls();
  reset_fb();
  ui_update(&v);
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
  CHECK(calls > 1000);
  /* razmaci izmedju dugmadi ostaju boje ekrana (tekst ne izlazi iz dugmeta) */
  for (unsigned y = 34; y < 200; y++) {
    for (unsigned x = 106; x < 110; x++) {
      CHECK_EQ(0, fb[y][x]);
    }
    for (unsigned x = 210; x < 214; x++) {
      CHECK_EQ(0, fb[y][x]);
    }
  }
  for (unsigned gy = 72; gy < 76; gy++) {
    for (unsigned x = 6; x < 314; x++) {
      CHECK_EQ(0, fb[gy][x]);
    }
  }
  for (unsigned gy = 114; gy < 118; gy++) {
    for (unsigned x = 6; x < 314; x++) {
      CHECK_EQ(0, fb[gy][x]);
    }
  }
  for (unsigned gy = 156; gy < 160; gy++) {
    for (unsigned x = 6; x < 314; x++) {
      CHECK_EQ(0, fb[gy][x]);
    }
  }
  /* iznad trake sa tabovima ostaje razmak od 4 px */
  for (unsigned gy = 200; gy < 204; gy++) {
    for (unsigned x = 0; x < UI_WIDTH; x++) {
      CHECK_EQ(0, fb[gy][x]);
    }
  }
  /* ista slika, bez promjena: nema upisa */
  reset_fb();
  ui_update(&v);
  CHECK_EQ(0, calls);
  ui_set_page(0);
}

static void test_controls_partial_update(void) {
  ui_set_page(1);
  ui_view_t v = sample_controls();
  ui_update(&v);
  reset_fb();
  v.scene = 2; /* promijene se dva dugmeta (stara i nova scena) */
  ui_update(&v);
  CHECK(calls > 0);
  CHECK(calls < 12000);
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
  reset_fb();
  v.target_mC = 28500; /* samo polje cilja */
  ui_update(&v);
  CHECK(calls > 0);
  CHECK(calls < 3000);
  reset_fb();
  v.heater_on = 1;
  v.relay_on = 1; /* grijac stvarno grije: dugme mijenja boju */
  ui_update(&v);
  CHECK(calls > 0);
  CHECK_EQ(0, oob);
  v.scene = -1; /* nijedna scena nije izabrana */
  v.target_mC = 15000;
  v.strip_pct = 0;
  v.cooling_on = 1;
  v.fan_pct = 100;
  ui_update(&v);
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
  ui_set_page(0);
}

/* Simulira dodir: x,y drzano `hold` ms, pa `gap` ms bez dodira. Vraca dogadjaj (prvi koji nije NONE). */
static ui_event_t tap_at(uint32_t *now, uint16_t x, uint16_t y, uint32_t hold, uint32_t gap) {
  ui_event_t out = UI_EV_NONE;
  for (uint32_t t = 0; t < hold; t += 5) {
    ui_event_t e = ui_touch(*now, 1, x, y);
    if (e != UI_EV_NONE) {
      out = e;
    }
    *now += 5;
  }
  for (uint32_t t = 0; t < gap; t += 5) {
    ui_event_t e = ui_touch(*now, 0, 0, 0);
    if (e != UI_EV_NONE) {
      out = e;
    }
    *now += 5;
  }
  return out;
}

static void test_touch_events(void) {
  ui_view_t v = sample_controls();
  uint32_t now = 1000;
  ui_set_page(1);
  ui_update(&v);
  CHECK_EQ(UI_EV_SCENE0 + 3, tap_at(&now, 50, 95, 100, 100)); /* normalan dodir na "Noc" */
  CHECK_EQ(UI_EV_FAN, tap_at(&now, 260, 180, 80, 100));
  CHECK_EQ(UI_EV_TARGET_INC, tap_at(&now, 260, 137, 60, 100));
  CHECK_EQ(UI_EV_NONE, tap_at(&now, 50, 95, 15, 100));     /* prekratko: sum */
  CHECK_EQ(UI_EV_NONE, tap_at(&now, 50, 95, 2500, 100));   /* predugo: ne racuna se */
  CHECK_EQ(UI_EV_NONE, tap_at(&now, 160, 137, 100, 100));  /* polje cilja nije dugme */
  CHECK_EQ(UI_EV_NONE, tap_at(&now, 108, 50, 100, 100));   /* razmak */

  /* dogadjaj stize jednom, tek kad se prst podigne */
  ui_event_t e = UI_EV_NONE;
  for (int i = 0; i < 20; i++, now += 5) {
    e = ui_touch(now, 1, 50, 95);
    CHECK_EQ(UI_EV_NONE, e); /* dok drzi, nema dogadjaja */
  }
  int count = 0;
  for (int i = 0; i < 40; i++, now += 5) {
    if (ui_touch(now, 0, 0, 0) != UI_EV_NONE) {
      count++;
    }
  }
  CHECK_EQ(1, count);

  /* kratak prekid usred dodira (sum u ocitavanju) ne razdvaja dodir na dva */
  for (int i = 0; i < 10; i++, now += 5) {
    ui_touch(now, 1, 260, 180);
  }
  ui_touch(now, 0, 0, 0);
  now += 5;
  for (int i = 0; i < 10; i++, now += 5) {
    ui_touch(now, 1, 260, 180);
  }
  count = 0;
  for (int i = 0; i < 40; i++, now += 5) {
    if (ui_touch(now, 0, 0, 0) == UI_EV_FAN) {
      count++;
    }
  }
  CHECK_EQ(1, count);

  /* tacka je sa pocetka ustaljenog dodira, a ne sa zadnjeg (prst se pri podizanju mice) */
  for (int i = 0; i < 20; i++, now += 5) {
    ui_touch(now, 1, (i < 15) ? 50 : 150, (i < 15) ? 95 : 137);
  }
  e = UI_EV_NONE;
  for (int i = 0; i < 40; i++, now += 5) {
    ui_event_t x = ui_touch(now, 0, 0, 0);
    if (x != UI_EV_NONE) {
      e = x;
    }
  }
  CHECK_EQ(UI_EV_SCENE0 + 3, e);
  ui_set_page(0);
}

static void test_tabs_switch_pages(void) {
  ui_view_t v = sample_controls();
  uint32_t now = 5000;
  ui_set_page(0);
  ui_update(&v);
  CHECK_EQ(0, ui_page());
  CHECK_EQ(UI_EV_NONE, tap_at(&now, 240, 220, 100, 100)); /* tab KONTROLE: stranica se mijenja, dogadjaja nema */
  CHECK_EQ(1, ui_page());
  reset_fb();
  ui_update(&v);
  CHECK(calls > 1000); /* nova stranica se iscrtava cijela */
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
  CHECK_EQ(UI_EV_SCENE0, tap_at(&now, 50, 50, 100, 100)); /* sada rade dugmad */
  CHECK_EQ(UI_EV_NONE, tap_at(&now, 80, 220, 100, 100));  /* nazad na STANJE */
  CHECK_EQ(0, ui_page());
  ui_update(&v);
  CHECK_EQ(UI_EV_NONE, tap_at(&now, 50, 50, 100, 100));   /* na stranici STANJE dugmadi nema */
  /* dodir prije nego je ista iscrtano se ignorise */
  ui_invalidate();
  CHECK_EQ(UI_EV_NONE, tap_at(&now, 240, 220, 100, 100));
  CHECK_EQ(0, ui_page());
  ui_set_page(0);
}

int main(void) {
  test_fmt();
  test_draw_in_bounds();
  test_no_redraw_when_unchanged();
  test_partial_update();
  test_invalidate_redraws();
  test_values_stay_in_tiles();
  test_missing_sensors();
  test_touch_info();
  test_scene_count_matches();
  test_hit_test();
  test_layout_no_overlap();
  test_controls_draw();
  test_controls_partial_update();
  test_touch_events();
  test_tabs_switch_pages();

  const char *dump = getenv("UI_DUMP"); /* za pregled izgleda: UI_DUMP=slika.ppm ./test_tft_ui */
  if (dump) {
    ui_view_t v = sample_controls();
    ui_set_page(getenv("UI_PAGE") ? 1 : 0);
    ui_update(&v);
    FILE *f = fopen(dump, "wb");
    if (f) {
      fprintf(f, "P6\n%u %u\n255\n", UI_WIDTH, UI_HEIGHT);
      for (unsigned y = 0; y < UI_HEIGHT; y++) {
        for (unsigned x = 0; x < UI_WIDTH; x++) {
          uint16_t c = fb[y][x];
          fputc(((c >> 11) & 31) * 255 / 31, f);
          fputc(((c >> 5) & 63) * 255 / 63, f);
          fputc((c & 31) * 255 / 31, f);
        }
      }
      fclose(f);
    }
  }
  return MT_RESULT();
}
