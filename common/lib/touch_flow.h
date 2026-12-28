#ifndef TOUCH_FLOW_H
#define TOUCH_FLOW_H

#include <stdint.h>

#include "touch_cal.h"

/*
 * Tok dodira bez HAL-a: kalibracija sa pet tacaka, provjera crtanjem, pa rad. Crta preko tft_hw_* i ui_text
 * (tft_ui.h), a ocitavanja dobija od platforme (touch_hw_read), pa se cijeli tok testira na racunaru
 * (tests/c/test_touch_flow.c) sa lazim panelom i lazim displejem.
 */

/* Platforma: vraca pritisak (0 = nema dodira), a kad ima dodira upisuje sirove X i Y. */
uint16_t touch_hw_read(touch_pt_t *raw);

void touch_flow_init(void);

/* Poziva se iz glavne petlje; tft_ok je 1 kad je displej spreman za crtanje. */
void touch_flow_process(uint32_t now_ms, int tft_ok);

/* 1 dok traje kalibracija ili provjera (dashboard tada ne crta). */
int touch_flow_busy(void);

/* 1 ako je ekran trenutno dodirnut (poslije kalibracije); x i y su u pikselima. */
int touch_flow_get(uint16_t *x, uint16_t *y);

/* Za testove. */
int touch_flow_target(unsigned i, int32_t *x, int32_t *y);
int touch_flow_calibrated(void);
int touch_flow_verifying(void);

#endif /* TOUCH_FLOW_H */
