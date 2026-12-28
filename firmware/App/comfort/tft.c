#include "tft.h"

#include "main.h"

uint16_t tft_id = 0xFFFFu;

#if TFT_ENABLE

/*
 * Spajanje (EasyTFT CN1 -> J2 na Fusion v8 -> pin STM32F407ZG na SiBRAIN kartici):
 *   D0..D7 -> J2 27,28,25,26,23,24,21,22 -> PG0..PG7
 *   WR 32 -> PF15, RD 29 -> PF14, CS 31 -> PF12, RS (D/C) 34 -> PF13, RST 33 -> PF11
 */
#define D_PORT GPIOG /* PG0..PG7 = D0..D7 (nizi bajt porta) */
#define C_PORT GPIOF
#define PIN_RST GPIO_PIN_11
#define PIN_CS GPIO_PIN_12
#define PIN_DC GPIO_PIN_13
#define PIN_RD GPIO_PIN_14
#define PIN_WR GPIO_PIN_15

#define TFT_WIDTH 320u
#define TFT_HEIGHT 240u

/* Orijentacija i redoslijed boja: 0x28 = landscape (MV) + BGR. Ako su crvena i plava zamijenjene, probati 0x20. */
#ifndef TFT_MADCTL
#define TFT_MADCTL 0x28
#endif

/* Kratka pauza izmedju ivica WR signala. ILI9341 trazi ciklus pisanja >= 66 ns; na 150 MHz je jedan NOP ~6,7 ns. */
#define TFT_DELAY() do { __NOP(); __NOP(); __NOP(); __NOP(); } while (0)

static inline void wr8(uint8_t b) {
  D_PORT->BSRR = (0xFFu << 16) | b; /* jedna operacija: nuliraj niz bajt, pa postavi jedinice iz b */
  C_PORT->BSRR = (uint32_t)PIN_WR << 16;
  TFT_DELAY();
  C_PORT->BSRR = PIN_WR; /* displej prihvata podatak na rastucoj ivici WR */
  TFT_DELAY();
}

static void cmd(uint8_t c) {
  C_PORT->BSRR = (uint32_t)PIN_DC << 16;
  wr8(c);
  C_PORT->BSRR = PIN_DC;
}

static void cmd_data(uint8_t c, const uint8_t *d, uint8_t n) {
  cmd(c);
  for (uint8_t i = 0; i < n; i++) {
    wr8(d[i]);
  }
}

#define CMD_DATA(c, ...) do { const uint8_t d_[] = {__VA_ARGS__}; cmd_data((c), d_, sizeof(d_)); } while (0)

static uint8_t rd8(void) {
  C_PORT->BSRR = (uint32_t)PIN_RD << 16;
  for (volatile int i = 0; i < 10; i++) { /* ~150 ns i vise (tRDL) */
  }
  uint8_t v = (uint8_t)(D_PORT->IDR & 0xFFu);
  C_PORT->BSRR = PIN_RD;
  for (volatile int i = 0; i < 6; i++) { /* tRDH */
  }
  return v;
}

static uint16_t read_id(void) {
  cmd(0xD3);
  D_PORT->MODER &= ~0xFFFFu; /* PG0..PG7 kao ulazi */
  (void)rd8();               /* prvi bajt je dummy */
  (void)rd8();               /* 0x00 */
  uint8_t hi = rd8();        /* 0x93 */
  uint8_t lo = rd8();        /* 0x41 */
  D_PORT->MODER = (D_PORT->MODER & ~0xFFFFu) | 0x5555u; /* nazad na izlaze */
  return (uint16_t)((hi << 8) | lo);
}

static void gpio_setup(void) {
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();

  /* Pocetni nivoi prije nego pinovi postanu izlazi: sve kontrolne linije visoke, podaci nula. */
  C_PORT->BSRR = PIN_RST | PIN_CS | PIN_DC | PIN_RD | PIN_WR;
  D_PORT->BSRR = 0xFFu << 16;

  GPIO_InitTypeDef g = {0};
  g.Mode = GPIO_MODE_OUTPUT_PP;
  g.Pull = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_HIGH;
  g.Pin = PIN_RST | PIN_CS | PIN_DC | PIN_RD | PIN_WR;
  HAL_GPIO_Init(C_PORT, &g);
  g.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7;
  HAL_GPIO_Init(D_PORT, &g);
}

