#ifndef __KEY_H
#define __KEY_H

#include "stm32f10x.h"

/* KEY1 -> PA0 (EXTI Line0), KEY2 -> PC13 (EXTI Line13)
 * EXTI is accessed by registers; stm32f10x_exti.c is not required.
 */
#define KEY1_PORT       GPIOA
#define KEY1_CLK        RCC_APB2Periph_GPIOA
#define KEY1_PIN        GPIO_Pin_0
#define KEY1_EXTI_MASK  ((uint32_t)0x00000001)

#define KEY2_PORT       GPIOC
#define KEY2_CLK        RCC_APB2Periph_GPIOC
#define KEY2_PIN        GPIO_Pin_13
#define KEY2_EXTI_MASK  ((uint32_t)0x00002000)

/* Key connects to GND with internal pull-up: falling edge = press */
#define KEY_PRESSED_LEVEL   0
#define KEY_DEBOUNCE_MS     20

#define KEY_NONE    0
#define KEY1_DOWN   1
#define KEY2_DOWN   2

void KEY_Init(void);
uint8_t KEY_GetEvent(void);

#endif
