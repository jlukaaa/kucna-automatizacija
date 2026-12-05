/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "lwip.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include "lan8742.h"
#include "lwip/apps/mqtt.h"
#include "sensor_math.h"
#include <string.h>
#include <stdio.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

/* USER CODE BEGIN PV */
extern ETH_HandleTypeDef heth;
extern lan8742_Object_t LAN8742;
extern struct netif gnetif;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
extern struct netif gnetif;
static mqtt_client_t *mq;
static volatile uint8_t mq_up = 0;
static char mq_topic[64];
static uint32_t mq_t_pub = 0, mq_t_try = 0;

#define CFG_SW  "{\"name\":\"Svjetlo\",\"uniq_id\":\"stm32_led\",\"cmd_t\":\"komfor/led/set\"," \
                "\"stat_t\":\"komfor/led/state\",\"avty_t\":\"komfor/status\"," \
                "\"dev\":{\"ids\":[\"stm32_komfor\"],\"name\":\"STM32 gateway\",\"mf\":\"MikroE\"}}"
#define CFG_UP  "{\"name\":\"Uptime\",\"uniq_id\":\"stm32_uptime\",\"stat_t\":\"komfor/uptime\"," \
                "\"unit_of_meas\":\"s\",\"avty_t\":\"komfor/status\"," \
                "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

#define CFG_TEMP "{\"name\":\"Temperatura\",\"uniq_id\":\"komfor_temp_chip\",\"stat_t\":\"komfor/temperature\"," \
                 "\"unit_of_meas\":\"°C\",\"dev_cla\":\"temperature\",\"avty_t\":\"komfor/status\"," \
                 "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

#define CFG_BTN1 "{\"name\":\"Taster 1\",\"uniq_id\":\"komfor_btn1\",\"stat_t\":\"komfor/button1\"," \
                   "\"avty_t\":\"komfor/status\"," \
                   "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

#define CFG_BTN2 "{\"name\":\"Taster 2\",\"uniq_id\":\"komfor_btn2\",\"stat_t\":\"komfor/button2\"," \
                   "\"avty_t\":\"komfor/status\"," \
                   "\"dev\":{\"ids\":[\"stm32_komfor\"]}}"

/*
 * ADC1: interni temperaturni senzor. VREF+ na kartici dolazi preko R24 sa mreze VREF
 * (nije 3.3 V), pa se stvarni VREF+ svaki put mjeri preko internog referenta VREFINT.
 */
static uint16_t adc_read_channel(uint32_t channel) {
  ADC_ChannelConfTypeDef c = {0};
  c.Channel = channel;
  c.Rank = 1;
  c.SamplingTime = ADC_SAMPLETIME_480CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &c) != HAL_OK) {
    return 0;
  }
  uint16_t raw = 0;
  HAL_ADC_Start(&hadc1);
  if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
    raw = (uint16_t)HAL_ADC_GetValue(&hadc1);
  }
  HAL_ADC_Stop(&hadc1);
  return raw;
}

static int adc_temp_read(int32_t *mC, uint32_t *vref_mv) {
  uint16_t raw_ref = adc_read_channel(ADC_CHANNEL_VREFINT);
  uint16_t raw_t = adc_read_channel(ADC_CHANNEL_TEMPSENSOR);
  *vref_mv = sm_vref_mv_from_vrefint(raw_ref);
  if (*vref_mv == 0 || raw_t == 0) {
    return 0;
  }
  *mC = sm_temp_mC_from_adc(raw_t, *vref_mv);
  return 1;
}

static uint8_t mq_stage = 0;
static uint32_t mq_t_stage = 0;

static void mq_pub(const char *t, const char *p, uint8_t retain) {
  if (mq_up) mqtt_publish(mq, t, p, strlen(p), 0, retain, NULL, NULL);
}
static void mq_in_pub(void *arg, const char *topic, u32_t tot_len) {
  strncpy(mq_topic, topic, sizeof(mq_topic) - 1);
  mq_topic[sizeof(mq_topic) - 1] = 0;
}
static void mq_in_data(void *arg, const u8_t *data, u16_t len, u8_t flags) {
  if (strcmp(mq_topic, "komfor/led/set") == 0 && len >= 2) {
    int on = (data[0] == 'O' && data[1] == 'N');
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_0, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
    mq_pub("komfor/led/state", on ? "ON" : "OFF", 1);
  }
}
static void mq_sub_cb(void *arg, err_t err) {}
static void mq_conn_cb(mqtt_client_t *c, void *arg, mqtt_connection_status_t st) {
  if (st == MQTT_CONNECT_ACCEPTED) {
    mq_up = 1;
    mqtt_set_inpub_callback(c, mq_in_pub, mq_in_data, NULL);
    mqtt_subscribe(c, "komfor/led/set", 0, mq_sub_cb, NULL);
    mq_pub("komfor/status", "online", 1);
    mq_stage = 1;
    mq_t_stage = HAL_GetTick();
  } else {
    mq_up = 0;
  }
}
/* Tasteri BTN1/BTN2 (PB0/PB1, pull-up): pritisnut = pin na 0. Debounce 30 ms. */
static uint8_t btn_raw[2], btn_state[2], btn_pending = 0;
static uint32_t btn_t[2];

