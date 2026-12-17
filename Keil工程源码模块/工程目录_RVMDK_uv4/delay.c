#include "delay.h"

/* STM32F103:SysTick ?? 24 ??????,??? HCLK */
void Delay_Init(void) {
  SysTick->CTRL = 0;
  SysTick->LOAD = 0x00FFFFFF;
  SysTick->VAL  = 0;
  SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
}

void Delay_us(uint32_t us) {
  uint32_t ticks = us * (SystemCoreClock / 1000000UL);
  uint32_t start = SysTick->VAL;

  while (((start - SysTick->VAL) & 0x00FFFFFF) < ticks) {
    /* ?? */
  }
}

void Delay_ms(uint32_t ms) {
  while (ms--) {
    Delay_us(1000);
  }
}