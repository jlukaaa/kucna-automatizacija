#include <stdint.h>
#include <string.h>

#include "minitest.h"
#include "thermostat.h"

#define C(x) ((int32_t)((x) * 1000))

static thermostat_t th;

static void fresh(void) {
  /* cilj 22 C, histereza 0,5 C, sigurnosna granica 40 C, min uklj. 30 s, min isklj. 30 s, max uklj. 10 min */
  thermostat_init(&th, C(22), 500, C(40), 30000, 30000, 600000);
  th.enabled = 1;
}

static void test_defaults(void) {
  thermostat_t t;
  thermostat_init(&t, C(22), 500, C(40), 30000, 30000, 600000);
  CHECK_EQ(0, t.enabled);
  CHECK_EQ(0, t.relay);
  CHECK_EQ(0, thermostat_update(&t, 1000, 1, C(10))); /* hladno, ali nije ukljuceno: relej ostaje isklj. */
}

static void test_basic_heating(void) {
  fresh();
  CHECK_EQ(0, thermostat_update(&th, 1000, 1, C(21.6))); /* iznad cilj - histereza (21,5): ne ukljucuje */
  CHECK_EQ(1, thermostat_update(&th, 2000, 1, C(21.5))); /* na granici: ukljuci (prvi put bez cekanja) */
  CHECK_EQ(1, thermostat_update(&th, 40000, 1, C(21.9))); /* ispod cilja: drzi */
  CHECK_EQ(0, thermostat_update(&th, 41000, 1, C(22.0))); /* dostignut cilj nakon min_on */
}

static void test_min_on_min_off(void) {
  fresh();
  CHECK_EQ(1, thermostat_update(&th, 1000, 1, C(20)));
  CHECK_EQ(1, thermostat_update(&th, 5000, 1, C(23))); /* cilj dostignut ali min_on (30 s) nije prosao */
  CHECK_EQ(0, thermostat_update(&th, 31000, 1, C(23)));
  CHECK_EQ(0, thermostat_update(&th, 40000, 1, C(20))); /* hladno, ali min_off (30 s) nije prosao */
  CHECK_EQ(1, thermostat_update(&th, 61000, 1, C(20)));
}

static void test_failsafe_immediate(void) {
  fresh();
  CHECK_EQ(1, thermostat_update(&th, 1000, 1, C(20)));
  CHECK_EQ(0, thermostat_update(&th, 2000, 0, 0)); /* senzor nestao: odmah isklj., bez min_on */
  fresh();
  CHECK_EQ(1, thermostat_update(&th, 1000, 1, C(20)));
  CHECK_EQ(0, thermostat_update(&th, 1500, 1, C(40))); /* sigurnosna granica */
  fresh();
  CHECK_EQ(1, thermostat_update(&th, 1000, 1, C(20)));
  th.enabled = 0; /* korisnik iskljuci regulaciju */
  CHECK_EQ(0, thermostat_update(&th, 1200, 1, C(20)));
}

static void test_failsafe_then_wait(void) {
  fresh();
  CHECK_EQ(1, thermostat_update(&th, 1000, 1, C(20)));
  CHECK_EQ(0, thermostat_update(&th, 2000, 0, 0));
  CHECK_EQ(0, thermostat_update(&th, 3000, 1, C(20))); /* senzor se vratio, ali min_off od gasenja nije prosao */
  CHECK_EQ(1, thermostat_update(&th, 32000, 1, C(20)));
}

static void test_max_on(void) {
  fresh();
  CHECK_EQ(1, thermostat_update(&th, 1000, 1, C(15))); /* hladno, nikad ne dostize cilj */
  CHECK_EQ(1, thermostat_update(&th, 500000, 1, C(15)));
  CHECK_EQ(0, thermostat_update(&th, 601000, 1, C(15))); /* 10 min neprekidno: iskljuci */
  CHECK_EQ(0, thermostat_update(&th, 620000, 1, C(15))); /* min_off */
  CHECK_EQ(1, thermostat_update(&th, 632000, 1, C(15)));
}


