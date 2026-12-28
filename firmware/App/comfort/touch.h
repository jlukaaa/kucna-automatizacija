/*
 * Otporni touch EasyTFT-a (CN3: XR, YU, XL, YD) spojen na analogne pinove, ADC3 (registri, bez CubeMX-a):
 *   XR (X+) -> PF5 (ADC3_IN15)   XL (X-) -> PF6 (ADC3_IN4)
 *   YU (Y+) -> PF4 (ADC3_IN14)   YD (Y-) -> PA0 (ADC3_IN0)
 * Ukljucuje se sa TOUCH_ENABLE 1 (traži TFT_ENABLE 1). Pri startu, poslije probnog uzorka, trazi
 * kalibraciju sa pet dodira (cetiri ugla i sredina), pa kratku provjeru (crtanje po ekranu; dodir na OK izlazi), pa pokaze dashboard.
 * Kalibracija se drzi samo u RAM-u, pa se ponavlja poslije svakog resetovanja.
 */
#ifndef TOUCH_H
#define TOUCH_H

#include <stdint.h>

#include "tft.h"

#ifndef TOUCH_ENABLE
#define TOUCH_ENABLE 0
#endif

#if TOUCH_ENABLE && !TFT_ENABLE
#error "TOUCH_ENABLE trazi TFT_ENABLE 1"
#endif

void touch_init(void);

/* Poziva se iz glavne petlje (ima vlastito ogranicenje brzine). */
void touch_process(uint32_t now_ms);

/* 1 dok traje kalibracija ili provjera: dashboard tada ne crta. */
int touch_busy(void);

/* 1 ako je ekran trenutno dodirnut; x i y su u pikselima (samo poslije uspjesne kalibracije). */
int touch_get(uint16_t *x, uint16_t *y);

#endif /* TOUCH_H */
