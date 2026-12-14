/* Interrupt version: K1 controls buzzer, K2 controls RGB LED
 * KEY1 -> PA0 (EXTI0)        BEEP -> PA8
 * KEY2 -> PC13 (EXTI15_10)   LED_R -> PB5, LED_G -> PB0, LED_B -> PB1
 * SysTick 1ms: key debounce time base + automatic color cycle
 */
#include "stm32f10x.h"

/* No .h dependency: declare module APIs here (same style as previous version) */
extern void Tick_Init(void);
extern void KEY_Init(void);
extern uint8_t KEY_GetEvent(void);
extern void BEEP_Init(void);
extern void BEEP_Toggle(void);
extern void RGB_Init(void);
extern void RGB_Toggle(void);

#ifndef KEY_NONE
#define KEY_NONE    0
#define KEY1_DOWN   1
#define KEY2_DOWN   2
#endif

int main(void)
{
    uint8_t key;

    /* Priority group must be configured before any module calls NVIC_Init */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    BEEP_Init();      /* PA8, buzzer off */
    RGB_Init();       /* PB5/PB0/PB1, LED off */
    Tick_Init();      /* SysTick 1ms: required by key debounce and RGB cycle */
    KEY_Init();       /* PA0/PC13 falling-edge EXTI interrupt */

    while (1)
    {
        /* Events are set by EXTI interrupt handlers; no GPIO polling, no delay */
        key = KEY_GetEvent();

        if (key == KEY1_DOWN)
        {
            BEEP_Toggle();            /* K1: buzzer on / off */
        }
        else if (key == KEY2_DOWN)
        {
            RGB_Toggle();             /* K2: LED on (red) / off */
        }
        /* Color cycling is handled in SysTick ISR -> RGB_Tick() */
    }
}
