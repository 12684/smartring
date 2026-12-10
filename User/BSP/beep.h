#ifndef __BEEP_H
#define __BEEP_H

#include "stm32f10x.h"

/* BEEP -> PA8 (schematic MCU_GPIO_A) */
#define BEEP_PORT        GPIOA
#define BEEP_CLK         RCC_APB2Periph_GPIOA
#define BEEP_PIN         GPIO_Pin_8

/* Active level: 1 = high level sounds, 0 = low level sounds */
#define BEEP_ON_LEVEL    1

void BEEP_Init(void);
void BEEP_On(void);
void BEEP_Off(void);
void BEEP_Toggle(void);

#endif