static void test_inhibit(void) {
  fresh();
  CHECK_EQ(1, thermostat_update(&th, 1000, 1, C(20)));
  th.inhibit = 1; /* ventilator hladi: grijac se gasi odmah, bez cekanja min_on */
  CHECK_EQ(0, thermostat_update(&th, 1500, 1, C(20)));
  th.inhibit = 0;
  CHECK_EQ(0, thermostat_update(&th, 2000, 1, C(20))); /* min_off od gasenja */
  CHECK_EQ(1, thermostat_update(&th, 32000, 1, C(20)));
}

static void test_cooler(void) {
  cooler_t c;
  cooler_init(&c, 500);
  CHECK_EQ(0, cooler_update(&c, 1, C(35), C(30))); /* hladjenje iskljuceno */
  c.enabled = 1;
  CHECK_EQ(0, cooler_update(&c, 1, C(30.4), C(30)));
  CHECK_EQ(1, cooler_update(&c, 1, C(30.5), C(30))); /* cilj + histereza: ukljuci */
  CHECK_EQ(1, cooler_update(&c, 1, C(30.2), C(30))); /* u pojasu: drzi */
  CHECK_EQ(0, cooler_update(&c, 1, C(30.0), C(30))); /* na cilju: iskljuci */
  CHECK_EQ(0, cooler_update(&c, 1, C(30.4), C(30)));
  CHECK_EQ(1, cooler_update(&c, 1, C(31), C(30)));
  CHECK_EQ(0, cooler_update(&c, 0, 0, C(30))); /* nema senzora: iskljuceno */
}

/*
 * Simulacija sobe sa grijacem i ventilatorom oko cilja 30 C (soba 22 C). Grijac i ventilator nikad ne rade zajedno,
 * a temperatura nakon dostizanja cilja ostaje u pojasu cilj +- 0,5 C (plus mali preskok zbog inercije).
 */
static void test_heat_and_cool(void) {
  thermostat_t h;
  cooler_t c;
  thermostat_init(&h, C(30), 500, C(40), 10000, 10000, 1800000);
  cooler_init(&c, 500);
  h.enabled = 1;
  c.enabled = 1;
  double temp = 22.0;
  double tmin = 99, tmax = 0;
  unsigned both = 0;
  uint32_t cool_edges = 0;
  uint8_t prev_cool = 0;
  for (uint32_t t = 0; t < 4 * 3600000u; t += 1000u) {
    int32_t mC = (int32_t)(temp * 1000);
    cooler_update(&c, 1, mC, h.target_mC);
    h.inhibit = c.on;
    thermostat_update(&h, t, 1, mC);
    both += (h.relay && c.on);
    if (c.on != prev_cool) {
      cool_edges++;
      prev_cool = c.on;
    }
    temp += h.relay ? 0.02 : 0.0;           /* grijanje */
    temp -= c.on ? 0.05 : 0.0;              /* ventilator hladi brze nego grijac grije */
    temp -= (temp - 22.0) * 0.0005;         /* gubici u okolinu */
    if ((t > 3600000u && t < 3 * 3600000u) || t > 3 * 3600000u + 1800000u) { /* ustaljeno stanje, bez poremecaja */
      tmin = temp < tmin ? temp : tmin;
      tmax = temp > tmax ? temp : tmax;
    }
    if (t == 3 * 3600000u) {
      temp += 4.0; /* poremecaj: soba se naglo ugrije (npr. vrata) */
    }
  }
  CHECK_EQ(0, both);
  CHECK(tmin > 29.3);
  CHECK(tmax < 30.8);
  CHECK(cool_edges < 200); /* ne mlati se */
}

