#ifndef SECURITY_TEST_CONFIG_H
#define SECURITY_TEST_CONFIG_H
#include "stm32f4xx_hal.h"

/* REVIEW against the repository docs/pinout.md and actual wiring.
 * These defaults match the earlier standalone test, not verified repo pins.
 * Never enable conflicting pins in the production firmware.
 */
#define SECURITY_MOTION_EN_PORT GPIOE
#define SECURITY_MOTION_EN_PIN GPIO_PIN_13
#define SECURITY_MOTION_OUT_PORT GPIOD
#define SECURITY_MOTION_OUT_PIN GPIO_PIN_2
#define SECURITY_MOTION_ACTIVE_HIGH true

#define SECURITY_KEYPAD_PORT GPIOG
#define SECURITY_ROWS {GPIO_PIN_4,GPIO_PIN_5,GPIO_PIN_6,GPIO_PIN_7}
#define SECURITY_COLS {GPIO_PIN_0,GPIO_PIN_1,GPIO_PIN_2,GPIO_PIN_3}

#define SECURITY_NFC_DIS_PORT GPIOE
#define SECURITY_NFC_DIS_PIN GPIO_PIN_12
#define SECURITY_NFC_SCL_PORT GPIOB
#define SECURITY_NFC_SCL_PIN GPIO_PIN_8
#define SECURITY_NFC_SDA_PORT GPIOB
#define SECURITY_NFC_SDA_PIN GPIO_PIN_9
#define SECURITY_NFC_I2C_AF GPIO_AF4_I2C1
#endif
