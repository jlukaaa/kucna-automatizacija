#include "touch_cal.h"

int touch_cal_fit(const touch_pt_t *raw, const touch_pt_t *scr, unsigned n, touch_cal_t *cal) {
  cal->valid = 0;
  if (n < 3 || n > TOUCH_CAL_MAX_POINTS) {
    return 0;
  }
  /* Racuna se oko srednjih vrijednosti (bolja numerika), pa se konstanta vraca na kraju. */
  double mrx = 0, mry = 0, msx = 0, msy = 0;
  for (unsigned i = 0; i < n; i++) {
    mrx += raw[i].x;
    mry += raw[i].y;
    msx += scr[i].x;
    msy += scr[i].y;
  }
  mrx /= n;
  mry /= n;
  msx /= n;
  msy /= n;

  double sxx = 0, sxy = 0, syy = 0, sxu = 0, syu = 0, sxv = 0, syv = 0;
  for (unsigned i = 0; i < n; i++) {
    double dx = raw[i].x - mrx, dy = raw[i].y - mry;
    double du = scr[i].x - msx, dv = scr[i].y - msy;
    sxx += dx * dx;
    sxy += dx * dy;
    syy += dy * dy;
    sxu += dx * du;
    syu += dy * du;
    sxv += dx * dv;
    syv += dy * dv;
  }
  double det = sxx * syy - sxy * sxy;
  if (sxx <= 0 || syy <= 0 || det <= 1e-6 * sxx * syy) {
    return 0; /* tacke na istoj liniji (ili sve na istom mjestu) */
  }
  double a = (sxu * syy - syu * sxy) / det;
  double b = (syu * sxx - sxu * sxy) / det;
  double d = (sxv * syy - syv * sxy) / det;
  double e = (syv * sxx - sxv * sxy) / det;
  cal->a = (float)a;
  cal->b = (float)b;
  cal->c = (float)(msx - a * mrx - b * mry);
  cal->d = (float)d;
  cal->e = (float)e;
  cal->f = (float)(msy - d * mrx - e * mry);
  cal->valid = 1;
  return 1;
}

int touch_cal_compute(const touch_pt_t raw[3], const touch_pt_t scr[3], touch_cal_t *cal) {
  return touch_cal_fit(raw, scr, 3, cal);
}

static int32_t clamp(int32_t v, int32_t hi) {
  return v < 0 ? 0 : (v > hi ? hi : v);
}

static int32_t round_f(float v) {
  return (int32_t)(v >= 0.0f ? v + 0.5f : v - 0.5f);
}

touch_pt_t touch_cal_apply(const touch_cal_t *cal, touch_pt_t raw, int32_t w, int32_t h) {
  float rx = (float)raw.x, ry = (float)raw.y;
  touch_pt_t p;
  p.x = clamp(round_f(cal->a * rx + cal->b * ry + cal->c), w - 1);
  p.y = clamp(round_f(cal->d * rx + cal->e * ry + cal->f), h - 1);
  return p;
}

int32_t touch_cal_max_error(const touch_cal_t *cal, const touch_pt_t *raw, const touch_pt_t *scr, unsigned n) {
  int32_t worst = 0;
  for (unsigned i = 0; i < n; i++) {
    float rx = (float)raw[i].x, ry = (float)raw[i].y;
    int32_t ex = round_f(cal->a * rx + cal->b * ry + cal->c) - scr[i].x;
    int32_t ey = round_f(cal->d * rx + cal->e * ry + cal->f) - scr[i].y;
    if (ex < 0) {
      ex = -ex;
    }
    if (ey < 0) {
      ey = -ey;
    }
    worst = ex > worst ? ex : worst;
    worst = ey > worst ? ey : worst;
  }
  return worst;
}

uint16_t touch_median(uint16_t *v, unsigned n) {
  if (n == 0) {
    return 0;
  }
  for (unsigned i = 1; i < n; i++) { /* umetanje, n je malo */
    uint16_t key = v[i];
    unsigned j = i;
    while (j > 0 && v[j - 1] > key) {
      v[j] = v[j - 1];
      j--;
    }
    v[j] = key;
  }
  return v[n / 2];
}

uint16_t touch_pressure(uint16_t z1, uint16_t z2) {
  if (z2 <= z1) {
    return 4095u;
  }
  uint16_t diff = (uint16_t)(z2 - z1);
  return diff >= 4095u ? 0u : (uint16_t)(4095u - diff);
}

void touch_axis_init(touch_axis_t *a, int32_t span_guess) {
  a->span = span_guess;
  a->learned = 0;
}

int32_t touch_axis_merge(touch_axis_t *a, uint16_t rn, uint16_t rr) {
  int ok_n = rn < TOUCH_ADC_VALID_MAX;
  int ok_r = rr < TOUCH_ADC_VALID_MAX;
  if (ok_n && ok_r) {
    int32_t sum = (int32_t)rn + (int32_t)rr; /* oba ocitanja ispravna: zbir je span */
    if (sum > 1000 && sum < 8190) {
      a->span = a->learned ? a->span + (sum - a->span) / 4 : sum;
      a->learned = 1;
    }
    return ((int32_t)rn + (a->span - (int32_t)rr)) / 2;
  }
  if (ok_n) {
    return (int32_t)rn;
  }
  if (ok_r) {
    return a->span - (int32_t)rr;
  }
  return a->span / 2; /* oba zasicena: ne bi se smjelo desiti; sredina da kalibracija ne pobjegne */
}
