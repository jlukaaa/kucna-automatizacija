/*
 * DALI predajnik (DALI 2 click u socketu 1): TX na PE11 (mikroBUS RST), tajmer TIM6 na 2400 Hz
 * postavlja nivo linije po poluperiodama okvira iz common/lib/dali_frame. Slanje ne blokira:
 * dali_send() samo pokrene okvir, a prekid TIM6 ga izvede (traje ~15.8 ms).
 *
 * Prijem (backward frame, RX na PD3) jos nije implementiran.
 * Hardver: DALI 2 click zahtijeva napajanje DALI sabirnice; signal na PE11 se moze mjeriti i bez nje.
 */
#ifndef DALI_H
#define DALI_H

#include <stdint.h>

/* 0 = linija miruje visoko na pinu; 1 = invertovan izlaz (ako click zahtijeva suprotan nivo). */
#define DALI_TX_INVERT 0

void dali_init(void);

/* Salje forward okvir (adresa, naredba). Vraca 1 ako je zapoceto, 0 ako prethodni okvir jos traje. */
int dali_send(uint8_t addr, uint8_t data);

int dali_busy(void);

/* Broadcast "direktna snaga luka": 0 = ugasi, 1..254 = nivo. */
int dali_set_level(uint8_t level);

#endif /* DALI_H */
