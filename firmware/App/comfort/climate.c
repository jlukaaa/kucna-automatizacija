#include "climate.h"

#include <stdio.h>

#include "main.h"
#include "sensor_math.h"

/*
 * Na ploci su mikroBUS socketi 1-3 na I2C1 (PB8/PB9), a 4-5 na I2C2 (PF1 SCL / PF0 SDA).
 * Drajver skenira obje magistrale i HS3001 trazi na obje, pa clickovi mogu u bilo koji socket.
 */
extern I2C_HandleTypeDef hi2c1;
extern I2C_HandleTypeDef hi2c2;

#define HS3001_ADDR (0x44u << 1) /* HAL trazi 7-bitnu adresu pomjerenu ulijevo */
#define MEASURE_PERIOD_MS 500    /* koliko cesto se mjeri (regulacija grijaca i ventilatora koristi svjezu vrijednost) */
#define CONVERSION_WAIT_MS 50    /* 14-bitna konverzija temperature i vlaznosti traje kratko; ovo je rezerva */
#define VALUE_MAX_AGE_MS 15000   /* starije vrijednosti se ne objavljuju (senzor odspojen) */
#define I2C_ERRORS_BEFORE_RESET 3
#define BUS_COUNT 2

typedef enum { CL_IDLE, CL_WAITING } cl_state_t;

static I2C_HandleTypeDef *const buses[BUS_COUNT] = {&hi2c1, &hi2c2};
static const char *const bus_names[BUS_COUNT] = {"i2c1", "i2c2"};

static char scan_text[64];
static cl_state_t state = CL_IDLE;
static uint8_t cur_bus;        /* magistrala na kojoj je HS3001 zadnji put odgovorio (ili se trazi) */
static uint8_t probes_left;    /* koliko magistrala je jos ostalo da se proba u ovom ciklusu */
static uint32_t t_last_cycle, t_request, t_valid;
static int have_value;
static int32_t last_temp_mC;
static uint32_t last_rh_milli;
static uint8_t i2c_errors;

void climate_init(void) {
  size_t n = 0;
  scan_text[0] = 0;
  for (int b = 0; b < BUS_COUNT; b++) {
    for (uint16_t a = 0x08; a <= 0x77; a++) {
      if (HAL_I2C_IsDeviceReady(buses[b], (uint16_t)(a << 1), 1, 2) == HAL_OK) {
        int w = snprintf(scan_text + n, sizeof(scan_text) - n, "%s%s:%02x", n ? "," : "", bus_names[b], (unsigned)a);
        if (w < 0 || (size_t)w >= sizeof(scan_text) - n) {
          return; /* nema mjesta za jos adresa */
        }
        n += (size_t)w;
      }
    }
  }
}

const char *climate_scan_result(void) { return scan_text; }

static void bus_error(void) {
  state = CL_IDLE;
  if (++i2c_errors >= I2C_ERRORS_BEFORE_RESET) {
    i2c_errors = 0;
    HAL_I2C_DeInit(buses[cur_bus]);
    HAL_I2C_Init(buses[cur_bus]);
  }
}

void climate_process(uint32_t now) {
  if (state == CL_IDLE) {
    if (probes_left == 0) {
      if (now - t_last_cycle < MEASURE_PERIOD_MS) {
        return;
      }
      t_last_cycle = now;
      probes_left = BUS_COUNT;
    }
    /* "Measurement request" = adresa sa W bitom bez podataka; IsDeviceReady radi upravo to. */
    if (HAL_I2C_IsDeviceReady(buses[cur_bus], HS3001_ADDR, 1, 5) == HAL_OK) {
      probes_left = 0;
      t_request = now;
      state = CL_WAITING;
    } else {
      cur_bus = (uint8_t)((cur_bus + 1) % BUS_COUNT); /* probaj drugu magistralu */
      probes_left--;
      if (probes_left == 0) {
        bus_error();
      }
    }
    return;
  }

  if (now - t_request < CONVERSION_WAIT_MS) {
    return;
  }
  uint8_t buf[4];
  state = CL_IDLE;
  if (HAL_I2C_Master_Receive(buses[cur_bus], HS3001_ADDR, buf, sizeof(buf), 10) != HAL_OK) {
    bus_error();
    return;
  }
  i2c_errors = 0;
  int32_t t;
  uint32_t rh;
  if (sm_hs3001_decode(buf, &t, &rh)) { /* status "zastarjeli podatak" se preskace do sljedeceg ciklusa */
    last_temp_mC = t;
    last_rh_milli = rh;
    have_value = 1;
    t_valid = now;
  }
}

int climate_get(int32_t *temp_mC, uint32_t *rh_milli) {
  if (!have_value || HAL_GetTick() - t_valid > VALUE_MAX_AGE_MS) {
    return 0;
  }
  *temp_mC = last_temp_mC;
  *rh_milli = last_rh_milli;
  return 1;
}
