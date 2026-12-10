/* K1 controls buzzer, K2 controls RGB LED
 * KEY1->PA0  BEEP->PA8  KEY2->PC13
 * LED_R->PB5 LED_G->PB0 LED_B->PB1
 */
#include "stm32f10x.h"

/* Function declarations (no .h dependency) */
extern void KEY_Init(void);
extern uint8_t KEY_Scan(void);
extern void BEEP_Init(void);
extern void BEEP_Toggle(void);
extern void RGB_Init(void);
extern void RGB_Toggle(void);
extern void RGB_Tick(void);

/* Key return values */
#define KEY1_DOWN   1
#define KEY2_DOWN   2

/* 1ms delay via SysTick (HCLK/8 = 9MHz, 1ms = 9000 ticks) */
static void Delay_ms(uint32_t ms)
{
    uint32_t temp;
    SysTick->LOAD = ms * 9000;
    SysTick->VAL  = 0;
    SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
    do
    {
        temp = SysTick->CTRL;
    } while ((temp & SysTick_CTRL_ENABLE_Msk) && !(temp & (1u << 16)));
    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
    SysTick->VAL  = 0;
}

int main(void)
{
    uint8_t key;

    KEY_Init();
    BEEP_Init();
    RGB_Init();

    /* Power on: buzzer off, LED off (both handled in Init) */

    while (1)
    {
        key = KEY_Scan();

        switch (key)
        {
            case KEY1_DOWN:
                BEEP_Toggle();      /* K1: buzzer on / off */
                break;

            case KEY2_DOWN:
                RGB_Toggle();       /* K2: LED on / off */
                break;

            default:
                break;
        }

        RGB_Tick();                 /* auto cycle colors while LED on */
        Delay_ms(1);                /* ~1ms per loop -> ~0.5s per color */
    }
}
