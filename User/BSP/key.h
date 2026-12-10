#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

/* KEY1 -> PA0, KEY2 -> PC13 (schematic MCU_GPIO_A) */
#define KEY1_PORT   GPIOA
#define KEY1_CLK    RCC_APB2Periph_GPIOA
#define KEY1_PIN    GPIO_Pin_0
#define KEY2_PORT   GPIOC
#define KEY2_CLK    RCC_APB2Periph_GPIOC
#define KEY2_PIN    GPIO_Pin_13

/* Pressed level: 0 = pressed to GND, 1 = pressed to VCC */
#define KEY_PRESSED_LEVEL   0

#define KEY_NONE    0
#define KEY1_DOWN   1
#define KEY2_DOWN   2

void KEY_Init(void);
uint8_t KEY_Scan(void);

#endif
