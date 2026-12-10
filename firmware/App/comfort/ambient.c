#include "ambient.h"

#include "main.h"
#include "sensor_math.h"

extern I2C_HandleTypeDef hi2c1;
extern I2C_HandleTypeDef hi2c2;

#define VEML_ADDR (0x29u << 1)
#define VEML_REG_CONF 0x00
#define VEML_REG_ALS 0x04
/* ALS_CONF_0: SENS = 1 (1/8, bit 12), DG = 0, GAIN = 0, IT = 100 ms (bitovi 9:6 = 0000), SD = 0 (ukljucen) */
#define VEML_CONF_VALUE 0x1000
#define READ_PERIOD_MS 2000
#define VALUE_MAX_AGE_MS 15000
#define BUS_COUNT 2

static I2C_HandleTypeDef *const buses[BUS_COUNT] = {&hi2c1, &hi2c2};

static uint8_t cur_bus;
static uint8_t configured;
static uint32_t t_last, t_valid;
static int have_value;
static int32_t last_lux_milli;

/* Registri su 16-bitni, prvo nizi bajt. */
static int reg_write(uint8_t reg, uint16_t v) {
  uint8_t d[2] = {(uint8_t)(v & 0xFF), (uint8_t)(v >> 8)};
  return HAL_I2C_Mem_Write(buses[cur_bus], VEML_ADDR, reg, I2C_MEMADD_SIZE_8BIT, d, 2, 10) == HAL_OK;
}

static int reg_read(uint8_t reg, uint16_t *v) {
  uint8_t d[2];
  if (HAL_I2C_Mem_Read(buses[cur_bus], VEML_ADDR, reg, I2C_MEMADD_SIZE_8BIT, d, 2, 10) != HAL_OK) {
    return 0;
  }
  *v = (uint16_t)(d[0] | (d[1] << 8));
  return 1;
}

void ambient_process(uint32_t now) {
  if (now - t_last < READ_PERIOD_MS) {
    return;
  }
  t_last = now;

  if (!configured) {
    /* trazi senzor: probaj obje magistrale, pocev od one na kojoj je zadnji put bio */
    for (int i = 0; i < BUS_COUNT; i++) {
      if (reg_write(VEML_REG_CONF, VEML_CONF_VALUE)) {
        configured = 1;
        return; /* prvo mjerenje je gotovo za ~100 ms, cita se u sljedecem ciklusu */
      }
      cur_bus = (uint8_t)((cur_bus + 1) % BUS_COUNT);
    }
    return;
  }

  uint16_t counts;
  if (!reg_read(VEML_REG_ALS, &counts)) {
    configured = 0; /* izgubljen: ponovo trazi i konfigurisi */
    return;
  }
  last_lux_milli = sm_veml6035_lux_milli(counts);
  have_value = 1;
  t_valid = now;
}

int ambient_get(int32_t *lux_milli) {
  if (!have_value || HAL_GetTick() - t_valid > VALUE_MAX_AGE_MS) {
    return 0;
  }
  *lux_milli = last_lux_milli;
  return 1;
}
