#ifndef DALI_CTRL_H
#define DALI_CTRL_H

#include <stdint.h>

/*
 * Logika DALI svjetiljke (prijemna strana): iz primljenog okvira (adresa, naredba) racuna nivo svjetla
 * i PWM duty. Cista logika bez HAL-a, testira se na racunaru; ide na PIC cvor sa DALI clickom.
 *
 * Podrzano: direktna snaga luka (DAPC, S = 0) i naredbe OFF, UP, DOWN, STEP_UP, STEP_DOWN, RECALL_MAX,
 * RECALL_MIN; adresiranje kratkom adresom, grupom i broadcastom. Pojednostavljenja: nema fade-a (nivo se
 * mijenja odmah), UP i DOWN su jedan korak od DALI_CTRL_STEP, nema konfiguracionih naredbi, scena,
 * upita ni odgovora (backward frame).
 *
 * Nivo je 0 (ugasi) ili 1..254, kao u dali_frame.h; veza sa PWM-om je linearna.
 */
#define DALI_CTRL_NO_ADDR 0xFF /* nema kratke adrese: odaziva se samo na grupe i broadcast */
#define DALI_CTRL_STEP 16      /* korak naredbi UP i DOWN */

typedef struct {
  uint8_t short_addr; /* 0..63 ili DALI_CTRL_NO_ADDR */
  uint16_t groups;    /* bit n = clan grupe n (0..15) */
  uint8_t level;      /* trenutni nivo 0..254 */
  uint8_t min_level;  /* najmanji nivo kad je upaljeno (1..max) */
  uint8_t max_level;  /* najveci nivo (min..254) */
  uint8_t last_on;    /* zadnji nivo prije gasenja, za buduce ON naredbe */
} dali_ctrl_t;

void dali_ctrl_init(dali_ctrl_t *c, uint8_t short_addr, uint16_t groups);

/*
 * Obradjuje okvir. Vraca 1 ako je okvir bio za ovu svjetiljku (nivo je mozda promijenjen), a 0 ako
 * nije (druga adresa, posebna naredba, nepodrzana naredba, DAPC 255 = MASK).
 */
int dali_ctrl_apply(dali_ctrl_t *c, uint8_t addr, uint8_t data);

/* Nivo 0..254 -> broj otkucaja tajmera u kojima je izlaz visok, linearno, pri periodi period_ticks. */
uint32_t dali_level_to_duty(uint8_t level, uint32_t period_ticks);

#endif /* DALI_CTRL_H */
