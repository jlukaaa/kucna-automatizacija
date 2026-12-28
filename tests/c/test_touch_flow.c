#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "minitest.h"
#include "tft_ui.h"
#include "touch_cal.h"
#include "touch_flow.h"

/* Lazni displej: framebuffer + provjera da se nikad ne pise izvan ekrana ni izvan prozora. */
static uint16_t fb[UI_HEIGHT][UI_WIDTH];
static unsigned oob, win_errors;
static unsigned wx0, wy0, wx1, wy1, wcur, warea;

void tft_hw_fill(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c) {
  if (w == 0 || h == 0 || x + w > UI_WIDTH || y + h > UI_HEIGHT) {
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
  if (warea && wcur != warea) {
    win_errors++;
  }
  wx0 = x0;
  wy0 = y0;
  wx1 = x1;
  wy1 = y1;
  wcur = 0;
  warea = (unsigned)(x1 - x0 + 1u) * (y1 - y0 + 1u);
  if (x1 >= UI_WIDTH || y1 >= UI_HEIGHT || x1 < x0 || y1 < y0) {
    oob++;
    warea = 0;
  }
}

void tft_hw_pixel(uint16_t c) {
  if (wcur >= warea) {
    win_errors++;
    return;
  }
  unsigned w = wx1 - wx0 + 1u;
  fb[wy0 + wcur / w][wx0 + wcur % w] = c;
  wcur++;
}

/* Lazni panel: prst na (fx, fy) piksela daje sirove vrijednosti po zadanoj transformaciji plus sum. */
typedef struct {
  double ax, bx, cx, ay, by, cy;
  int noise;
} panel_t;

static panel_t panel;
static int finger_down, fx, fy;
static unsigned rng = 12345;

static int jitter(int amp) {
  rng = rng * 1103515245u + 12345u;
  return amp ? (int)((rng >> 16) % (2u * (unsigned)amp + 1u)) - amp : 0;
}

uint16_t touch_hw_read(touch_pt_t *raw) {
  if (!finger_down) {
    return 0;
  }
  raw->x = (int32_t)(panel.ax * fx + panel.bx * fy + panel.cx) + jitter(panel.noise);
  raw->y = (int32_t)(panel.ay * fx + panel.by * fy + panel.cy) + jitter(panel.noise);
  return 500;
}

static uint32_t now;

static void reset(const panel_t *p) {
  panel = *p;
  memset(fb, 0, sizeof(fb));
  oob = win_errors = 0;
  warea = wcur = 0;
  finger_down = 0;
  now = 1000;
  touch_flow_init();
  ui_invalidate();
}

static void run_ms(unsigned ms) {
  for (unsigned t = 0; t < ms; t += 10) {
    now += 10;
    touch_flow_process(now, 1);
  }
}

static void press(int x, int y, unsigned hold_ms) {
  finger_down = 1;
  fx = x;
  fy = y;
  run_ms(hold_ms);
}

static void release(unsigned ms) {
  finger_down = 0;
  run_ms(ms);
}

static void calibrate_all(void) {
  run_ms(50); /* displej spreman: prvi krst */
  for (unsigned i = 0; i < 5; i++) {
    int32_t tx, ty;
    CHECK_EQ(1, touch_flow_target(i, &tx, &ty));
    press((int)tx, (int)ty, 500);
    release(100);
  }
  run_ms(30); /* crtanje ekrana provjere */
}

static const panel_t panels[] = {
    {12.0, 0.0, 300.0, 0.0, 14.0, 200.0, 4},      /* obican panel */
    {0.0, 15.0, 250.0, 11.0, 0.0, 180.0, 4},      /* zamijenjene ose */
    {-12.0, 0.0, 3900.0, 0.0, -14.0, 3800.0, 4},  /* oba smjera okrenuta */
    {-12.0, 0.0, 3900.0, 0.0, 14.0, 200.0, 4},    /* X okrenut kao kod mikroE primjera */
};

static void test_full_flow(void) {
  for (unsigned pi = 0; pi < sizeof(panels) / sizeof(panels[0]); pi++) {
    reset(&panels[pi]);
    calibrate_all();
    CHECK_EQ(1, touch_flow_busy());
    CHECK_EQ(1, touch_flow_verifying());
    CHECK_EQ(1, touch_flow_calibrated());

    /* Provjera: crtanje po cijelom ekranu, ukljucujuci sva cetiri ugla; tacka mora biti na mjestu dodira. */
    const int pts[][2] = {{0, 0}, {319, 0}, {0, 239}, {319, 239}, {300, 10}, {20, 225}, {160, 100}};
    for (unsigned i = 0; i < sizeof(pts) / sizeof(pts[0]); i++) {
      press(pts[i][0], pts[i][1], 100);
      release(30);
      int dx = 3, dy = 3; /* tolerancija zbog suma i zaokruzivanja */
      int found = 0;
      for (int y = pts[i][1] - dy; y <= pts[i][1] + dy && !found; y++) {
        for (int x = pts[i][0] - dx; x <= pts[i][0] + dx; x++) {
          if (x >= 0 && y >= 0 && x < 320 && y < 240 && fb[y][x] == 0xFFFF) {
            found = 1;
            break;
          }
        }
      }
      CHECK_EQ(1, found);
      CHECK_EQ(0, oob);
      CHECK_EQ(0, win_errors);
    }

    /* OK dugme zavrsava provjeru. */
    press(160, 206, 100);
    release(30);
    CHECK_EQ(0, touch_flow_busy());

    /* Rad: koordinate odgovaraju dodiru svuda po ekranu. */
    const int run_pts[][2] = {{0, 0}, {319, 239}, {319, 0}, {0, 239}, {160, 120}, {50, 200}};
    for (unsigned i = 0; i < sizeof(run_pts) / sizeof(run_pts[0]); i++) {
      uint16_t gx = 0, gy = 0;
      CHECK_EQ(0, touch_flow_get(&gx, &gy));
      press(run_pts[i][0], run_pts[i][1], 80);
      CHECK_EQ(1, touch_flow_get(&gx, &gy));
      CHECK(abs((int)gx - run_pts[i][0]) <= 3);
      CHECK(abs((int)gy - run_pts[i][1]) <= 3);
      release(40);
      CHECK_EQ(0, touch_flow_get(&gx, &gy));
    }
    CHECK_EQ(0, oob);
    CHECK_EQ(0, win_errors);
  }
}

static void test_waits_for_display(void) {
  reset(&panels[0]);
  for (int i = 0; i < 100; i++) {
    now += 10;
    touch_flow_process(now, 0); /* displej jos nije spreman */
  }
  CHECK_EQ(0, touch_flow_busy());
  run_ms(50);
  CHECK_EQ(1, touch_flow_busy());
}

static void test_no_one_touches(void) {
  reset(&panels[0]);
  run_ms(61000); /* niko ne dodiruje: kalibracija se napusta, dashboard ide dalje */
  CHECK_EQ(0, touch_flow_busy());
  CHECK_EQ(0, touch_flow_calibrated());
  uint16_t x, y;
  press(100, 100, 100);
  CHECK_EQ(0, touch_flow_get(&x, &y)); /* bez kalibracije touch ne radi */
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
}

static void test_bad_calibration_repeats(void) {
  reset(&panels[0]);
  run_ms(50);
  for (unsigned i = 0; i < 5; i++) {
    press(100, 100, 500); /* sve tacke na istom mjestu */
    release(100);
  }
  run_ms(30);
  CHECK_EQ(1, touch_flow_busy());
  CHECK_EQ(0, touch_flow_verifying());
  CHECK_EQ(0, touch_flow_calibrated());
  CHECK_EQ(fb[6][8] != 0 || fb[10][10] != 0 || fb[12][9] != 0, 1); /* ekran sa razlogom je nacrtan (crveni naslov) */
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
  press(24, 24, 300); /* dok traje prikaz greske dodiri se ignorisu */
  release(100);
  CHECK_EQ(0, touch_flow_verifying());
  run_ms(8100); /* nakon prikaza ponovo pocinje prvi krst */
  run_ms(30);

  /* Sad ispravno. */
  for (unsigned i = 0; i < 5; i++) {
    int32_t tx, ty;
    touch_flow_target(i, &tx, &ty);
    press((int)tx, (int)ty, 500);
    release(100);
  }
  run_ms(30);
  CHECK_EQ(1, touch_flow_verifying());
  CHECK_EQ(1, touch_flow_calibrated());
  CHECK_EQ(0, oob);
  CHECK_EQ(0, win_errors);
}

static void test_short_touch_is_not_a_point(void) {
  reset(&panels[0]);
  run_ms(50);
  int32_t tx, ty;
  touch_flow_target(0, &tx, &ty);
  press((int)tx, (int)ty, 60); /* prekratko: ne smije se uzeti kao tacka */
  release(100);
  CHECK_EQ(1, touch_flow_busy());
  press((int)tx, (int)ty, 500);
  release(100);
  touch_flow_target(1, &tx, &ty);
  press((int)tx, (int)ty, 500);
  release(100);
  CHECK_EQ(0, touch_flow_calibrated()); /* tek dvije od pet tacaka */
}

static void test_verify_timeout(void) {
  reset(&panels[0]);
  calibrate_all();
  CHECK_EQ(1, touch_flow_verifying());
  run_ms(31000);
  CHECK_EQ(0, touch_flow_busy());
  CHECK_EQ(1, touch_flow_calibrated());
}

int main(void) {
  test_full_flow();
  test_waits_for_display();
  test_no_one_touches();
  test_bad_calibration_repeats();
  test_short_touch_is_not_a_point();
  test_verify_timeout();
  return MT_RESULT();
}
