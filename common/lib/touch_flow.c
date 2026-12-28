#include "touch_flow.h"

#include "tft_ui.h"
#include "touch_cal.h"

/* Stanja: kalibracija, provjera, rad. */

enum { ST_OFF, ST_WAIT_TFT, ST_CAL_DRAW, ST_CAL_PRESS, ST_CAL_RELEASE, ST_VERIFY_DRAW, ST_VERIFY, ST_RUN, ST_CAL_FAIL };

#define COL_BLACK 0x0000u
#define COL_WHITE 0xFFFFu
#define COL_RED 0xF800u
#define COL_GREEN 0x07E0u
#define COL_GREY 0xAD55u

#define CAL_COLLECT 16u         /* uzoraka po tacki */
#define CAL_SKIP 4u             /* prvi uzorci poslije dodira su nepouzdani */
#define CAL_TIMEOUT_MS 60000u
#define VERIFY_TIMEOUT_MS 30000u
#define FAIL_SHOW_MS 8000u /* koliko dugo ostaje ekran sa razlogom neuspjele kalibracije */

/*
 * Sredina i cetiri ugla (24 px od ruba, krst je poluvelicine 14 px); preslikavanje se racuna metodom najmanjih
 * kvadrata. Sredina ide prva: u njoj su oba polariteta ispravna, pa se tu uci raspon ose (touch_axis_merge).
 */
#define CAL_POINTS 5u
#define CAL_MAX_ERROR_PX 15
static const touch_pt_t cal_targets[CAL_POINTS] = {{160, 120}, {24, 24}, {296, 24}, {296, 216}, {24, 216}};

/* Dugme OK u provjeri: veliko, u sredini pri dnu, da ga ne treba traziti u uglu. */
#define OK_X 110
#define OK_Y 186
#define OK_W 100
#define OK_H 40

static uint8_t state = ST_WAIT_TFT;
static uint32_t t_last, t_state;
static touch_cal_t cal;
static touch_pt_t raw_pts[CAL_POINTS];
static int32_t cal_error;
static unsigned cal_idx;
static unsigned collected, skipped;
static int32_t sum_x, sum_y;
static int32_t min_x, max_x, min_y, max_y;
static touch_pt_t spread[CAL_POINTS]; /* rasipanje sirovih uzoraka po tacki */

static uint8_t down;
static uint8_t debounce;
static uint16_t cur_x, cur_y;

static void collect_reset(void) {
  collected = 0;
  skipped = 0;
  sum_x = sum_y = 0;
  min_x = min_y = 0x7FFFFFFF;
  max_x = max_y = -1;
}

static void set_state(uint8_t s, uint32_t now) {
  state = s;
  t_state = now;
}

static void cross(touch_pt_t c, uint16_t col) {
  tft_hw_fill((uint16_t)(c.x - 14), (uint16_t)(c.y - 1), 29, 3, col);
  tft_hw_fill((uint16_t)(c.x - 1), (uint16_t)(c.y - 14), 3, 29, col);
}

static void draw_cal_screen(unsigned idx) {
  char t[] = "KRIZ 1/5";
  t[5] = (char)('1' + idx);
  tft_hw_fill(0, 0, 320, 240, COL_BLACK);
  ui_text(90, 56, "KALIBRACIJA", 2, COL_WHITE, COL_BLACK);
  ui_text(114, 78, t, 2, COL_GREY, COL_BLACK);
  ui_text(8, 232, "DODIRNI SREDINU KRIZA I DRZI", 1, COL_GREY, COL_BLACK);
  cross(cal_targets[idx], COL_RED);
}

/* Broj sa vodecim nulama u zadanoj sirini (za ispis sirovih vrijednosti). */
static void fmt_pad(char *out, int v, unsigned w) {
  for (unsigned i = w; i > 0; i--) {
    out[i - 1] = (char)('0' + v % 10);
    v /= 10;
  }
  out[w] = 0;
}

static void show_raw(touch_pt_t raw, uint16_t z, touch_pt_t px) {
  char line[40], n[8];
  unsigned o = 0;
  const char *tag[4] = {"X", " Y", " Z", " PX"};
  int val[4] = {raw.x, raw.y, z, px.x};
  for (int i = 0; i < 4; i++) {
    for (const char *t = tag[i]; *t; t++) {
      line[o++] = *t;
    }
    fmt_pad(n, val[i], 4);
    for (const char *t = n; *t; t++) {
      line[o++] = *t;
    }
  }
  line[o++] = ' ';
  fmt_pad(n, px.y, 4);
  for (const char *t = n; *t; t++) {
    line[o++] = *t;
  }
  line[o] = 0;
  ui_text(8, 230, line, 1, COL_GREY, COL_BLACK);
}

