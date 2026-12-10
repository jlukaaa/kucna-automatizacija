#include "dali_frame.h"

uint8_t dali_addr_short(uint8_t short_addr, int is_command) {
  return (uint8_t)(((short_addr & 0x3F) << 1) | (is_command ? 1 : 0));
}

uint8_t dali_addr_group(uint8_t group, int is_command) {
  return (uint8_t)(0x80 | ((group & 0x0F) << 1) | (is_command ? 1 : 0));
}

size_t dali_encode_forward(uint8_t addr, uint8_t data, uint8_t levels[DALI_HALF_BITS]) {
  if (levels == NULL) {
    return 0;
  }
  size_t n = 0;
  /* 17 bita: start (1), pa adresa i naredba, MSB prvi */
  for (int i = 0; i < 17; i++) {
    int bit;
    if (i == 0) {
      bit = 1;
    } else if (i <= 8) {
      bit = (addr >> (8 - i)) & 1;
    } else {
      bit = (data >> (16 - i)) & 1;
    }
    levels[n++] = bit ? 0 : 1; /* prva poluperioda: 1 -> nisko, 0 -> visoko */
    levels[n++] = bit ? 1 : 0; /* druga poluperioda */
  }
  /* dva stop bita: linija mirna (visoko) 4 poluperiode */
  for (int i = 0; i < 4; i++) {
    levels[n++] = 1;
  }
  return n;
}

uint8_t dali_percent_to_level(uint8_t percent) {
  if (percent == 0) {
    return 0;
  }
  if (percent >= 100) {
    return 254;
  }
  /* 1..99 % -> 1..253, zaokruzeno */
  return (uint8_t)(1 + ((uint32_t)(percent - 1) * 253 + 49) / 98);
}
