#include "dali_ctrl.h"

#include "dali_frame.h"

#define DALI_CMD_STEP_UP 0x03
#define DALI_CMD_STEP_DOWN 0x04

void dali_ctrl_init(dali_ctrl_t *c, uint8_t short_addr, uint16_t groups) {
  c->short_addr = (short_addr < 64) ? short_addr : DALI_CTRL_NO_ADDR;
  c->groups = groups;
  c->level = 0;
  c->min_level = 1;
  c->max_level = 254;
  c->last_on = 254;
}

static void set_level(dali_ctrl_t *c, int level) {
  if (level <= 0) {
    c->level = 0;
    return;
  }
  if (level < c->min_level) {
    level = c->min_level;
  }
  if (level > c->max_level) {
    level = c->max_level;
  }
  c->level = (uint8_t)level;
  c->last_on = c->level;
}

/* UP, DOWN i koraci: ugasena svjetiljka se ne pali, a gore i dolje staje na granicama (ne gasi). */
static void step(dali_ctrl_t *c, int delta) {
  if (c->level == 0) {
    return;
  }
  int nl = (int)c->level + delta;
  set_level(c, nl < (int)c->min_level ? (int)c->min_level : nl); /* gornju granicu ogranici set_level */
}

/* Da li je adresni bajt za ovu svjetiljku. */
static int addressed(const dali_ctrl_t *c, uint8_t addr) {
  if (addr == DALI_ADDR_BROADCAST_DAPC || addr == DALI_ADDR_BROADCAST_CMD) {
    return 1;
  }
  uint8_t y = (uint8_t)(addr >> 1);
  if ((addr & 0x80) == 0) { /* 0AAAAAAS: kratka adresa */
    return c->short_addr != DALI_CTRL_NO_ADDR && y == c->short_addr;
  }
  if ((addr & 0xE0) == 0x80) { /* 100GGGGS: grupa */
    return (c->groups >> (y & 0x0F)) & 1;
  }
  return 0; /* 101xxxxx i 11xxxxxx: posebne naredbe (inicijalizacija), ne podrzavamo */
}

int dali_ctrl_apply(dali_ctrl_t *c, uint8_t addr, uint8_t data) {
  if (!addressed(c, addr)) {
    return 0;
  }
  if ((addr & 1) == 0) { /* S = 0: direktna snaga luka */
    if (data == 0xFF) {
      return 0; /* MASK: bez promjene */
    }
    set_level(c, data);
    return 1;
  }
  switch (data) {
    case DALI_CMD_OFF:
      c->level = 0;
      return 1;
    case DALI_CMD_UP:
      step(c, DALI_CTRL_STEP);
      return 1;
    case DALI_CMD_DOWN:
      step(c, -DALI_CTRL_STEP);
      return 1;
    case DALI_CMD_STEP_UP:
      step(c, 1);
      return 1;
    case DALI_CMD_STEP_DOWN:
      step(c, -1);
      return 1;
    case DALI_CMD_RECALL_MAX:
      set_level(c, c->max_level);
      return 1;
    case DALI_CMD_RECALL_MIN:
      set_level(c, c->min_level);
      return 1;
    default:
      return 0;
  }
}

uint32_t dali_level_to_duty(uint8_t level, uint32_t period_ticks) {
  if (level == 0) {
    return 0;
  }
  if (level >= 254) {
    return period_ticks;
  }
  return (uint32_t)(((uint64_t)level * period_ticks + 127) / 254);
}
