#include "tft_ui.h"

#include <string.h>

#include "scene.h"

/* Font 5x7, ASCII 0x20..0x5A (razmak do Z). Svaki bajt je jedna kolona, najnizi bit je gornji red. */
static const uint8_t font5x7[59][5] = {
  {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x07, 0x00, 0x07, 0x00}, {0x14, 0x7F, 0x14, 0x7F, 0x14},
  {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62}, {0x36, 0x49, 0x56, 0x20, 0x50}, {0x00, 0x08, 0x07, 0x03, 0x00},
  {0x00, 0x1C, 0x22, 0x41, 0x00}, {0x00, 0x41, 0x22, 0x1C, 0x00}, {0x2A, 0x1C, 0x7F, 0x1C, 0x2A}, {0x08, 0x08, 0x3E, 0x08, 0x08},
  {0x00, 0x80, 0x70, 0x30, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x00, 0x60, 0x60, 0x00}, {0x20, 0x10, 0x08, 0x04, 0x02},
  {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x72, 0x49, 0x49, 0x49, 0x46}, {0x21, 0x41, 0x49, 0x4D, 0x33},
  {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x31}, {0x41, 0x21, 0x11, 0x09, 0x07},
  {0x36, 0x49, 0x49, 0x49, 0x36}, {0x46, 0x49, 0x49, 0x29, 0x1E}, {0x00, 0x00, 0x14, 0x00, 0x00}, {0x00, 0x40, 0x34, 0x00, 0x00},
  {0x00, 0x08, 0x14, 0x22, 0x41}, {0x14, 0x14, 0x14, 0x14, 0x14}, {0x00, 0x41, 0x22, 0x14, 0x08}, {0x02, 0x01, 0x59, 0x09, 0x06},
  {0x3E, 0x41, 0x5D, 0x59, 0x4E}, {0x7C, 0x12, 0x11, 0x12, 0x7C}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
  {0x7F, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x41, 0x51, 0x73},
  {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41},
  {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x1C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
  {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x26, 0x49, 0x49, 0x49, 0x32},
  {0x03, 0x01, 0x7F, 0x01, 0x03}, {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F},
  {0x63, 0x14, 0x08, 0x14, 0x63}, {0x03, 0x04, 0x78, 0x04, 0x03}, {0x61, 0x59, 0x49, 0x4D, 0x43}
};

#define CELL_W 6u /* 5 kolona glifa + 1 prazna */
#define CELL_H 7u

#define COL_SCREEN 0x0000u
#define COL_HEADER 0x0210u
#define COL_TILE 0x10A2u
#define COL_LABEL 0xAD55u
#define COL_WHITE 0xFFFFu
#define COL_DIM 0x6B4Du

#define HEADER_H 28u
#define TILE_W 151u
#define TILE_H 52u
#define TILE_X0 6u
#define TILE_Y0 34u
#define TILE_GAP 4u
#define TILE_COL_GAP 6u

/* Traka sa tabovima ispod sadrzaja. */
#define TAB_Y 204u
#define TAB_H 36u

#define COL_BTN 0x39E7u
#define COL_SEL 0xFC60u
#define COL_ON 0x07E0u
#define COL_HOT 0xF800u
#define COL_BLACK 0x0000u

/* Dugmad na stranici KONTROLE: tri kolone po 100 px. */
#define CTL_W 100u
#define CTL_COL0 6u
#define CTL_COL1 110u
#define CTL_COL2 214u
#define CTL_ROW0 34u
#define CTL_ROW1 76u
#define CTL_ROW2 118u
#define CTL_ROW3 160u
#define CTL_H 38u
#define CTL_H_LAST 40u

/* Zadnji prsta vrijeme: dodir kraci od PRESS_MIN_MS je sum, duzi od PRESS_MAX_MS se ne racuna. */
#define PRESS_MIN_MS 30u
#define PRESS_MAX_MS 2000u
#define RELEASE_MS 40u /* toliko mora biti "nema dodira" da se prst smatra podignutim */

enum { T_TEMP, T_HUM, T_LUX, T_FAN, T_DALI, T_MQTT, T_COUNT };

typedef struct {
  const char *label;
  const char *unit;
  uint16_t accent;
} tile_def_t;

static const tile_def_t tiles[T_COUNT] = {
    {"TEMP", "C", 0xFC60u},       {"VLAZNOST", "%", 0x5D9Fu}, {"SVJETLO", "LX", 0xFFE0u},
    {"VENTIL", "%", 0x07E0u}, {"DALI", "%", 0xFDA0u},     {"MQTT", "", 0x07E0u},
};

#define VAL_CHARS 5u /* najvise 5 znakova u vrijednosti (npr. "65535") */
#define VAL_SCALE 4u
#define LABEL_SCALE 2u

enum { B_SCENE0 = 0, B_STRIP = UI_SCENE_COUNT, B_DEC, B_INC, B_HEATER, B_COOLING, B_FAN, B_COUNT };

typedef struct {
  uint16_t x, y, w, h;
  uint8_t ev;
} btn_def_t;

static const btn_def_t btns[B_COUNT] = {
    {CTL_COL0, CTL_ROW0, CTL_W, CTL_H, UI_EV_SCENE0 + 0},
    {CTL_COL1, CTL_ROW0, CTL_W, CTL_H, UI_EV_SCENE0 + 1},
    {CTL_COL2, CTL_ROW0, CTL_W, CTL_H, UI_EV_SCENE0 + 2},
    {CTL_COL0, CTL_ROW1, CTL_W, CTL_H, UI_EV_SCENE0 + 3},
    {CTL_COL1, CTL_ROW1, CTL_W, CTL_H, UI_EV_SCENE0 + 4},
    {CTL_COL2, CTL_ROW1, CTL_W, CTL_H, UI_EV_STRIP},
    {CTL_COL0, CTL_ROW2, CTL_W, CTL_H, UI_EV_TARGET_DEC},
    {CTL_COL2, CTL_ROW2, CTL_W, CTL_H, UI_EV_TARGET_INC},
    {CTL_COL0, CTL_ROW3, CTL_W, CTL_H_LAST, UI_EV_HEATER},
    {CTL_COL1, CTL_ROW3, CTL_W, CTL_H_LAST, UI_EV_COOLING},
    {CTL_COL2, CTL_ROW3, CTL_W, CTL_H_LAST, UI_EV_FAN},
};

static const char *const btn_labels[B_COUNT - UI_SCENE_COUNT] = {"TRAKA", "-", "+", "GRIJ", "HLAD", "VENT"};

static uint8_t page;
static uint8_t btn_cache[B_COUNT];
static char tgt_cache[8];
static char cache_val[T_COUNT][VAL_CHARS + 1];
static uint16_t cache_col[T_COUNT];
static char cache_clock[9];
static uint8_t drawn;
static char touch_shown[8];

static uint16_t tile_x(unsigned i) { return (uint16_t)(TILE_X0 + (i % 2u) * (TILE_W + TILE_COL_GAP)); }
static uint16_t tile_y(unsigned i) { return (uint16_t)(TILE_Y0 + (i / 2u) * (TILE_H + TILE_GAP)); }

static void draw_char(uint16_t x, uint16_t y, char ch, uint8_t s, uint16_t fg, uint16_t bg) {
  if (ch >= 'a' && ch <= 'z') {
    ch = (char)(ch - 32);
  }
  if (ch < 0x20 || ch > 0x5A) {
    ch = '?';
  }
  const uint8_t *g = font5x7[ch - 0x20];
  tft_hw_window(x, y, (uint16_t)(x + CELL_W * s - 1u), (uint16_t)(y + CELL_H * s - 1u));
  for (unsigned r = 0; r < CELL_H; r++) {
    for (unsigned sy = 0; sy < s; sy++) {
      for (unsigned c = 0; c < CELL_W; c++) {
        uint16_t col = (c < 5u && ((g[c] >> r) & 1u)) ? fg : bg;
        for (unsigned sx = 0; sx < s; sx++) {
          tft_hw_pixel(col);
        }
      }
    }
  }
}

/* Crta tekst, pa ga dopuni razmacima do `width` znakova (da prebrise staru vrijednost). */
static void draw_text(uint16_t x, uint16_t y, const char *t, uint8_t s, uint16_t fg, uint16_t bg, unsigned width) {
  unsigned n = 0;
  for (; t[n] && n < width; n++) {
    draw_char((uint16_t)(x + n * CELL_W * s), y, t[n], s, fg, bg);
  }
  for (; n < width; n++) {
    draw_char((uint16_t)(x + n * CELL_W * s), y, ' ', s, fg, bg);
  }
}

static unsigned text_len(const char *t) { return (unsigned)strlen(t); }

int ui_fmt_int(char *buf, int32_t v) {
  char tmp[12];
  unsigned n = 0, o = 0;
  uint32_t a = (v < 0) ? (uint32_t)0 - (uint32_t)v : (uint32_t)v;
  do {
    tmp[n++] = (char)('0' + a % 10u);
    a /= 10u;
  } while (a);
  if (v < 0) {
    buf[o++] = '-';
  }
  while (n) {
    buf[o++] = tmp[--n];
  }
  buf[o] = 0;
  return (int)o;
}

int ui_fmt_tenths(char *buf, int32_t milli) {
  int32_t t = (milli >= 0) ? (milli + 50) / 100 : -((-milli + 50) / 100);
  unsigned o = 0;
  uint32_t a = (uint32_t)(t < 0 ? -t : t);
  if (t < 0) {
    buf[o++] = '-';
  }
  o += (unsigned)ui_fmt_int(buf + o, (int32_t)(a / 10u));
  buf[o++] = '.';
  buf[o++] = (char)('0' + a % 10u);
  buf[o] = 0;
  return (int)o;
}

int ui_fmt_clock(char *buf, uint32_t secs) {
  uint32_t h = secs / 3600u, m = (secs / 60u) % 60u, s = secs % 60u;
  if (h > 99u) {
    h = 99u;
    m = 59u;
    s = 59u;
  }
  buf[0] = (char)('0' + h / 10u);
  buf[1] = (char)('0' + h % 10u);
  buf[2] = ':';
  buf[3] = (char)('0' + m / 10u);
  buf[4] = (char)('0' + m % 10u);
  buf[5] = ':';
  buf[6] = (char)('0' + s / 10u);
  buf[7] = (char)('0' + s % 10u);
  buf[8] = 0;
  return 8;
}

void ui_invalidate(void) { drawn = 0; }

void ui_text(uint16_t x, uint16_t y, const char *text, uint8_t scale, uint16_t fg, uint16_t bg) {
  draw_text(x, y, text, scale, fg, bg, text_len(text));
}

void ui_touch_info(uint8_t down, uint16_t x, uint16_t y) {
  char b[8];
  if (!drawn) {
    return;
  }
  if (down) {
    char t[12];
    ui_fmt_int(t, x > 999 ? 999 : x);
    unsigned n = text_len(t);
    for (unsigned i = 0; i < 3; i++) {
      b[i] = (i + n >= 3) ? t[i + n - 3] : '0';
    }
    b[3] = ',';
    ui_fmt_int(t, y > 999 ? 999 : y);
    n = text_len(t);
    for (unsigned i = 0; i < 3; i++) {
      b[4 + i] = (i + n >= 3) ? t[i + n - 3] : '0';
    }
    b[7] = 0;
  } else {
    strcpy(b, "       ");
  }
  if (strcmp(touch_shown, b) != 0) {
    strcpy(touch_shown, b);
    draw_text(120, 7, b, 2, COL_WHITE, COL_HEADER, 7);
  }
}

static void draw_tab(unsigned i) {
  uint16_t x = (uint16_t)(TILE_X0 + i * (TILE_W + TILE_COL_GAP));
  int active = (page == i);
  uint16_t bg = active ? COL_SEL : COL_BTN;
  uint16_t fg = active ? COL_BLACK : COL_WHITE;
  const char *t = (i == 0) ? "STANJE" : "KONTROLE";
  unsigned n = text_len(t);
  tft_hw_fill(x, TAB_Y, TILE_W, TAB_H, bg);
  draw_text((uint16_t)(x + (TILE_W - (n * CELL_W * 2u - 2u)) / 2u), (uint16_t)(TAB_Y + (TAB_H - CELL_H * 2u) / 2u), t, 2, fg, bg, n);
}

static void draw_static(void) {
  tft_hw_fill(0, 0, UI_WIDTH, UI_HEIGHT, COL_SCREEN);
  tft_hw_fill(0, 0, UI_WIDTH, HEADER_H, COL_HEADER);
  draw_text(8, 3, "KOMFOR", 3, COL_WHITE, COL_HEADER, 6);
  draw_tab(0);
  draw_tab(1);
  if (page == 0) {
    for (unsigned i = 0; i < T_COUNT; i++) {
      uint16_t x = tile_x(i), y = tile_y(i);
      tft_hw_fill(x, y, TILE_W, TILE_H, COL_TILE);
      draw_text((uint16_t)(x + 8u), (uint16_t)(y + 4u), tiles[i].label, LABEL_SCALE, COL_LABEL, COL_TILE, text_len(tiles[i].label));
      unsigned ul = text_len(tiles[i].unit);
      if (ul) {
        draw_text((uint16_t)(x + TILE_W - 8u - ul * CELL_W * LABEL_SCALE), (uint16_t)(y + 4u), tiles[i].unit, LABEL_SCALE, COL_LABEL, COL_TILE, ul);
      }
      cache_val[i][0] = '\1'; /* nijedna vrijednost se ne poklapa, pa ce se iscrtati */
    }
  } else {
    tft_hw_fill(CTL_COL1, CTL_ROW2, CTL_W, CTL_H, COL_TILE);
    draw_text((uint16_t)(CTL_COL1 + 6u), (uint16_t)(CTL_ROW2 + 4u), "CILJ", 1, COL_LABEL, COL_TILE, 4);
    tgt_cache[0] = '\1';
    for (unsigned i = 0; i < B_COUNT; i++) {
      btn_cache[i] = 0xFFu; /* iscrtace se u ui_update */
    }
  }
  cache_clock[0] = '\1';
  touch_shown[0] = '\1'; /* zaglavlje je prebrisano, dodir se iscrtava ponovo */
}

static void show_value(unsigned i, const char *val, uint16_t col) {
  if (cache_col[i] == col && strcmp(cache_val[i], val) == 0 && cache_val[i][0] != '\1') {
    return;
  }
  strncpy(cache_val[i], val, VAL_CHARS);
  cache_val[i][VAL_CHARS] = 0;
  cache_col[i] = col;
  draw_text((uint16_t)(tile_x(i) + 8u), (uint16_t)(tile_y(i) + 20u), cache_val[i], VAL_SCALE, col, COL_TILE, VAL_CHARS);
}

static void value_pct(unsigned i, uint8_t pct) {
  char b[VAL_CHARS + 1];
  if (pct == 0) {
    show_value(i, "OFF", COL_DIM);
  } else {
    ui_fmt_int(b, pct > 100 ? 100 : pct);
    show_value(i, b, tiles[i].accent);
  }
}

static const char *btn_label(unsigned i) {
  if (i < UI_SCENE_COUNT) {
    const scene_t *sc = scene_get((int)i);
    return sc ? sc->name : "?";
  }
  return btn_labels[i - UI_SCENE_COUNT];
}

/* 0 = obicno, 1 = izabrano ili ukljuceno, 2 = grijac ukljucen i relej stvarno grije. */
static uint8_t btn_state(unsigned i, const ui_view_t *v) {
  switch (i) {
    case B_STRIP: return v->strip_pct > 0;
    case B_HEATER: return v->heater_on ? (v->relay_on ? 2u : 1u) : 0u;
    case B_COOLING: return v->cooling_on != 0;
    case B_FAN: return v->fan_pct > 0;
    case B_DEC:
    case B_INC: return 0;
    default: return (v->scene == (int8_t)i) ? 1u : 0u;
  }
}

static void draw_btn(unsigned i, uint8_t st) {
  const btn_def_t *b = &btns[i];
  uint16_t bg = COL_BTN, fg = COL_WHITE;
  if (i < UI_SCENE_COUNT && st == 1) {
    bg = COL_SEL;
    fg = COL_BLACK;
  } else if (st == 1) {
    bg = COL_ON;
    fg = COL_BLACK;
  } else if (st == 2) {
    bg = COL_HOT;
    fg = COL_WHITE;
  }
  const char *t = btn_label(i);
  uint8_t sc = (i == B_DEC || i == B_INC) ? 4u : 2u;
  unsigned n = text_len(t);
  unsigned tw = n * CELL_W * sc - sc;
  tft_hw_fill(b->x, b->y, b->w, b->h, bg);
  draw_text((uint16_t)(b->x + (b->w - tw) / 2u), (uint16_t)(b->y + (b->h - CELL_H * sc) / 2u), t, sc, fg, bg, n);
}

static void update_controls(const ui_view_t *v) {
  for (unsigned i = 0; i < B_COUNT; i++) {
    uint8_t st = btn_state(i, v);
    if (btn_cache[i] != st) {
      btn_cache[i] = st;
      draw_btn(i, st);
    }
  }
  char b[12];
  ui_fmt_tenths(b, v->target_mC);
  if (strcmp(tgt_cache, b) != 0) {
    strncpy(tgt_cache, b, sizeof(tgt_cache) - 1u);
    tgt_cache[sizeof(tgt_cache) - 1u] = 0;
    draw_text((uint16_t)(CTL_COL1 + 5u), (uint16_t)(CTL_ROW2 + 14u), b, 3, COL_WHITE, COL_TILE, 5);
  }
}

static void update_tiles(const ui_view_t *v) {
  char b[12];
  if (v->temp_ok) {
    ui_fmt_tenths(b, v->temp_mC);
    show_value(T_TEMP, b, tiles[T_TEMP].accent);
  } else {
    show_value(T_TEMP, "--", COL_DIM);
  }

  if (v->hum_ok) {
    uint32_t rh = (v->rh_milli + 500u) / 1000u;
    ui_fmt_int(b, (int32_t)(rh > 100u ? 100u : rh));
    show_value(T_HUM, b, tiles[T_HUM].accent);
  } else {
    show_value(T_HUM, "--", COL_DIM);
  }

  if (v->lux_ok) {
    int32_t lx = (v->lux_milli < 0) ? 0 : (v->lux_milli + 500) / 1000;
    ui_fmt_int(b, lx > 99999 ? 99999 : lx);
    show_value(T_LUX, b, tiles[T_LUX].accent);
  } else {
    show_value(T_LUX, "--", COL_DIM);
  }

  value_pct(T_FAN, v->fan_pct);
  value_pct(T_DALI, v->dali_pct);
  show_value(T_MQTT, v->mqtt_ok ? "OK" : "--", v->mqtt_ok ? 0x07E0u : 0xF800u);
}

void ui_update(const ui_view_t *v) {
  char b[12];
  if (!drawn) {
    draw_static();
    drawn = 1;
  }

  ui_fmt_clock(b, v->uptime_s);
  if (strcmp(cache_clock, b) != 0) {
    strcpy(cache_clock, b);
    draw_text((uint16_t)(UI_WIDTH - 8u - 8u * CELL_W * 2u), 7, b, 2, COL_WHITE, COL_HEADER, 8);
  }

  if (page == 0) {
    update_tiles(v);
  } else {
    update_controls(v);
  }
}

uint8_t ui_page(void) { return page; }

void ui_set_page(uint8_t p) {
  page = (p != 0) ? 1u : 0u;
  drawn = 0;
}

ui_event_t ui_hit_test(uint8_t pg, uint16_t x, uint16_t y) {
  if (y >= TAB_Y && y < TAB_Y + TAB_H) {
    if (x >= TILE_X0 && x < TILE_X0 + TILE_W) {
      return UI_EV_TAB_STATE;
    }
    if (x >= TILE_X0 + TILE_W + TILE_COL_GAP && x < TILE_X0 + 2u * TILE_W + TILE_COL_GAP) {
      return UI_EV_TAB_CONTROLS;
    }
    return UI_EV_NONE;
  }
  if (pg == 1) {
    for (unsigned i = 0; i < B_COUNT; i++) {
      const btn_def_t *b = &btns[i];
      if (x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h) {
        return (ui_event_t)b->ev;
      }
    }
  }
  return UI_EV_NONE;
}

ui_event_t ui_touch(uint32_t now_ms, uint8_t down, uint16_t x, uint16_t y) {
  static uint8_t pressed, latched;
  static uint32_t t_press, t_last_down;
  static uint16_t lx, ly;

  if (!drawn) {
    pressed = 0;
    return UI_EV_NONE;
  }
  if (down) {
    if (!pressed) {
      pressed = 1;
      latched = 0;
      t_press = now_ms;
    }
    t_last_down = now_ms;
    if (!latched && now_ms - t_press >= PRESS_MIN_MS) {
      latched = 1; /* tacka se uzima kad je dodir ustaljen, ne sa prvog (nemirnog) uzorka */
      lx = x;
      ly = y;
    }
    return UI_EV_NONE;
  }
  if (!pressed || now_ms - t_last_down < RELEASE_MS) {
    return UI_EV_NONE;
  }
  pressed = 0;
  if (!latched || t_last_down - t_press > PRESS_MAX_MS) {
    return UI_EV_NONE;
  }
  ui_event_t ev = ui_hit_test(page, lx, ly);
  if (ev == UI_EV_TAB_STATE || ev == UI_EV_TAB_CONTROLS) {
    uint8_t np = (ev == UI_EV_TAB_CONTROLS) ? 1u : 0u;
    if (np != page) {
      page = np;
      drawn = 0; /* sljedeci ui_update() iscrta novu stranicu */
    }
    return UI_EV_NONE;
  }
  return ev;
}
