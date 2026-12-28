#include "touch.h"

#include "main.h"
#include "touch_cal.h"
#include "touch_flow.h"

#if TOUCH_ENABLE

enum { XP, XM, YP, YM };

typedef struct {
  GPIO_TypeDef *port;
  uint8_t pin;
  uint8_t adc_ch;
} tpin_t;

/* XP = XR, XM = XL, YP = YU, YM = YD; svi su kanali ADC3. */
static const tpin_t pins[4] = {
    {GPIOF, 5, 15},
    {GPIOF, 6, 4},
    {GPIOF, 4, 14},
    {GPIOA, 0, 0},
};

#define TP_MODE_IN 0u
#define TP_MODE_OUT 1u
#define TP_MODE_ANALOG 3u

static void pin_mode(const tpin_t *p, uint32_t mode) {
  uint32_t m = p->port->MODER;
  m &= ~(3u << (2u * p->pin));
  m |= mode << (2u * p->pin);
  p->port->MODER = m;
}

static void pin_out(const tpin_t *p, int level) {
  p->port->BSRR = level ? (1u << p->pin) : (1u << (p->pin + 16u)); /* nivo prije prebacivanja u izlaz */
  pin_mode(p, TP_MODE_OUT);
}

static void pin_pull(const tpin_t *p, uint32_t pull) {
  uint32_t m = p->port->PUPDR;
  m &= ~(3u << (2u * p->pin));
  m |= pull << (2u * p->pin);
  p->port->PUPDR = m;
}

static void pin_in(const tpin_t *p) {
  pin_pull(p, 0);
  pin_mode(p, TP_MODE_IN);
}

static void pin_in_pullup(const tpin_t *p) {
  pin_pull(p, 1);
  pin_mode(p, TP_MODE_IN);
}

static int pin_read(const tpin_t *p) { return (int)((p->port->IDR >> p->pin) & 1u); }

static void pin_analog(const tpin_t *p) { pin_mode(p, TP_MODE_ANALOG); }

static void delay_us(uint32_t us) {
  uint32_t start = DWT->CYCCNT;
  uint32_t n = us * (SystemCoreClock / 1000000u);
  while ((DWT->CYCCNT - start) < n) {
  }
}

static uint16_t adc3_read(uint8_t ch) {
  ADC3->SQR3 = ch;
  ADC3->SR = 0;
  ADC3->CR2 |= ADC_CR2_SWSTART;
  uint32_t t = 100000u;
  while (!(ADC3->SR & ADC_SR_EOC) && --t) {
  }
  return (uint16_t)ADC3->DR;
}

/* Pocetna procjena raspona ose (u ADC koracima) dok se ne izmjeri; prava vrijednost se uci iz ocitanja. */
#define TOUCH_SPAN_GUESS 6000
static touch_axis_t axis_x, axis_y;

#define SAMPLES 5u

static uint16_t sample_median(const tpin_t *p) {
  uint16_t v[SAMPLES];
  for (unsigned i = 0; i < SAMPLES; i++) {
    v[i] = adc3_read(p->adc_ch);
  }
  return touch_median(v, SAMPLES);
}

static void release_all(void) {
  for (int i = 0; i < 4; i++) {
    pin_in(&pins[i]);
  }
}

/*
 * Vraca pritisak za dijagnostiku (najmanje 1) ako je ekran dodirnut, a 0 ako nije; kad ima dodira,
 * upisuje i sirove X i Y.
 *
 * Dodir se prepoznaje digitalno, nezavisno od mjesta dodira: X- je na masi, a Y+ ima interni pull-up.
 * Dodirom se slojevi spoje, pa Y+ padne na nisko; bez dodira ostaje visoko. (Mjerenje pritiska iz ADC-a
 * zavisi od polozaja dodira i u pojedinim uglovima panela daje skoro nulu, pa se ne koristi za odluku.)
 */
uint16_t touch_hw_read(touch_pt_t *raw) {
  release_all();
  pin_out(&pins[XM], 0);
  pin_in_pullup(&pins[YP]);
  delay_us(200); /* pull-up od oko 40 kOhm puni kapacitet panela */
  int touched = (pin_read(&pins[YP]) == 0);
  if (!touched) {
    release_all();
    return 0;
  }

  /* Pritisak (samo za prikaz): X+ na masu, Y- na napajanje, X- i Y+ mjere. */
  release_all();
  pin_out(&pins[XP], 0);
  pin_out(&pins[YM], 1);
  pin_analog(&pins[XM]);
  pin_analog(&pins[YP]);
  delay_us(30);
  uint16_t z1 = sample_median(&pins[XM]);
  uint16_t z2 = sample_median(&pins[YP]);
  uint16_t z = touch_pressure(z1, z2);

  /*
   * X: napon preko X ploce, mjeri se na Y+; Y: napon preko Y ploce, mjeri se na X-. Svaka osa dvaput, sa
   * obrnutim polaritetom ploce (vidi touch_axis_merge: VREF+ je 2,05 V, a ploca se napaja sa 3,3 V).
   */
  release_all();
  pin_out(&pins[XP], 1);
  pin_out(&pins[XM], 0);
  pin_analog(&pins[YP]);
  delay_us(30);
  uint16_t xn = sample_median(&pins[YP]);
  release_all();
  pin_out(&pins[XP], 0);
  pin_out(&pins[XM], 1);
  pin_analog(&pins[YP]);
  delay_us(30);
  uint16_t xr = sample_median(&pins[YP]);

  release_all();
  pin_out(&pins[YP], 1);
  pin_out(&pins[YM], 0);
  pin_analog(&pins[XM]);
  delay_us(30);
  uint16_t yn = sample_median(&pins[XM]);
  release_all();
  pin_out(&pins[YP], 0);
  pin_out(&pins[YM], 1);
  pin_analog(&pins[XM]);
  delay_us(30);
  uint16_t yr = sample_median(&pins[XM]);

  raw->x = touch_axis_merge(&axis_x, xn, xr);
  raw->y = touch_axis_merge(&axis_y, yn, yr);

  release_all();
  return z ? z : 1u;
}

void touch_init(void) {
  touch_flow_init();
  touch_axis_init(&axis_x, TOUCH_SPAN_GUESS);
  touch_axis_init(&axis_y, TOUCH_SPAN_GUESS);
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_ADC3_CLK_ENABLE();
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  release_all(); /* svi pinovi kao ulazi bez pull-up/down */

  ADC3->CR1 = 0;                       /* 12 bita */
  ADC3->SMPR1 = (4u << 12) | (4u << 15); /* kanali 14 i 15: 84 ciklusa (panel ima veliku impedansu) */
  ADC3->SMPR2 = (4u << 0) | (4u << 12);  /* kanali 0 i 4 */
  ADC3->SQR1 = 0;                      /* jedna konverzija */
  ADC3->CR2 = ADC_CR2_ADON;
}

void touch_process(uint32_t now) { touch_flow_process(now, tft_ready()); }

int touch_busy(void) { return touch_flow_busy(); }

int touch_get(uint16_t *x, uint16_t *y) { return touch_flow_get(x, y); }

#else /* !TOUCH_ENABLE */

void touch_init(void) {}
void touch_process(uint32_t now_ms) { (void)now_ms; }
int touch_busy(void) { return 0; }
int touch_get(uint16_t *x, uint16_t *y) {
  (void)x;
  (void)y;
  return 0;
}

/* touch_flow.c se uvijek prevodi, pa mu treba ocitavanje; bez touch-a nikad nema dodira. */
uint16_t touch_hw_read(touch_pt_t *raw) {
  (void)raw;
  return 0;
}

#endif
