/* Merged demo: K1 buzzer + K2 RGB LED (interrupt) + USART1 echo
 * Use this file to replace the existing USER/main.c.
 *
 * KEY1 -> PA0(EXTI0), KEY2 -> PC13(EXTI15_10)
 * BEEP -> PA8, LED_R -> PB5, LED_G -> PB0, LED_B -> PB1
 * USART1_TX -> PA9, USART1_RX -> PA10, 115200 8N1
 */
#include "stm32f10x.h"

/* Module APIs (no .h dependency) */
extern void Tick_Init(void);
extern void KEY_Init(void);
extern uint8_t KEY_GetEvent(void);
extern void BEEP_Init(void);
extern void BEEP_Toggle(void);
extern void RGB_Init(void);
extern void RGB_Toggle(void);
extern void USART_Echo_Init(void);
extern void USART_Echo_Process(void);

#ifndef KEY_NONE
#define KEY_NONE    0
#define KEY1_DOWN   1
#define KEY2_DOWN   2
#endif

int main(void)
{
    uint8_t key;

    /* Priority group must be set before any NVIC_Init() */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    /* Existing modules */
    BEEP_Init();        /* PA8, buzzer off */
    RGB_Init();         /* PB5/PB0/PB1, LED off */
    Tick_Init();        /* SysTick 1ms: key debounce + color cycle + echo timeout */
    KEY_Init();         /* PA0/PC13 falling-edge EXTI */

    /* New module: USART1 RXNE interrupt echo */
    USART_Echo_Init();

    while (1)
    {
        /* Keys: events come from EXTI ISRs */
        key = KEY_GetEvent();

        if (key == KEY1_DOWN)
        {
            BEEP_Toggle();          /* K1: buzzer on / off */
        }
        else if (key == KEY2_DOWN)
        {
            RGB_Toggle();           /* K2: LED on / off */
        }

        /* USART: end command by timeout, echo last character on its own line */
        USART_Echo_Process();
    }
}
