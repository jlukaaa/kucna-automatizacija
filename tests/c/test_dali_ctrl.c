#include <stdint.h>

#include "dali_ctrl.h"
#include "dali_frame.h"
#include "minitest.h"

static void test_dapc_broadcast(void) {
  dali_ctrl_t c;
  dali_ctrl_init(&c, DALI_CTRL_NO_ADDR, 0);
  CHECK_EQ(0, c.level);
  CHECK_EQ(1, dali_ctrl_apply(&c, DALI_ADDR_BROADCAST_DAPC, 128));
  CHECK_EQ(128, c.level);
  CHECK_EQ(1, dali_ctrl_apply(&c, DALI_ADDR_BROADCAST_DAPC, 254));
  CHECK_EQ(254, c.level);
  CHECK_EQ(1, dali_ctrl_apply(&c, DALI_ADDR_BROADCAST_DAPC, 0));
  CHECK_EQ(0, c.level);
  /* MASK ne mijenja nista */
  dali_ctrl_apply(&c, DALI_ADDR_BROADCAST_DAPC, 100);
  CHECK_EQ(0, dali_ctrl_apply(&c, DALI_ADDR_BROADCAST_DAPC, 255));
  CHECK_EQ(100, c.level);
}

static void test_addressing(void) {
  dali_ctrl_t c;
  dali_ctrl_init(&c, 5, (uint16_t)(1u << 3));
  /* kratka adresa */
  CHECK_EQ(1, dali_ctrl_apply(&c, dali_addr_short(5, 0), 77));
  CHECK_EQ(77, c.level);
  CHECK_EQ(0, dali_ctrl_apply(&c, dali_addr_short(6, 0), 10));
  CHECK_EQ(77, c.level);
  CHECK_EQ(0, dali_ctrl_apply(&c, dali_addr_short(4, 0), 10));
  /* grupa */
  CHECK_EQ(1, dali_ctrl_apply(&c, dali_addr_group(3, 0), 33));
  CHECK_EQ(33, c.level);
  CHECK_EQ(0, dali_ctrl_apply(&c, dali_addr_group(2, 0), 44));
  CHECK_EQ(33, c.level);
  /* broadcast naredba */
  CHECK_EQ(1, dali_ctrl_apply(&c, DALI_ADDR_BROADCAST_CMD, DALI_CMD_OFF));
  CHECK_EQ(0, c.level);
  /* posebne naredbe (inicijalizacija, 0xA1..) se ne obradjuju */
  CHECK_EQ(0, dali_ctrl_apply(&c, 0xA5, 0x00));
  CHECK_EQ(0, dali_ctrl_apply(&c, 0xC1, 0x10));
  CHECK_EQ(0, dali_ctrl_apply(&c, 0xFD, 0x10)); /* broadcast unaddressed */
}

static void test_no_short_addr(void) {
  dali_ctrl_t c;
  dali_ctrl_init(&c, DALI_CTRL_NO_ADDR, 0);
  /* adresa 0x7E/0x7F = kratka adresa 63; bez dodijeljene adrese ne smije se odazvati */
  CHECK_EQ(0, dali_ctrl_apply(&c, dali_addr_short(63, 0), 50));
  CHECK_EQ(0, c.level);
  dali_ctrl_init(&c, 200, 0); /* nevazeca adresa -> nema adrese */
  CHECK_EQ(DALI_CTRL_NO_ADDR, c.short_addr);
}

static void test_commands(void) {
  dali_ctrl_t c;
  dali_ctrl_init(&c, 0, 0);
  uint8_t a = dali_addr_short(0, 1);
  dali_ctrl_apply(&c, dali_addr_short(0, 0), 100);
  CHECK_EQ(1, dali_ctrl_apply(&c, a, DALI_CMD_UP));
  CHECK_EQ(100 + DALI_CTRL_STEP, c.level);
  CHECK_EQ(1, dali_ctrl_apply(&c, a, DALI_CMD_DOWN));
  CHECK_EQ(100, c.level);
  CHECK_EQ(1, dali_ctrl_apply(&c, a, DALI_CMD_RECALL_MAX));
  CHECK_EQ(254, c.level);
  dali_ctrl_apply(&c, a, DALI_CMD_UP);
  CHECK_EQ(254, c.level); /* gore staje na maksimumu */
  CHECK_EQ(1, dali_ctrl_apply(&c, a, DALI_CMD_RECALL_MIN));
  CHECK_EQ(1, c.level);
  dali_ctrl_apply(&c, a, DALI_CMD_DOWN);
  CHECK_EQ(1, c.level); /* dolje ne gasi */
  dali_ctrl_apply(&c, a, 0x04); /* STEP_DOWN */
  CHECK_EQ(1, c.level);
  dali_ctrl_apply(&c, a, 0x03); /* STEP_UP */
  CHECK_EQ(2, c.level);
  /* nepodrzana naredba */
  CHECK_EQ(0, dali_ctrl_apply(&c, a, 0x90));
  CHECK_EQ(2, c.level);
}

static void test_off_stays_off(void) {
  dali_ctrl_t c;
  dali_ctrl_init(&c, 0, 0);
  uint8_t a = dali_addr_short(0, 1);
  /* UP i DOWN ne pale ugasenu svjetiljku */
  dali_ctrl_apply(&c, a, DALI_CMD_UP);
  CHECK_EQ(0, c.level);
  dali_ctrl_apply(&c, a, DALI_CMD_DOWN);
  CHECK_EQ(0, c.level);
  dali_ctrl_apply(&c, a, 0x03);
  CHECK_EQ(0, c.level);
}

static void test_limits(void) {
  dali_ctrl_t c;
  dali_ctrl_init(&c, 0, 0);
  c.min_level = 20;
  c.max_level = 200;
  uint8_t d = dali_addr_short(0, 0);
  dali_ctrl_apply(&c, d, 5);
  CHECK_EQ(20, c.level); /* DAPC ispod minimuma -> minimum, ne gasi */
  dali_ctrl_apply(&c, d, 250);
  CHECK_EQ(200, c.level);
  dali_ctrl_apply(&c, d, 0);
  CHECK_EQ(0, c.level); /* 0 uvijek gasi */
}

static void test_duty(void) {
  CHECK_EQ(0, dali_level_to_duty(0, 1000));
  CHECK_EQ(1000, dali_level_to_duty(254, 1000));
  CHECK_EQ(1000, dali_level_to_duty(255, 1000));
  CHECK_EQ(500, dali_level_to_duty(127, 1000));
  CHECK_EQ(4, dali_level_to_duty(1, 1000)); /* 1/254 = 0,39 % */
  /* monotono rastuce */
  uint32_t prev = 0;
  for (int l = 0; l <= 254; l++) {
    uint32_t v = dali_level_to_duty((uint8_t)l, 1999);
    CHECK(v >= prev);
    prev = v;
  }
  /* sa dali_percent_to_level: 50 % ~ pola perioda */
  CHECK_NEAR(1000, dali_level_to_duty(dali_percent_to_level(50), 2000), 12);
  CHECK_EQ(0, dali_level_to_duty(dali_percent_to_level(0), 2000));
  CHECK_EQ(2000, dali_level_to_duty(dali_percent_to_level(100), 2000));
}

int main(void) {
  test_dapc_broadcast();
  test_addressing();
  test_no_short_addr();
  test_commands();
  test_off_stays_off();
  test_limits();
  test_duty();
  return MT_RESULT();
}
