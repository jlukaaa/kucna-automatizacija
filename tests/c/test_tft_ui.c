#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "minitest.h"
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
  for (unsigned y = 34; y < 235; y++) {
    for (unsigned x = 157; x < 163; x++) { /* uspravni razmak izmedju kolona */
      CHECK_EQ(0, fb[y][x]);
    }
  }
  for (unsigned row = 0; row < 2; row++) {
    unsigned gy = 34 + 63 + row * 69;
    for (unsigned y = gy; y < gy + 6; y++) { /* vodoravni razmaci izmedju redova */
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

int main(void) {
  test_fmt();
  test_draw_in_bounds();
  test_no_redraw_when_unchanged();
  test_partial_update();
  test_invalidate_redraws();
  test_values_stay_in_tiles();
  test_missing_sensors();

  const char *dump = getenv("UI_DUMP"); /* za pregled izgleda: UI_DUMP=slika.ppm ./test_tft_ui */
  if (dump) {
    ui_view_t v = sample();
    ui_invalidate();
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
