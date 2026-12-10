#include "phy_recover.h"

#include "lan8742.h"
#include "main.h"

extern lan8742_Object_t LAN8742;

#define PHY_POWERDOWN_MS 100
#define PHY_RESET_TIMEOUT_MS 200
#define PHY_SETTLE_MS 100
#define PHY_DBG_PERIOD_MS 200
#define PHY_DBG_MAGIC 0xA5C3

volatile uint16_t phy_dbg[10];

static uint32_t rd(uint32_t reg) {
  uint32_t v = 0;
  if (LAN8742.IO.ReadReg(LAN8742.DevAddr, reg, &v) != 0) {
    return 0xFFFF; /* MDIO ne odgovara */
  }
  return v & 0xFFFF;
}

static void wr(uint32_t reg, uint32_t v) { (void)LAN8742.IO.WriteReg(LAN8742.DevAddr, reg, v); }

void phy_recover(void) {
#if PHY_RECOVER
  wr(LAN8742_BCR, LAN8742_BCR_POWER_DOWN);
  HAL_Delay(PHY_POWERDOWN_MS);
  wr(LAN8742_BCR, LAN8742_BCR_SOFT_RESET);
  uint32_t t0 = HAL_GetTick();
  while ((rd(LAN8742_BCR) & LAN8742_BCR_SOFT_RESET) && HAL_GetTick() - t0 < PHY_RESET_TIMEOUT_MS) {
  }
  HAL_Delay(PHY_SETTLE_MS);
#endif
}

void phy_dbg_poll(uint32_t now) {
  static uint32_t t_last;
  if (now - t_last < PHY_DBG_PERIOD_MS) {
    return;
  }
  t_last = now;
  phy_dbg[0] = (uint16_t)rd(LAN8742_BCR);
  phy_dbg[1] = (uint16_t)rd(LAN8742_BSR);
  phy_dbg[2] = (uint16_t)rd(2);
  phy_dbg[3] = (uint16_t)rd(3);
  phy_dbg[4] = (uint16_t)rd(LAN8742_SMR);
  phy_dbg[5] = (uint16_t)rd(LAN8742_SECR);
  phy_dbg[6] = (uint16_t)rd(LAN8742_ISFR);
  phy_dbg[7] = (uint16_t)rd(LAN8742_PHYSCSR);
  phy_dbg[8]++;
  phy_dbg[9] = PHY_DBG_MAGIC;
}
