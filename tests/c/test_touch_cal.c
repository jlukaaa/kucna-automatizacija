#include <stdint.h>
#include <stdlib.h>

#include "minitest.h"
#include "touch_cal.h"

#define W 320
#define H 240

static const touch_pt_t targets[3] = {{64, 48}, {160, 192}, {256, 120}};

/* Pravi "panel": sirove vrijednosti iz piksela po zadanoj (nepoznatoj korisniku) transformaciji. */
typedef struct {
  double ax, bx, cx, ay, by, cy;
} panel_t;

static touch_pt_t to_raw(const panel_t *p, int32_t x, int32_t y) {
  touch_pt_t r;
  r.x = (int32_t)(p->ax * x + p->bx * y + p->cx);
  r.y = (int32_t)(p->ay * x + p->by * y + p->cy);
  return r;
}

static void check_panel(const panel_t *p, int32_t tol) {
  touch_pt_t raw[3];
  for (int i = 0; i < 3; i++) {
    raw[i] = to_raw(p, targets[i].x, targets[i].y);
  }
  touch_cal_t cal;
  CHECK_EQ(1, touch_cal_compute(raw, targets, &cal));
  CHECK_EQ(1, cal.valid);
  srand(7);
  for (int i = 0; i < 200; i++) {
    int32_t x = rand() % W, y = rand() % H;
    touch_pt_t got = touch_cal_apply(&cal, to_raw(p, x, y), W, H);
    CHECK(abs(got.x - x) <= tol);
    CHECK(abs(got.y - y) <= tol);
  }
}

static void test_orientations(void) {
  /* uobicajen panel: X raste udesno, Y raste nadolje */
  check_panel(&(panel_t){12.0, 0.0, 300.0, 0.0, 14.0, 200.0}, 1);
  /* zamijenjene ose */
  check_panel(&(panel_t){0.0, 15.0, 250.0, 11.0, 0.0, 180.0}, 1);
  /* okrenut smjer */
  check_panel(&(panel_t){-12.0, 0.0, 3900.0, 0.0, -14.0, 3800.0}, 1);
  /* blago zakrivljen panel (prekretanje ose uz malo miješanja) */
  check_panel(&(panel_t){12.0, 0.4, 300.0, -0.3, 14.0, 200.0}, 1);
}

static void test_degenerate(void) {
  touch_pt_t line[3] = {{100, 100}, {200, 200}, {300, 300}};
  touch_cal_t cal;
  CHECK_EQ(0, touch_cal_compute(line, targets, &cal));
  CHECK_EQ(0, cal.valid);
}

static void test_clamp(void) {
  panel_t p = {12.0, 0.0, 300.0, 0.0, 14.0, 200.0};
  touch_pt_t raw[3];
  for (int i = 0; i < 3; i++) {
    raw[i] = to_raw(&p, targets[i].x, targets[i].y);
  }
  touch_cal_t cal;
  touch_cal_compute(raw, targets, &cal);
  touch_pt_t out = touch_cal_apply(&cal, (touch_pt_t){-5000, -5000}, W, H);
  CHECK_EQ(0, out.x);
  CHECK_EQ(0, out.y);
  out = touch_cal_apply(&cal, (touch_pt_t){100000, 100000}, W, H);
  CHECK_EQ(W - 1, out.x);
  CHECK_EQ(H - 1, out.y);
}

static void test_median(void) {
  uint16_t a[5] = {900, 10, 500, 505, 7};
  CHECK_EQ(500, touch_median(a, 5));
  uint16_t b[1] = {42};
  CHECK_EQ(42, touch_median(b, 1));
  CHECK_EQ(0, touch_median(b, 0));
  uint16_t c[3] = {3, 3, 3};
  CHECK_EQ(3, touch_median(c, 3));
  uint16_t d[4] = {4, 1, 3, 2};
  CHECK_EQ(3, touch_median(d, 4)); /* parni n: gornja srednja */
}

static void test_pressure(void) {
  CHECK_EQ(0, touch_pressure(0, 4095));      /* bez dodira: z2 daleko iznad z1 */
  CHECK_EQ(4095, touch_pressure(4000, 100)); /* z2 <= z1: najjaci pritisak */
  CHECK_EQ(3095, touch_pressure(1000, 2000));
  CHECK_EQ(0, touch_pressure(0, 4096));      /* ne smije preci preko 0 */
}

static const touch_pt_t five[5] = {{24, 24}, {296, 24}, {296, 216}, {24, 216}, {160, 120}};

static void test_fit_five_points(void) {
  panel_t p = {12.0, 0.0, 300.0, 0.0, 14.0, 200.0};
  touch_pt_t raw[5];
  for (int i = 0; i < 5; i++) {
    raw[i] = to_raw(&p, five[i].x, five[i].y);
  }
  touch_cal_t cal;
  CHECK_EQ(1, touch_cal_fit(raw, five, 5, &cal));
  CHECK(touch_cal_max_error(&cal, raw, five, 5) <= 1);
  touch_pt_t got = touch_cal_apply(&cal, to_raw(&p, 300, 10), W, H); /* ugao izvan tacaka */
  CHECK(abs(got.x - 300) <= 1);
  CHECK(abs(got.y - 10) <= 1);
}

