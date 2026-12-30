#ifndef DALI_RX_H
#define DALI_RX_H

#include <stdint.h>

/*
 * Dekoder DALI forward okvira (prijemna strana), cista logika bez HAL-a pa se testira na racunaru.
 * Isti kod ide na PIC24FJ64GA702 (cvor sa DALI clickom) i u testove. Format okvira je u dali_frame.h
 * (koji ga i salje): 1 start bit, 8 bita adrese, 8 bita naredbe, Manchester, Te = 417 us.
 *
 * Rad je po ivicama: u prekidu (promjena stanja ili input capture na RX pinu clicka) pozove se
 * dali_rx_edge() sa vremenom ivice u mikrosekundama i novim nivoom pina. Glavna petlja poziva
 * dali_rx_poll(), koja zavrsi okvir kad linija miruje i vrati ga. Vrijeme je 32-bitno i smije se
 * preliti; vazno je samo da oba poziva koriste isti sat.
 *
 * Dekoder mjeri vrijeme izmedju susjednih ivica, pa ne zavisi od tacne faze ni od sporog odstupanja
 * sata predajnika (+-10% ne smeta). Interval oko Te je ivica na granici bita ili usred bita, a oko 2 Te
 * je sljedeci bit bez granicne ivice. Odbacuje: okvir koji ne pocinje start bitom 1, krace ili duze
 * intervale od dozvoljenih, okvire sa manje ili vise od 17 bita (npr. backward frame od 11 bita ili
 * DALI-2 okvir od 25 bita) i okvir poslije kojeg linija nije mirna (visoka).
 *
 * Poziv dali_rx_edge() iz prekida i dali_rx_poll() iz glavne petlje: dok se poll izvrsava, prekid na
 * RX pinu treba biti zabranjen (ili se oba zovu iz istog konteksta).
 */
#define DALI_RX_SHORT_MIN_US 250  /* ispod toga je smetnja */
#define DALI_RX_SHORT_MAX_US 625  /* oko Te (417 us), do 1,5 Te */
#define DALI_RX_LONG_MAX_US 1042  /* oko 2 Te (834 us), do 2,5 Te */
#define DALI_RX_IDLE_US 1500      /* linija mirna toliko = kraj okvira */

typedef struct {
  uint32_t last_us;  /* vrijeme zadnje ivice */
  uint32_t shift;    /* primljeni bitovi, najnoviji na dnu */
  uint32_t frames;   /* ispravni okviri */
  uint32_t errors;   /* odbaceni okviri */
  uint8_t bits;      /* koliko je bita primljeno (sa start bitom) */
  uint8_t level;     /* trenutni nivo linije poslije invertovanja (1 = mirno) */
  uint8_t invert;    /* 1 ako hardver invertuje signal */
  uint8_t active;    /* okvir u toku */
  uint8_t at_mid;    /* zadnja ivica je bila usred bita */
} dali_rx_t;

/* invert = 1 ako je na RX pinu mirna linija niska (optokapler invertuje signal). */
void dali_rx_init(dali_rx_t *rx, int invert);

/* Poziva se na svaku promjenu nivoa RX pina. raw_level je stvarni nivo pina poslije ivice. */
void dali_rx_edge(dali_rx_t *rx, uint32_t t_us, int raw_level);

/*
 * Zavrsava okvir kad linija miruje, pa vraca 1 i popunjava *addr i *data kad je stigao ispravan okvir
 * (jedan po pozivu), a 0 inace.
 */
int dali_rx_poll(dali_rx_t *rx, uint32_t now_us, uint8_t *addr, uint8_t *data);

#endif /* DALI_RX_H */