/* Dodaje tekst, odnosno broj sa vodecim nulama, u liniju (za ispis razloga neuspjele kalibracije). */
static void put_s(char *line, unsigned *o, const char *t) {
  while (*t) {
    line[(*o)++] = *t++;
  }
  line[*o] = 0;
}

static void put_n(char *line, unsigned *o, int32_t v, unsigned w) {
  char n[8];
  if (v < 0) {
    v = 0;
  }
  if (v > 9999) {
    v = 9999;
  }
  fmt_pad(n, (int)v, w);
  put_s(line, o, n);
}

/* Ekran sa sirovim vrijednostima svake tacke, rasipanjem uzoraka i greskom; ostaje FAIL_SHOW_MS. */
static void show_fail(void) {
  tft_hw_fill(0, 0, 320, 240, COL_BLACK);
  ui_text(8, 6, "LOSA KALIBRACIJA", 2, COL_RED, COL_BLACK);
  char line[48];
  unsigned o = 0;
  line[0] = 0;
  put_s(line, &o, "NAJVECA GRESKA ");
  if (cal_error < 0) {
    put_s(line, &o, "(FIT NE RADI)");
  } else {
    put_n(line, &o, cal_error, 4);
    put_s(line, &o, " PX, DOZVOLJENO 15");
  }
  ui_text(8, 30, line, 1, COL_GREY, COL_BLACK);
  ui_text(8, 46, "TACKA  SIROVO X,Y     RASIPANJE  EKRAN", 1, COL_GREY, COL_BLACK);
  for (unsigned i = 0; i < CAL_POINTS; i++) {
    o = 0;
    line[0] = 0;
    put_n(line, &o, (int32_t)i + 1, 1);
    put_s(line, &o, "      ");
    put_n(line, &o, raw_pts[i].x, 4);
    put_s(line, &o, ",");
    put_n(line, &o, raw_pts[i].y, 4);
    put_s(line, &o, "      ");
    put_n(line, &o, spread[i].x, 3);
    put_s(line, &o, ",");
    put_n(line, &o, spread[i].y, 3);
    put_s(line, &o, "    ");
    if (cal_error >= 0) {
      touch_pt_t p = touch_cal_apply(&cal, raw_pts[i], 320, 240);
      put_n(line, &o, p.x, 3);
      put_s(line, &o, ",");
      put_n(line, &o, p.y, 3);
    } else {
      put_s(line, &o, "---,---");
    }
    ui_text(8, (uint16_t)(62 + 14 * i), line, 1, COL_WHITE, COL_BLACK);
  }
  ui_text(8, 140, "CILJ:  1=160,120 2=024,024 3=296,024", 1, COL_GREY, COL_BLACK);
  ui_text(8, 154, "       4=296,216 5=024,216", 1, COL_GREY, COL_BLACK);
  ui_text(8, 232, "PONOVNO POCINJE ZA 8 S", 1, COL_GREY, COL_BLACK);
}

static void finish(uint32_t now) {
  set_state(ST_RUN, now);
  ui_invalidate(); /* dashboard se iscrtava ispocetka */
}