static void test_tick_wraparound(void) {
  fresh();
  uint32_t t0 = 0xFFFFFFFFu - 10000u; /* uptime blizu prelaza preko 2^32 ms */
  CHECK_EQ(1, thermostat_update(&th, t0, 1, C(20)));
  CHECK_EQ(1, thermostat_update(&th, t0 + 20000u, 1, C(23))); /* min_on jos nije prosao (20 s) */
  CHECK_EQ(0, thermostat_update(&th, t0 + 31000u, 1, C(23))); /* prosao, brojac je presao 0 */
}

static void test_target_clamp(void) {
  fresh();
  thermostat_set_target(&th, C(5));
  CHECK_EQ(THERMOSTAT_TARGET_MIN_MC, th.target_mC);
  thermostat_set_target(&th, C(80));
  CHECK_EQ(THERMOSTAT_TARGET_MAX_MC, th.target_mC);
  thermostat_set_target(&th, C(24.5));
  CHECK_EQ(24500, th.target_mC);
}

static int parse(const char *s, int32_t *out) { return thermostat_parse_temp((const uint8_t *)s, (uint16_t)strlen(s), out); }

static void test_parse(void) {
  int32_t v = 0;
  CHECK_EQ(1, parse("22", &v));
  CHECK_EQ(22000, v);
  CHECK_EQ(1, parse("22.5", &v));
  CHECK_EQ(22500, v);
  CHECK_EQ(1, parse("22,5", &v));
  CHECK_EQ(22500, v);
  CHECK_EQ(1, parse("22.50", &v));
  CHECK_EQ(22500, v);
  CHECK_EQ(1, parse("22.25", &v));
  CHECK_EQ(22250, v);
  CHECK_EQ(1, parse("5", &v)); /* ispod opsega: svodi se na minimum */
  CHECK_EQ(THERMOSTAT_TARGET_MIN_MC, v);
  CHECK_EQ(1, parse("99", &v));
  CHECK_EQ(THERMOSTAT_TARGET_MAX_MC, v);
  v = 777;
  CHECK_EQ(0, parse("", &v));
  CHECK_EQ(0, parse(".5", &v));
  CHECK_EQ(0, parse("22.", &v));
  CHECK_EQ(0, parse("22.567", &v));
  CHECK_EQ(0, parse("2x", &v));
  CHECK_EQ(0, parse("-5", &v));
  CHECK_EQ(0, parse("222", &v));
  CHECK_EQ(0, parse("22.5.1", &v));
  CHECK_EQ(0, parse("22.5 ", &v));
  CHECK_EQ(0, parse("1234567", &v));
  CHECK_EQ(777, v); /* neispravan ulaz ne dira rezultat */
}

/* Simulacija: soba se grije kad je relej ukljucen, a hladi se sama; temperatura ostaje oko cilja. */
static void test_simulation(void) {
  fresh();
  double temp = 18.0;
  uint32_t switches = 0;
  uint8_t prev = 0;
  double tmax = 0;
  for (uint32_t t = 0; t < 3600000u; t += 1000u) {
    int on = thermostat_update(&th, t, 1, (int32_t)(temp * 1000));
    if (on != prev) {
      switches++;
      prev = (uint8_t)on;
    }
    temp += on ? 0.004 : 0.0;
    temp -= (temp - 18.0) * 0.0005; /* gubici */
    if (t > 1800000u && temp > tmax) {
      tmax = temp;
    }
  }
  CHECK(tmax < 22.3);
  CHECK(temp > 21.0);
  CHECK(switches < 40); /* za sat vremena ne smije se mlatiti */
}

int main(void) {
  test_defaults();
  test_basic_heating();
  test_min_on_min_off();
  test_failsafe_immediate();
  test_failsafe_then_wait();
  test_max_on();
  test_inhibit();
  test_cooler();
  test_heat_and_cool();
  test_tick_wraparound();
  test_target_clamp();
  test_parse();
  test_simulation();
  return MT_RESULT();
}
