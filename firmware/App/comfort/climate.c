#include "climate.h"

#include <stdio.h>

#include "main.h"
#include "sensor_math.h"

extern I2C_HandleTypeDef hi2c1;

#define HS3001_ADDR (0x44u << 1) /* HAL trazi 7-bitnu adresu pomjerenu ulijevo */
#define MEASURE_PERIOD_MS 2000   /* koliko cesto se mjeri */
#define CONVERSION_WAIT_MS 50    /* 14-bitna konverzija temperature i vlaznosti traje kratko; ovo je rezerva */
#define VALUE_MAX_AGE_MS 15000   /* starije vrijednosti se ne objavljuju (senzor odspojen) */
#define I2C_ERRORS_BEFORE_RESET 3

typedef enum { CL_IDLE, CL_WAITING } cl_state_t;

static char scan_text[40];
static cl_state_t state = CL_IDLE;
static uint32_t t_last_cycle, t_request, t_valid;
static int have_value;
static int32_t last_temp_mC;
static uint32_t last_rh_milli;
static uint8_t i2c_errors;

void climate_init(void) {
  size_t n = 0;
  scan_text[0] = 0;
  for (uint16_t a = 0x08; a <= 0x77; a++) {
    if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(a << 1), 1, 2) == HAL_OK) {
      int w = snprintf(scan_text + n, sizeof(scan_text) - n, "%s%02x", n ? "," : "", (unsigned)a);
      if (w < 0 || (size_t)w >= sizeof(scan_text) - n) {
        break; /* nema mjesta za jos adresa */
      }
      n += (size_t)w;
    }
  }
}

const char *climate_scan_result(void) { return scan_text; }

static void bus_error(void) {
  state = CL_IDLE;
  if (++i2c_errors >= I2C_ERRORS_BEFORE_RESET) {
    i2c_errors = 0;
    HAL_I2C_DeInit(&hi2c1);
    HAL_I2C_Init(&hi2c1);
  }
}

void climate_process(uint32_t now) {
  if (state == CL_IDLE) {
    if (now - t_last_cycle < MEASURE_PERIOD_MS) {
      return;
    }
    t_last_cycle = now;
    /* "Measurement request" = adresa sa W bitom bez podataka; IsDeviceReady radi upravo to. */
    if (HAL_I2C_IsDeviceReady(&hi2c1, HS3001_ADDR, 1, 5) == HAL_OK) {
      t_request = now;
      state = CL_WAITING;
    } else {
      bus_error();
    }
    return;
  }

  if (now - t_request < CONVERSION_WAIT_MS) {
    return;
  }
  uint8_t buf[4];
  state = CL_IDLE;
  if (HAL_I2C_Master_Receive(&hi2c1, HS3001_ADDR, buf, sizeof(buf), 10) != HAL_OK) {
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