void touch_flow_process(uint32_t now, int tft_ok) {
  if (now - t_last < 10u) {
    return;
  }
  t_last = now;

  touch_pt_t raw = {0, 0};
  uint16_t z;

  switch (state) {
    case ST_WAIT_TFT:
      if (tft_ok) {
        cal_idx = 0;
        set_state(ST_CAL_DRAW, now);
      }
      return;

    case ST_CAL_DRAW:
      draw_cal_screen(cal_idx);
      collect_reset();
      set_state(ST_CAL_PRESS, now);
      return;

    case ST_CAL_PRESS:
      if (now - t_state > CAL_TIMEOUT_MS) { /* niko ne dodiruje: bez touch-a, dashboard ide dalje */
        cal.valid = 0;
        finish(now);
        return;
      }
      z = touch_hw_read(&raw);
      if (z == 0) {
        collect_reset(); /* dodir mora trajati dok se ne skupi dovoljno uzoraka */
        return;
      }
      if (skipped < CAL_SKIP) {
        skipped++;
        return;
      }
      sum_x += raw.x;
      sum_y += raw.y;
      min_x = raw.x < min_x ? raw.x : min_x;
      max_x = raw.x > max_x ? raw.x : max_x;
      min_y = raw.y < min_y ? raw.y : min_y;
      max_y = raw.y > max_y ? raw.y : max_y;
      if (++collected >= CAL_COLLECT) {
        raw_pts[cal_idx].x = sum_x / (int32_t)CAL_COLLECT;
        raw_pts[cal_idx].y = sum_y / (int32_t)CAL_COLLECT;
        spread[cal_idx].x = max_x - min_x;
        spread[cal_idx].y = max_y - min_y;
        cross(cal_targets[cal_idx], COL_GREEN);
        set_state(ST_CAL_RELEASE, now);
      }
      return;

    case ST_CAL_RELEASE:
      if (touch_hw_read(&raw) != 0) {
        return;
      }
      if (++cal_idx < CAL_POINTS) {
        set_state(ST_CAL_DRAW, now);
        return;
      }
      cal_error = -1;
      if (touch_cal_fit(raw_pts, cal_targets, CAL_POINTS, &cal)) {
        cal_error = touch_cal_max_error(&cal, raw_pts, cal_targets, CAL_POINTS);
      }
      if (cal_error >= 0 && cal_error <= CAL_MAX_ERROR_PX) {
        set_state(ST_VERIFY_DRAW, now);
      } else { /* tacke se ne slazu (netacan dodir): pokazi razlog, pa ponovi cijelu kalibraciju */
        cal.valid = 0;
        show_fail();
        set_state(ST_CAL_FAIL, now);
      }
      return;

    case ST_CAL_FAIL:
      if (now - t_state > FAIL_SHOW_MS) {
        cal_idx = 0;
        set_state(ST_CAL_DRAW, now);
      }
      return;

    case ST_VERIFY_DRAW:
      tft_hw_fill(0, 0, 320, 240, COL_BLACK);
      ui_text(8, 6, "PROVJERA", 2, COL_WHITE, COL_BLACK);
      {
        char e[32];
        unsigned o = 0;
        for (const char *t = "CRTAJ PO EKRANU, GRESKA "; *t; t++) {
          e[o++] = *t;
        }
        e[o++] = (char)('0' + (cal_error / 10) % 10);
        e[o++] = (char)('0' + cal_error % 10);
        e[o++] = 0;
        ui_text(8, 28, e, 1, COL_GREY, COL_BLACK);
      }
      tft_hw_fill(OK_X, OK_Y, OK_W, OK_H, COL_GREEN);
      ui_text(OK_X + 26, OK_Y + 10, "OK", 3, COL_BLACK, COL_GREEN);
      set_state(ST_VERIFY, now);
      return;

    case ST_VERIFY:
      if (now - t_state > VERIFY_TIMEOUT_MS) {
        finish(now);
        return;
      }
      z = touch_hw_read(&raw);
      if (z != 0) {
        touch_pt_t p = touch_cal_apply(&cal, raw, 320, 240);
        if (p.x >= OK_X && p.x < OK_X + OK_W && p.y >= OK_Y && p.y < OK_Y + OK_H) {
          finish(now);
          return;
        }
        tft_hw_fill((uint16_t)(p.x < 2 ? 0 : (p.x > 317 ? 315 : p.x - 2)), (uint16_t)(p.y < 2 ? 0 : (p.y > 237 ? 235 : p.y - 2)), 5, 5, COL_WHITE);
        show_raw(raw, z, p);
        t_state = now; /* ocitavanje zadrzava provjeru otvorenom */
      }
      return;

    case ST_RUN:
      z = touch_hw_read(&raw);
      if (z != 0 && cal.valid) {
        touch_pt_t p = touch_cal_apply(&cal, raw, 320, 240);
        cur_x = (uint16_t)p.x;
        cur_y = (uint16_t)p.y;
        if (debounce < 2) {
          debounce++;
        }
        down = debounce >= 2;
      } else {
        debounce = 0;
        down = 0;
      }
      return;

    default:
      return;
  }
}

int touch_flow_busy(void) { return state != ST_RUN && state != ST_WAIT_TFT; }

int touch_flow_get(uint16_t *x, uint16_t *y) {
  if (state != ST_RUN || !down) {
    return 0;
  }
  *x = cur_x;
  *y = cur_y;
  return 1;
}


void touch_flow_init(void) {
  state = ST_WAIT_TFT;
  t_last = 0;
  t_state = 0;
  cal.valid = 0;
  cal_error = 0;
  cal_idx = 0;
  collect_reset();
  down = 0;
  debounce = 0;
}

int touch_flow_target(unsigned i, int32_t *x, int32_t *y) {
  if (i >= CAL_POINTS) {
    return 0;
  }
  *x = cal_targets[i].x;
  *y = cal_targets[i].y;
  return 1;
}

int touch_flow_calibrated(void) { return cal.valid; }

int touch_flow_verifying(void) { return state == ST_VERIFY; }