static void mq_process(void) {
  uint32_t now = HAL_GetTick();
  if (!mq_up) {
    if (mq == NULL) mq = mqtt_client_new();
    if (mq && netif_is_up(&gnetif) && now - mq_t_try >= 3000) {
      mq_t_try = now;
      ip_addr_t broker;
      IP_ADDR4(&broker, 192, 168, 50, 1);
      struct mqtt_connect_client_info_t ci;
      memset(&ci, 0, sizeof(ci));
      ci.client_id = "stm32-komfor";
      ci.keep_alive = 30;
      ci.will_topic = "komfor/status";
      ci.will_msg = "offline";
      ci.will_retain = 1;
      mqtt_client_connect(mq, &broker, 1883, mq_conn_cb, NULL, &ci);
    }
    return;
  }
  if (!mqtt_client_is_connected(mq)) { mq_up = 0; return; }

  if (mq_stage && now - mq_t_stage >= 300) {
    mq_t_stage = now;
    if (mq_stage == 1) {
      mq_pub("homeassistant/switch/stm32_led/config", CFG_SW, 1);
      mq_stage = 2;
    } else if (mq_stage == 2) {
      mq_pub("homeassistant/sensor/stm32_uptime/config", CFG_UP, 1);
      mq_stage = 3;
    } else if (mq_stage == 3) {
      mq_pub("homeassistant/sensor/komfor_temp_chip/config", CFG_TEMP, 1);
      mq_stage = 4;
    } else if (mq_stage == 4) {
      mq_pub("homeassistant/binary_sensor/komfor_btn1/config", CFG_BTN1, 1);
      mq_stage = 5;
    } else if (mq_stage == 5) {
      mq_pub("homeassistant/binary_sensor/komfor_btn2/config", CFG_BTN2, 1);
      mq_stage = 6;
    } else {
      mq_pub("komfor/led/state",
             HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_0) ? "ON" : "OFF", 1);
      btn_pending = 3;
      mq_stage = 0;
    }
    return;
  }
  {
    static const uint16_t btn_pin[2] = {BTN1_Pin, BTN2_Pin};
    for (int i = 0; i < 2; i++) {
      uint8_t pr = (HAL_GPIO_ReadPin(GPIOB, btn_pin[i]) == GPIO_PIN_RESET);
      if (pr != btn_raw[i]) {
        btn_raw[i] = pr;
        btn_t[i] = now;
      } else if (pr != btn_state[i] && now - btn_t[i] >= 30) {
        btn_state[i] = pr;
        btn_pending |= (uint8_t)(1u << i);
      }
    }
    for (int i = 0; i < 2; i++) {
      if (btn_pending & (1u << i)) {
        char t[] = "komfor/button1";
        t[13] = (char)('1' + i);
        mq_pub(t, btn_state[i] ? "ON" : "OFF", 1);
        btn_pending &= (uint8_t)~(1u << i);
        break; /* jedna objava po prolazu */
      }
    }
  }

  if (now - mq_t_pub >= 5000) {
    mq_t_pub = now;
    char b[16];
    snprintf(b, sizeof(b), "%lu", (unsigned long)(now / 1000));
    mq_pub("komfor/uptime", b, 0);
    int32_t t_mC;
    uint32_t vref_mv;
    if (adc_temp_read(&t_mC, &vref_mv)) {
      sm_format_milli(b, sizeof(b), t_mC);
      mq_pub("komfor/temperature", b, 0);
      snprintf(b, sizeof(b), "%lu", (unsigned long)vref_mv);
      mq_pub("komfor/vref_mv", b, 0);
    }
  }
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_LWIP_Init();
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */
  HAL_Delay(300);                 /* PHY treba vremena nakon dolaska sata */
LAN8742.Is_Initialized = 0;     /* natjeraj drajver da ponovo traži PHY */
LAN8742_Init(&LAN8742);
  netif_set_link_down(&gnetif);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    MX_LWIP_Process();
    mq_process();

    static uint32_t t_chk = 0;
    if (HAL_GetTick() - t_chk >= 500) {
      t_chk = HAL_GetTick();
      int32_t ls = LAN8742_GetLinkState(&LAN8742);
      if (ls >= 2 && ls <= 5) {
        uint32_t speed  = (ls == 2 || ls == 3) ? ETH_SPEED_100M : ETH_SPEED_10M;
        uint32_t duplex = (ls == 2 || ls == 4) ? ETH_FULLDUPLEX_MODE : ETH_HALFDUPLEX_MODE;
        ETH_MACConfigTypeDef cfg;
        HAL_ETH_GetMACConfig(&heth, &cfg);
        if (cfg.Speed != speed || cfg.DuplexMode != duplex) {
          HAL_ETH_Stop_IT(&heth);
          cfg.Speed = speed;
          cfg.DuplexMode = duplex;
          HAL_ETH_SetMACConfig(&heth, &cfg);
          HAL_ETH_Start_IT(&heth);
        }
      }
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 192;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
  HAL_RCC_MCOConfig(RCC_MCO1, RCC_MCO1SOURCE_PLLCLK, RCC_MCODIV_3);
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_TEMPSENSOR;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_480CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_0, GPIO_PIN_RESET);

  /*Configure GPIO pins : BTN1_Pin BTN2_Pin */
  GPIO_InitStruct.Pin = BTN1_Pin|BTN2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : PA8 */
  GPIO_InitStruct.Pin = GPIO_PIN_8;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = GPIO_AF0_MCO;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : PE0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