static void set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  CMD_DATA(0x2A, (uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1);
  CMD_DATA(0x2B, (uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1);
  cmd(0x2C); /* upis u memoriju */
}

static void fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t rgb565) {
  set_window(x, y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));
  uint8_t hi = (uint8_t)(rgb565 >> 8), lo = (uint8_t)rgb565;
  for (uint32_t n = (uint32_t)w * h; n; n--) {
    wr8(hi);
    wr8(lo);
  }
}

static void panel_init(void) {
  cmd(0x01); /* softverski reset */
  HAL_Delay(5);
  CMD_DATA(0xCB, 0x39, 0x2C, 0x00, 0x34, 0x02);
  CMD_DATA(0xCF, 0x00, 0xC1, 0x30);
  CMD_DATA(0xE8, 0x85, 0x00, 0x78);
  CMD_DATA(0xEA, 0x00, 0x00);
  CMD_DATA(0xED, 0x64, 0x03, 0x12, 0x81);
  CMD_DATA(0xF7, 0x20);
  CMD_DATA(0xC0, 0x23);
  CMD_DATA(0xC1, 0x10);
  CMD_DATA(0xC5, 0x3E, 0x28);
  CMD_DATA(0xC7, 0x86);
  CMD_DATA(0x36, TFT_MADCTL);
  CMD_DATA(0x3A, 0x55); /* 16 bita po pikselu (RGB565) */
  CMD_DATA(0xB1, 0x00, 0x18);
  CMD_DATA(0xB6, 0x08, 0x82, 0x27);
  CMD_DATA(0xF2, 0x00);
  CMD_DATA(0x26, 0x01);
  CMD_DATA(0xE0, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00);
  CMD_DATA(0xE1, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F);
  cmd(0x11); /* izlaz iz sleep moda */
  HAL_Delay(120);
  cmd(0x29); /* ukljuci displej */
  HAL_Delay(20);
}

static void test_pattern(void) {
  static const uint16_t bars[8] = {0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0000, 0xFFE0, 0x07FF, 0xF81F};
  /* crvena, zelena, plava, bijela, crna, zuta, cijan, magenta */
  for (uint16_t i = 0; i < 8; i++) {
    fill_rect((uint16_t)(i * (TFT_WIDTH / 8)), 0, TFT_WIDTH / 8, 210, bars[i]);
  }
  fill_rect(0, 210, TFT_WIDTH, 10, 0xFFFF);
  /* Donji red: 16 polja = bitovi ID-a (bijelo 1, crno 0), prvo najvisi bit. ILI9341: 0x9341. */
  for (uint16_t b = 0; b < 16; b++) {
    uint16_t bit = (uint16_t)((tft_id >> (15 - b)) & 1u);
    fill_rect((uint16_t)(b * (TFT_WIDTH / 16)), 220, TFT_WIDTH / 16, 20, bit ? 0xFFFF : 0x0000);
  }
}

/* Funkcije koje koristi dashboard (common/lib/tft_ui.c). */
void tft_hw_fill(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t rgb565) { fill_rect(x, y, w, h, rgb565); }

void tft_hw_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) { set_window(x0, y0, x1, y1); }

void tft_hw_pixel(uint16_t rgb565) {
  wr8((uint8_t)(rgb565 >> 8));
  wr8((uint8_t)rgb565);
}

static uint32_t t_start;

void tft_init(void) {
  t_start = HAL_GetTick();
  gpio_setup();
  C_PORT->BSRR = PIN_CS << 16; /* CS stalno nisko, displej je jedini uredjaj na sabirnici */
  HAL_Delay(5);
  C_PORT->BSRR = (uint32_t)PIN_RST << 16; /* hardverski reset */
  HAL_Delay(20);
  C_PORT->BSRR = PIN_RST;
  HAL_Delay(150);
  tft_id = read_id();
  panel_init();
  test_pattern();
}

int tft_ready(void) { return tft_id == 0x9341u && HAL_GetTick() - t_start >= TFT_SPLASH_MS; }

void tft_dashboard(const ui_view_t *v) {
  if (tft_id != 0x9341u || HAL_GetTick() - t_start < TFT_SPLASH_MS) {
    return; /* displej nije prepoznat ili jos traje probni uzorak */
  }
  ui_update(v);
}

#else

void tft_init(void) {}

void tft_dashboard(const ui_view_t *v) { (void)v; }

int tft_ready(void) { return 0; }

void tft_hw_fill(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t rgb565) {
  (void)x; (void)y; (void)w; (void)h; (void)rgb565;
}

void tft_hw_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  (void)x0; (void)y0; (void)x1; (void)y1;
}

void tft_hw_pixel(uint16_t rgb565) { (void)rgb565; }

#endif /* TFT_ENABLE */
