/* tick.c - SysTick 1ms time base
 * The ISR only increments the counter and calls the two 500ms schedulers.
 */
#include "stm32f10x.h"
#include "tick.h"
#include "beep.h"
#include "rgb.h"

static volatile uint32_t s_tick_ms = 0;

void Tick_Init(void)
{
    /* SystemCoreClock/1000 = 1ms. SysTick interrupt enabled automatically. */
    if (SysTick_Config(SystemCoreClock / 1000))
    {
        while (1);
    }
}

uint32_t Tick_Get_ms(void)
{
    return s_tick_ms;
}

void SysTick_Handler(void)
{
    s_tick_ms++;

    RGB_Tick();       /* 500ms per color while LED is on */
    BEEP_Tick();      /* 500ms on / 500ms off while buzzer is running */
}
