/*
 * Probni drajver za EasyTFT (MIKROE-1142, ILI9341, 8-bitni 8080 interfejs) spojen zicama na DISCON
 * konektor (J2) Fusion v8 ploce. Podaci i kontrolne linije su obicni GPIO pinovi (bit-banging).
 * Ukljucuje se sa TFT_ENABLE 1; dok je 0, modul ne dira pinove.
 */
#ifndef TFT_H
#define TFT_H

#include <stdint.h>

#include "tft_ui.h"

#ifndef TFT_ENABLE
#define TFT_ENABLE 0
#endif

/* Koliko dugo ostaje probni uzorak (trake boja i ID) prije nego se pokaze dashboard. */
#ifndef TFT_SPLASH_MS
#define TFT_SPLASH_MS 3000u
#endif

/* ID ocitan komandom 0xD3 (ILI9341 vraca 0x9341); 0xFFFF dok init nije pozvan. */
extern uint16_t tft_id;

/* Inicijalizacija displeja i probni uzorak (8 traka boja, dolje 16 bita ID-a). Blokira oko pola sekunde. */
void tft_init(void);

/* Poziva se iz glavne petlje: nakon TFT_SPLASH_MS crta dashboard (common/lib/tft_ui.c) i osvjezava ga. */
void tft_dashboard(const ui_view_t *v);

/* 1 kad je displej prepoznat (ID 0x9341) i probni uzorak je gotov. */
int tft_ready(void);

#endif /* TFT_H */
