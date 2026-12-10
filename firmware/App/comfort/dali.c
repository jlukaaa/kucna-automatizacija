#include "dali.h"

#include "dali_frame.h"
#include "main.h"

#define DALI_TX_PORT GPIOE
#define DALI_TX_PIN GPIO_PIN_11
#define HALF_BIT_RATE_HZ 2400 /* 1200 bps * 2 poluperiode */

static uint8_t levels[DALI_HALF_BITS];
static volatile uint8_t idx;
static volatile uint8_t busy;

static inline void tx_level(uint8_t level) {
  level ^= DALI_TX_INVERT;
  DALI_TX_PORT->BSRR = level ? (uint32_t)DALI_TX_PIN : ((uint32_t)DALI_TX_PIN << 16);
}

void dali_init(void) {
  __HAL_RCC_GPIOE_CLK_ENABLE();
  tx_level(1); /* prvo nivo, pa izlaz: linija ne smije kratko skociti */
  GPIO_InitTypeDef g = {0};
  g.Pin = DALI_TX_PIN;
  g.Mode = GPIO_MODE_OUTPUT_PP;
  g.Pull = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DALI_TX_PORT, &g);

  /* TIM6 je na APB1; kad je APB1 djelitelj razlicit od 1, taktu tajmera je dvostruka frekvencija */
  uint32_t clk = HAL_RCC_GetPCLK1Freq();
  if ((RCC->CFGR & RCC_CFGR_PPRE1) != RCC_CFGR_PPRE1_DIV1) {
    clk *= 2;
  }
  RCC->APB1ENR |= RCC_APB1ENR_TIM6EN;
  (void)RCC->APB1ENR; /* kratko kasnjenje poslije omogucavanja takta */
  TIM6->CR1 = 0;
  TIM6->PSC = 0;
  TIM6->ARR = (clk + HALF_BIT_RATE_HZ / 2) / HALF_BIT_RATE_HZ - 1;
  TIM6->DIER = TIM_DIER_UIE;
  HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
}

int dali_busy(void) { return busy; }

int dali_send(uint8_t addr, uint8_t data) {
  if (busy) {
    return 0;
  }
  dali_encode_forward(addr, data, levels);
  idx = 1;
  busy = 1;
  TIM6->CNT = 0;
  TIM6->SR = 0;
  tx_level(levels[0]); /* prva poluperioda odmah, ostale iz prekida */
  TIM6->CR1 = TIM_CR1_CEN;
  return 1;
}

int dali_set_level(uint8_t level) { return dali_send(DALI_ADDR_BROADCAST_DAPC, level); }

void TIM6_DAC_IRQHandler(void) {
  if (TIM6->SR & TIM_SR_UIF) {
    TIM6->SR = 0;
    if (idx < DALI_HALF_BITS) {
      tx_level(levels[idx++]);
    } else {
      TIM6->CR1 = 0;
      tx_level(1); /* mirna linija */
      busy = 0;
    }
  }
}
