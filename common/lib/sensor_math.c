#include "sensor_math.h"

#include <stdio.h>

#define SM_ADC_MAX 4095
#define SM_V25_UV 760000
#define SM_VREFINT_MV 1210

int32_t sm_adc_to_vsense_uv(uint16_t raw, uint32_t vref_mv) {
  if (raw > SM_ADC_MAX) {
    raw = SM_ADC_MAX;
  }
  return (int32_t)(((int64_t)raw * (int64_t)vref_mv * 1000) / SM_ADC_MAX);
}

int32_t sm_temp_mC_from_adc(uint16_t raw, uint32_t vref_mv) {
  /* dT[C] = dV[uV] / 2500  ->  dT[mC] = dV * 2 / 5 */
  int64_t dv = (int64_t)sm_adc_to_vsense_uv(raw, vref_mv) - SM_V25_UV;
  return (int32_t)(dv * 2 / 5 + 25000);
}

int sm_format_milli(char *buf, size_t size, int32_t milli) {
  uint32_t a = milli < 0 ? (uint32_t)(-(int64_t)milli) : (uint32_t)milli;
  return snprintf(buf, size, "%s%lu.%03lu", milli < 0 ? "-" : "",
                  (unsigned long)(a / 1000), (unsigned long)(a % 1000));
}

#define SM_HS3001_FULL_SCALE 16383 /* 2^14 - 1 */

int sm_hs3001_decode(const uint8_t buf[4], int32_t *temp_mC, uint32_t *rh_milli) {
  if ((buf[0] >> 6) != 0) {
    return 0; /* status nije "vazeci podatak" */
  }
  uint32_t hum = (((uint32_t)buf[0] << 8) | buf[1]) & 0x3FFF;
  uint32_t tmp = (((uint32_t)buf[2] << 8) | buf[3]) >> 2;
  *rh_milli = (uint32_t)(((uint64_t)hum * 100000 + SM_HS3001_FULL_SCALE / 2) / SM_HS3001_FULL_SCALE);
  *temp_mC = (int32_t)(((int64_t)tmp * 165000 + SM_HS3001_FULL_SCALE / 2) / SM_HS3001_FULL_SCALE) - 40000;
  return 1;
}

int32_t sm_veml6035_lux_milli(uint16_t counts) {
  /* 0.1024 lx = 102.4 mlx = 1024 / 10 */
  return (int32_t)(((uint64_t)counts * 1024 + 5) / 10);
}

uint32_t sm_vref_mv_from_vrefint(uint16_t raw_vrefint) {
  if (raw_vrefint == 0) {
    return 0;
  }
  if (raw_vrefint > SM_ADC_MAX) {
    raw_vrefint = SM_ADC_MAX;
  }
  return (uint32_t)(((uint64_t)SM_VREFINT_MV * SM_ADC_MAX + raw_vrefint / 2) / raw_vrefint);
}
