#include <stdint.h>

#include "dali_frame.h"
#include "dali_rx.h"
#include "minitest.h"

/*
 * Generator ivica iz nivoa po poluperiodama (dali_encode_forward). scale = odstupanje sata predajnika u
 * promilima (1000 = tacno), jit = najveca smetnja vremena ivice u us (ponavljajuca, deterministicka).
 * Vraca broj ivica, a vrijeme zadnje ivice u *t_last. Linija je prije okvira mirna (visoko).
 */
typedef struct {
  uint32_t t;
  uint8_t level;
} edge_t;

static int make_edges(const uint8_t *lv, int n, uint32_t t0, int scale, int jit, edge_t *out) {
  int ne = 0;
  uint8_t prev = 1;
  static const int pat[] = {0, 1, -1, 1, 0, -1, -1, 1};
  for (int i = 0; i < n; i++) {
    if (lv[i] != prev) {
      int64_t t = (int64_t)t0 + (int64_t)i * DALI_TE_US * scale / 1000;
      t += (int64_t)pat[ne % 8] * jit;
      out[ne].t = (uint32_t)t;
      out[ne].level = lv[i];
      ne++;
      prev = lv[i];
    }
  }
  return ne;
}

/* Predaje okvir dekoderu i vraca 1 ako je primljen ispravno (a, d popunjeni). */
static int run(dali_rx_t *rx, uint8_t addr, uint8_t data, uint32_t t0, int scale, int jit, uint8_t *a,
               uint8_t *d) {
  uint8_t lv[DALI_HALF_BITS];
  edge_t e[40];
  dali_encode_forward(addr, data, lv);
  int ne = make_edges(lv, DALI_HALF_BITS, t0, scale, jit, e);
  uint32_t last = t0;
  for (int i = 0; i < ne; i++) {
    dali_rx_edge(rx, e[i].t, e[i].level ^ rx->invert);
    last = e[i].t;
  }
  return dali_rx_poll(rx, last + DALI_RX_IDLE_US + 10, a, d);
}

static void test_all_frames(void) {
  dali_rx_t rx;
  dali_rx_init(&rx, 0);
  uint8_t a, d;
  int ok = 0;
  for (int addr = 0; addr < 256; addr++) {
    for (int data = 0; data < 256; data += 3) {
      if (run(&rx, (uint8_t)addr, (uint8_t)data, 100000, 1000, 0, &a, &d) && a == addr && d == data) {
        ok++;
      }
    }
  }
  CHECK_EQ(256 * 86, ok);
  CHECK_EQ(0, rx.errors);
}

static void test_clock_and_jitter(void) {
  uint8_t a, d;
  /* sat predajnika +-10% i smetnja ivica do 40 us */
  static const int scales[] = {900, 950, 1000, 1050, 1100};
  for (unsigned s = 0; s < sizeof(scales) / sizeof(scales[0]); s++) {
    dali_rx_t rx;
    dali_rx_init(&rx, 0);
    int ok = 0;
    for (int addr = 0; addr < 256; addr += 11) {
      for (int data = 0; data < 256; data += 13) {
        ok += run(&rx, (uint8_t)addr, (uint8_t)data, 5000, scales[s], 40, &a, &d) && a == addr && d == data;
      }
    }
    CHECK_EQ(24 * 20, ok);
  }
}

static void test_inverted(void) {
  dali_rx_t rx;
  dali_rx_init(&rx, 1);
  uint8_t a = 0, d = 0;
  CHECK(run(&rx, 0xFE, 0x80, 1000, 1000, 0, &a, &d));
  CHECK_EQ(0xFE, a);
  CHECK_EQ(0x80, d);
}

static void test_wrap_and_back_to_back(void) {
  dali_rx_t rx;
  dali_rx_init(&rx, 0);
  uint8_t a, d;
  /* sat se prelijeva usred okvira */
  CHECK(run(&rx, 0x12, 0x34, 0xFFFFFF00u - 3000, 1000, 0, &a, &d) );
  CHECK_EQ(0x12, a);
  CHECK(run(&rx, 0x56, 0x78, 0xFFFFFF00u - 100, 1000, 0, &a, &d));
  CHECK_EQ(0x56, a);
  CHECK_EQ(0x78, d);
  CHECK_EQ(2, rx.frames);
  CHECK_EQ(0, rx.errors);
}

