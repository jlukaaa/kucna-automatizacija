#include "strip.h"

#include "main.h"
#include "pwm_util.h"

static uint8_t on;
static uint8_t pct = 100; /* zadnja zadana sjajnost (1..100) */
static uint8_t pub;

static void apply(void) {
  uint32_t period_ticks = TIM4->ARR + 1u; /* ARR je podesen u fan_init() */
  TIM4->CCR2 = pwm_duty_ticks(on ? pct : 0, period_ticks);
  pub = 1;
}

void strip_init(void) {
  /* TIM4 vec radi (fan_init); ovdje se samo dodaje kanal 2, a kanal 1 ostaje kakav je. */
  TIM4->CCR2 = 0;
  TIM4->CCMR1 |= TIM_CCMR1_OC2M_1 | TIM_CCMR1_OC2M_2 | TIM_CCMR1_OC2PE; /* PWM mod 1, preload */
  TIM4->CCER |= TIM_CCER_CC2E;

  /* Pin se prebacuje na tajmer tek poslije podesavanja (duty 0), da izlaz ne zaskoci. */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  GPIO_InitTypeDef g = {0};
  g.Pin = STRIP_PIN;
  g.Mode = GPIO_MODE_AF_PP;
  g.Pull = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  g.Alternate = GPIO_AF2_TIM4;
  HAL_GPIO_Init(STRIP_PORT, &g);
}

void strip_set_on(int v) {
  on = v ? 1u : 0u;
  apply();
}

void strip_set_percent(uint8_t v) {
  if (v > 100u) {
    v = 100u;
  }
  on = (v > 0);
  if (v > 0) {
    pct = v;
  }
  apply();
}

void strip_set_brightness_text(const uint8_t *text, uint16_t len) {
  uint8_t v;
  if (!parse_percent(text, len, &v)) {
    return; /* nije broj: ignorisi */
  }
  on = (v > 0);
  if (v > 0) {
    pct = v;
  }
  apply();
}

int strip_on(void) {
  return on;
}

uint8_t strip_percent(void) {
  return on ? pct : 0;
}

int strip_pub_pending(void) {
  return pub;
}

void strip_pub_done(void) {
  pub = 0;
}

void strip_pub_all(void) {
  pub = 1;
}
