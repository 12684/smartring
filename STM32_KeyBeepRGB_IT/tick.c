/* 1ms time base - SysTick interrupt
 * Provides millisecond counter for key debounce and RGB color cycle.
 */
#include "stm32f10x.h"

/* Called from SysTick ISR; implemented in rgb.c */
extern void RGB_Tick(void);

static volatile uint32_t s_tick_ms = 0;

void Tick_Init(void);
uint32_t Tick_Get_ms(void);
void SysTick_Handler(void);

void Tick_Init(void)
{
    /* SystemCoreClock/1000 ticks = 1ms; enables SysTick interrupt automatically */
    if (SysTick_Config(SystemCoreClock / 1000))
    {
        while (1);                    /* SysTick configuration failed */
    }
}

uint32_t Tick_Get_ms(void)
{
    return s_tick_ms;
}

void SysTick_Handler(void)
{
    s_tick_ms++;
    RGB_Tick();                       /* auto-cycle seven colors while LED is on */
}
