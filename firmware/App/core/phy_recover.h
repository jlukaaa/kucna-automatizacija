/*
 * Oporavak i dijagnostika Ethernet PHY-a (LAN8720A), issue #9.
 *
 * Problem: poslije reseta MCU-a (dugme ili openocd) PHY ostaje u losem stanju (RX mrtav, brzo raste
 * brojac gresaka simbola), a popravi ga samo potpuno iskljucivanje napajanja. Hipoteza: reset MCU-a ne
 * resetuje PHY, a takt MCO (PA8) se na trenutak prekine, pa PHY-ev PLL ostane pogresno zakljucan.
 * Popravka koja se isprobava: poslije pokretanja takta PHY se ugasi (power-down) i soft-resetuje.
 */
#ifndef PHY_RECOVER_H
#define PHY_RECOVER_H

#include <stdint.h>

/* 1 = radi power-down + soft reset PHY-a pri svakom pokretanju; 0 = stari tok (za poredjenje). */
#ifndef PHY_RECOVER
#define PHY_RECOVER 1
#endif

/* Poziva se jednom poslije LAN8742_Init (DevAddr je tada poznat). */
void phy_recover(void);

/*
 * Dijagnostika: svakih 200 ms upisuje registre PHY-a u phy_dbg[], koje je moguce citati i dok je mreza
 * mrtva (preko openocd: mdh <adresa> 10). Redoslijed:
 *   [0] BCR 0x00, [1] BSR 0x01, [2] ID1 0x02, [3] ID2 0x03, [4] SMR 0x12, [5] SECR 0x1A
 *   (brojac gresaka simbola), [6] ISFR 0x1D, [7] PHYSCSR 0x1F, [8] brojac ciklusa, [9] magic 0xA5C3.
 */
extern volatile uint16_t phy_dbg[10];
void phy_dbg_poll(uint32_t now_ms);

#endif /* PHY_RECOVER_H */
