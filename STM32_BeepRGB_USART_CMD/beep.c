/* beep.c - PA8 buzzer driver with SysTick-based 500ms toggle */
#include "stm32f10x.h"
#include "beep.h"
#include "tick.h"

static uint8_t  beep_status = 0;      /* 0 = off, 1 = on */
static uint8_t  beep_run    = 0;      /* 1 = 500ms auto toggle enabled */
static uint32_t next_toggle = 0;      /* next 500ms deadline (absolute ms) */

void BEEP_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(BEEP_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = BEEP_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_PORT, &GPIO_InitStructure);

    BEEP_Off();
}

void BEEP_On(void)
{
#if BEEP_ON_LEVEL
    GPIO_SetBits(BEEP_PORT, BEEP_PIN);
#else
    GPIO_ResetBits(BEEP_PORT, BEEP_PIN);
#endif
    beep_status = 1;
}

void BEEP_Off(void)
{
#if BEEP_ON_LEVEL
    GPIO_ResetBits(BEEP_PORT, BEEP_PIN);
#else
    GPIO_SetBits(BEEP_PORT, BEEP_PIN);
#endif
    beep_status = 0;
}

void BEEP_Toggle(void)
{
    if (beep_status)
    {
        BEEP_Off();
    }
    else
    {
        BEEP_On();
    }
}

/* Command 3: sound immediately, then flip every precise 500ms */
void BEEP_Start(void)
{
    beep_run = 1;
    next_toggle = Tick_Get_ms() + BEEP_TOGGLE_MS;
    BEEP_On();
}

/* Command 4 / 0 */
void BEEP_Stop(void)
{
    beep_run = 0;
    BEEP_Off();
}

/* Called from SysTick_Handler once per ms.
 * Use an absolute deadline and "+=" so the 500ms period never accumulates drift.
 */
void BEEP_Tick(void)
{
    uint32_t now = Tick_Get_ms();
    uint32_t steps = 0;

    if (!beep_run)
    {
        return;
    }

    while ((int32_t)(now - next_toggle) >= 0)
    {
        next_toggle += BEEP_TOGGLE_MS;
        steps++;
    }

    /* Catch up correctly even if the main loop was busy for several periods */
    if (steps & 1u)
    {
        BEEP_Toggle();
    }
}
