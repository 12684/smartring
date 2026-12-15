#ifndef __BEEP_H
#define __BEEP_H

#include "stm32f10x.h"

/* BEEP -> PA8 */
#define BEEP_PORT        GPIOA
#define BEEP_CLK         RCC_APB2Periph_GPIOA
#define BEEP_PIN         GPIO_Pin_8

/* Active level: 1 = high level sounds, 0 = low level sounds */
#define BEEP_ON_LEVEL    1

/* Precise period driven by SysTick, not by software delay */
#define BEEP_TOGGLE_MS   500

void BEEP_Init(void);
void BEEP_On(void);
void BEEP_Off(void);
void BEEP_Toggle(void);

void BEEP_Start(void);   /* command 3: start 500ms on/off beep */
void BEEP_Stop(void);    /* command 4 / 0: silence */
void BEEP_Tick(void);    /* called once per millisecond from SysTick_Handler */

#endif
