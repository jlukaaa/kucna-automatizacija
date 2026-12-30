#ifndef SECURITY_HW_TEST_H
#define SECURITY_HW_TEST_H
#include "stm32f4xx_hal.h"

/* Logger accepts a NUL-terminated line and must copy it before returning.
 * Call after CubeMX GPIO and I2C initialization, from the main loop only. */
void SecurityTest_Init(I2C_HandleTypeDef *i2c, void (*log)(const char *));
void SecurityTest_Task(uint32_t now);
/* Call on received 'n': probe, read raw NDEF, release bus. Remove phone first. */
void SecurityTest_NFC(void);
#endif
