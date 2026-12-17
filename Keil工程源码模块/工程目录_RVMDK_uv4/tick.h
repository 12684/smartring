#ifndef __TICK_H
#define __TICK_H

#include "stm32f10x.h"

/* SysTick 1ms time base */
void Tick_Init(void);
uint32_t Tick_Get_ms(void);

#endif
