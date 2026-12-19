#include "fan.h"

#include "main.h"
#include "pwm_util.h"

#define FAN_PORT GPIOD
#define FAN_PIN GPIO_PIN_12
#define FAN_PWM_HZ 25000u /* standardna frekvencija za 4-pinske PC ventilatore */

static uint32_t period_ticks; /* ARR + 1 */

void fan_init(void) {
  /* TIM4 je na APB1; kad je APB1 djelitelj razlicit od 1, taktu tajmera je dvostruka frekvencija */
  uint32_t clk = HAL_RCC_GetPCLK1Freq();
  if ((RCC->CFGR & RCC_CFGR_PPRE1) != RCC_CFGR_PPRE1_DIV1) {
    clk *= 2;
  }
  period_ticks = (clk + FAN_PWM_HZ / 2) / FAN_PWM_HZ;
  if (period_ticks > 0x10000u) {
    period_ticks = 0x10000u; /* ARR je 16-bitni */
  }

  RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
  (void)RCC->APB1ENR; /* kratko kasnjenje poslije omogucavanja takta */
  TIM4->CR1 = 0;
  TIM4->PSC = 0;
  TIM4->ARR = period_ticks - 1;
  TIM4->CCR1 = 0;
  TIM4->CCMR1 = TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1PE; /* PWM mod 1, preload */
  TIM4->CCER = TIM_CCER_CC1E;
  TIM4->CR1 = TIM_CR1_ARPE;
  TIM4->EGR = TIM_EGR_UG;
  TIM4->CR1 |= TIM_CR1_CEN;

  /* Pin se prebacuje na tajmer tek poslije podesavanja (duty 0), da izlaz ne zaskoci. */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  GPIO_InitTypeDef g = {0};
  g.Pin = FAN_PIN;
  g.Mode = GPIO_MODE_AF_PP;
  g.Pull = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  g.Alternate = GPIO_AF2_TIM4;
  HAL_GPIO_Init(FAN_PORT, &g);
}

void fan_set_percent(uint8_t pct) {
  TIM4->CCR1 = pwm_duty_ticks(pct, period_ticks);
}
