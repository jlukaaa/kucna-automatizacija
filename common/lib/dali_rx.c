#include "dali_rx.h"

#include <stddef.h>
#include <string.h>

#define FRAME_BITS 17 /* start bit + 8 adresa + 8 naredba */

void dali_rx_init(dali_rx_t *rx, int invert) {
  memset(rx, 0, sizeof(*rx));
  rx->invert = invert ? 1 : 0;
  rx->level = 1;
}

static void fail(dali_rx_t *rx) {
  rx->errors++;
  rx->active = 0;
}

/* Ivica usred bita: nivo poslije ivice je vrijednost bita (rastuca = 1). */
static void take_bit(dali_rx_t *rx, uint8_t level) {
  if (rx->bits >= FRAME_BITS || (rx->bits == 0 && level != 1)) {
    fail(rx); /* predugo, ili start bit nije 1 */
    return;
  }
  rx->shift = (rx->shift << 1) | level;
  rx->bits++;
  rx->at_mid = 1;
}

void dali_rx_edge(dali_rx_t *rx, uint32_t t_us, int raw_level) {
  uint8_t level = (uint8_t)((raw_level ? 1 : 0) ^ rx->invert);
  if (level == rx->level) {
    return; /* nije ivica */
  }
  rx->level = level;

  if (!rx->active) {
    if (level == 0) { /* okvir pocinje padajucom ivicom iz mirovanja */
      rx->active = 1;
      rx->bits = 0;
      rx->shift = 0;
      rx->at_mid = 0; /* ivica na pocetku start bita je granicna */
      rx->last_us = t_us;
    }
    return;
  }

  uint32_t dt = t_us - rx->last_us;
  rx->last_us = t_us;
  int is_short = dt >= DALI_RX_SHORT_MIN_US && dt < DALI_RX_SHORT_MAX_US;
  int is_long = dt >= DALI_RX_SHORT_MAX_US && dt < DALI_RX_LONG_MAX_US;

  if (!rx->at_mid) {
    /* poslije granicne ivice mora uslijediti ivica usred bita za pola bita */
    if (!is_short) {
      fail(rx);
      return;
    }
    take_bit(rx, level);
  } else if (is_short) {
    rx->at_mid = 0; /* granicna ivica izmedju dva ista bita */
  } else if (is_long) {
    take_bit(rx, level); /* sljedeci bit bez granicne ivice */
  } else {
    fail(rx);
  }
}

int dali_rx_poll(dali_rx_t *rx, uint32_t now_us, uint8_t *addr, uint8_t *data) {
  /* predznak: prekid je mogao upisati ivicu nakon sto je pozivalac procitao sat */
  if (!rx->active || (int32_t)(now_us - rx->last_us) < (int32_t)DALI_RX_IDLE_US) {
    return 0;
  }
  rx->active = 0;
  if (rx->bits != FRAME_BITS || rx->level != 1) {
    rx->errors++;
    return 0;
  }
  rx->frames++;
  if (addr != NULL) {
    *addr = (uint8_t)((rx->shift >> 8) & 0xFF);
  }
  if (data != NULL) {
    *data = (uint8_t)(rx->shift & 0xFF);
  }
  return 1;
}