static void test_poll_not_early(void) {
  dali_rx_t rx;
  dali_rx_init(&rx, 0);
  uint8_t lv[DALI_HALF_BITS], a, d;
  edge_t e[40];
  dali_encode_forward(0xFE, 0x01, lv);
  int ne = make_edges(lv, DALI_HALF_BITS, 1000, 1000, 0, e);
  for (int i = 0; i < ne; i++) {
    dali_rx_edge(&rx, e[i].t, e[i].level);
    CHECK_EQ(0, dali_rx_poll(&rx, e[i].t + 10, &a, &d)); /* usred okvira nista */
  }
  /* sat procitan prije zadnje ivice (prekid je upisao ivicu poslije): nije kraj okvira */
  CHECK_EQ(0, dali_rx_poll(&rx, e[ne - 1].t - 5, &a, &d));
  CHECK_EQ(0, dali_rx_poll(&rx, e[ne - 1].t + DALI_RX_IDLE_US - 1, &a, &d));
  CHECK_EQ(1, dali_rx_poll(&rx, e[ne - 1].t + DALI_RX_IDLE_US, &a, &d));
  CHECK_EQ(0xFE, a);
  CHECK_EQ(0, dali_rx_poll(&rx, e[ne - 1].t + DALI_RX_IDLE_US + 100, &a, &d)); /* jednom */
}

static void test_rejects(void) {
  uint8_t a, d;
  dali_rx_t rx;
  dali_rx_init(&rx, 0);

  /* kratak okvir: backward frame (start + 8 bita) */
  {
    uint8_t lv[DALI_HALF_BITS], part[20];
    edge_t e[40];
    dali_encode_forward(0xAA, 0x55, lv);
    for (int i = 0; i < 18; i++) {
      part[i] = lv[i]; /* 9 bita */
    }
    int n = 18;
    part[n++] = 1;
    part[n++] = 1;
    int ne = make_edges(part, n, 1000, 1000, 0, e);
    for (int i = 0; i < ne; i++) {
      dali_rx_edge(&rx, e[i].t, e[i].level);
    }
    CHECK_EQ(0, dali_rx_poll(&rx, e[ne - 1].t + 3000, &a, &d));
    CHECK_EQ(1, rx.errors);
  }

  /* predug okvir: 17 bita pa jos jedan bit 0 (kao 25-bitni DALI-2 okvir) */
  {
    uint8_t lv[40];
    edge_t e[44];
    dali_encode_forward(0xFE, 0x01, lv);
    lv[34] = 1;
    lv[35] = 0;
    for (int i = 36; i < 40; i++) {
      lv[i] = 1;
    }
    int ne = make_edges(lv, 40, 1000, 1000, 0, e);
    for (int i = 0; i < ne; i++) {
      dali_rx_edge(&rx, e[i].t, e[i].level);
    }
    CHECK_EQ(0, dali_rx_poll(&rx, e[ne - 1].t + 3000, &a, &d));
    CHECK_EQ(2, rx.errors);
  }

  /* start bit 0 (pocetak je padajuca, pa padajuca usred bita: 1 pa 0 nije start) */
  {
    uint8_t lv[8] = {0, 0, 1, 1, 1, 1, 1, 1};
    edge_t e[8];
    int ne = make_edges(lv, 8, 1000, 1000, 0, e);
    for (int i = 0; i < ne; i++) {
      dali_rx_edge(&rx, e[i].t, e[i].level);
    }
    CHECK_EQ(0, dali_rx_poll(&rx, e[ne - 1].t + 3000, &a, &d));
    CHECK_EQ(3, rx.errors);
  }

  /* smetnja: kratki impuls 50 us */
  dali_rx_edge(&rx, 100000, 0);
  dali_rx_edge(&rx, 100050, 1);
  CHECK_EQ(0, dali_rx_poll(&rx, 103000, &a, &d));
  CHECK_EQ(4, rx.errors);

  /* rastuca ivica u mirovanju se ignorise, a poslije toga normalan okvir prolazi */
  dali_rx_edge(&rx, 200000, 1);
  CHECK(run(&rx, 0x01, 0xFF, 300000, 1000, 0, &a, &d));
  CHECK_EQ(0x01, a);
  CHECK_EQ(0xFF, d);
  CHECK_EQ(4, rx.errors);
}

int main(void) {
  test_all_frames();
  test_clock_and_jitter();
  test_inverted();
  test_wrap_and_back_to_back();
  test_poll_not_early();
  test_rejects();
  return MT_RESULT();
}