/* Sum u dodiru (oko +-6 sirovih jedinica) se usrednjava, pa greska ostaje mala, a max_error ga prijavljuje. */
static void test_fit_noise(void) {
  panel_t p = {12.0, 0.0, 300.0, 0.0, 14.0, 200.0};
  const int noise[5][2] = {{5, -4}, {-6, 3}, {4, 6}, {-3, -5}, {2, 1}};
  touch_pt_t raw[5];
  for (int i = 0; i < 5; i++) {
    raw[i] = to_raw(&p, five[i].x, five[i].y);
    raw[i].x += noise[i][0];
    raw[i].y += noise[i][1];
  }
  touch_cal_t cal;
  CHECK_EQ(1, touch_cal_fit(raw, five, 5, &cal));
  int32_t err = touch_cal_max_error(&cal, raw, five, 5);
  CHECK(err >= 0 && err <= 3);
  for (int x = 0; x < W; x += 40) {
    for (int y = 0; y < H; y += 40) {
      touch_pt_t g = touch_cal_apply(&cal, to_raw(&p, x, y), W, H);
      CHECK(abs(g.x - x) <= 4);
      CHECK(abs(g.y - y) <= 4);
    }
  }
}

/* Panel koji nije ravan (jak izobliceni rub): greska se vidi kao veliki max_error. */
static void test_fit_reports_bad_panel(void) {
  panel_t p = {12.0, 0.0, 300.0, 0.0, 14.0, 200.0};
  touch_pt_t raw[5];
  for (int i = 0; i < 5; i++) {
    raw[i] = to_raw(&p, five[i].x, five[i].y);
  }
  raw[0].x += 600; /* jedna tacka pogresno uhvacena (oko 50 px) */
  touch_cal_t cal;
  CHECK_EQ(1, touch_cal_fit(raw, five, 5, &cal));
  CHECK(touch_cal_max_error(&cal, raw, five, 5) > 15);
}

static void test_fit_limits(void) {
  touch_pt_t raw[3] = {{0, 0}, {100, 0}, {0, 100}};
  touch_pt_t scr[3] = {{0, 0}, {100, 0}, {0, 100}};
  touch_cal_t cal;
  CHECK_EQ(0, touch_cal_fit(raw, scr, 2, &cal));
  CHECK_EQ(0, touch_cal_fit(raw, scr, 10, &cal));
  CHECK_EQ(1, touch_cal_fit(raw, scr, 3, &cal));
  touch_pt_t same[3] = {{50, 50}, {50, 50}, {50, 50}};
  CHECK_EQ(0, touch_cal_fit(same, scr, 3, &cal));
}


/* ADC sa manjom referencom od napona ploce: ocitanje se zasiti na 4095 (kao na kartici: VREF+ ~2,05 V, ploca 3,3 V). */
static uint16_t clip_adc(double counts) {
  if (counts < 0) {
    counts = 0;
  }
  return counts > 4095 ? 4095 : (uint16_t)(counts + 0.5);
}

static void test_axis_merge(void) {
  const double spans[] = {5300.0, 5900.0, 6592.0};
  for (unsigned si = 0; si < sizeof(spans) / sizeof(spans[0]); si++) {
    double span = spans[si];
    touch_axis_t a;
    touch_axis_init(&a, 6000); /* losa pocetna procjena */
    /* prvo ocitanje u sredini (kao pri kalibraciji): oba polariteta ispravna, raspon se nauci */
    int32_t v = touch_axis_merge(&a, clip_adc(0.5 * span), clip_adc(0.5 * span));
    CHECK(a.learned);
    CHECK(abs((int)a.span - (int)span) <= 2);
    CHECK(abs((int)v - (int)(0.5 * span)) <= 2);
    /* cijeli opseg, ukljucujuci krajeve gdje je jedan polaritet zasicen */
    int clipped = 0;
    for (int i = 0; i <= 100; i++) {
      double f = i / 100.0;
      uint16_t rn = clip_adc(f * span), rr = clip_adc((1.0 - f) * span);
      clipped += (rn == 4095) + (rr == 4095);
      int32_t m = touch_axis_merge(&a, rn, rr);
      CHECK(abs((int)m - (int)(f * span)) <= 3);
    }
    CHECK(clipped > 0); /* test stvarno pokriva zasicenje */
  }
  /* i dalje ravnomjerno i sa sumom dodira */
  touch_axis_t a;
  touch_axis_init(&a, 6000);
  (void)touch_axis_merge(&a, 2950, 2950);
  unsigned seed = 7;
  for (int i = 0; i <= 200; i++) {
    seed = seed * 1103515245u + 12345u;
    double f = i / 200.0;
    double nz = (int)((seed >> 16) % 9u) - 4.0;
    int32_t m = touch_axis_merge(&a, clip_adc(f * 5900 + nz), clip_adc((1.0 - f) * 5900 - nz));
    CHECK(abs((int)m - (int)(f * 5900)) <= 8);
  }
  /* oba zasicena (ne bi se smjelo desiti): sredina, bez pada */
  touch_axis_init(&a, 6000);
  CHECK_EQ(3000, touch_axis_merge(&a, 4095, 4095));
}

int main(void) {
  test_orientations();
  test_degenerate();
  test_clamp();
  test_median();
  test_pressure();
  test_fit_five_points();
  test_fit_noise();
  test_fit_reports_bad_panel();
  test_fit_limits();
  test_axis_merge();
  return MT_RESULT();
}
