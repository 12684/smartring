/* KEY driver - interrupt mode (no polling, no blocking delay)
 * KEY1: PA0 -> EXTI0
 * KEY2: PC13 -> EXTI15_10
 *
 * EXTI is configured by direct register access, so stm32f10x_exti.c
 * is NOT needed in the Keil project.
 */
#include "stm32f10x.h"

/* Fallbacks: still compiles if key.h in the Keil project is empty/missing */
#ifndef KEY1_PORT
#define KEY1_PORT       GPIOA
#define KEY1_CLK        RCC_APB2Periph_GPIOA
#define KEY1_PIN        GPIO_Pin_0
#endif
#ifndef KEY2_PORT
#define KEY2_PORT       GPIOC
#define KEY2_CLK        RCC_APB2Periph_GPIOC
#define KEY2_PIN        GPIO_Pin_13
#endif
#ifndef KEY_DEBOUNCE_MS
#define KEY_DEBOUNCE_MS 20
#endif
#ifndef KEY_NONE
#define KEY_NONE        0
#define KEY1_DOWN       1
#define KEY2_DOWN       2
#endif

/* EXTI line bit masks: line0 and line13 */
#define KEY1_EXTI_MASK   ((uint32_t)0x00000001)
#define KEY2_EXTI_MASK   ((uint32_t)0x00002000)

/* Millisecond counter from tick.c */
extern uint32_t Tick_Get_ms(void);

static volatile uint8_t s_key1_event = 0;
static volatile uint8_t s_key2_event = 0;
static uint32_t s_last_key1 = 0;
static uint32_t s_last_key2 = 0;

void KEY_Init(void);
uint8_t KEY_GetEvent(void);
void EXTI0_IRQHandler(void);
void EXTI15_10_IRQHandler(void);

void KEY_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* AFIO clock is required for EXTI line mapping */
    RCC_APB2PeriphClockCmd(KEY1_CLK | KEY2_CLK | RCC_APB2Periph_AFIO, ENABLE);

    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStructure.GPIO_Pin = KEY1_PIN;
    GPIO_Init(KEY1_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY2_PIN;
    GPIO_Init(KEY2_PORT, &GPIO_InitStructure);

    /* Map PA0 -> EXTI0, PC13 -> EXTI13 */
    GPIO_EXTILineConfig(GPIO_PortSourceGPIOA, GPIO_PinSource0);
    GPIO_EXTILineConfig(GPIO_PortSourceGPIOC, GPIO_PinSource13);

    /* Configure EXTI by registers: interrupt mask + falling edge only */
    EXTI->PR    = KEY1_EXTI_MASK | KEY2_EXTI_MASK;   /* clear pending first */
    EXTI->IMR  |= KEY1_EXTI_MASK | KEY2_EXTI_MASK;   /* enable interrupts */
    EXTI->FTSR |= KEY1_EXTI_MASK | KEY2_EXTI_MASK;   /* falling edge trigger */
    EXTI->RTSR &= ~(KEY1_EXTI_MASK | KEY2_EXTI_MASK);/* no rising edge */

    NVIC_InitStructure.NVIC_IRQChannel                   = EXTI0_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel                   = EXTI15_10_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;
    NVIC_Init(&NVIC_InitStructure);
}

/* Return one pending key event and clear it; KEY_NONE if nothing happened */
uint8_t KEY_GetEvent(void)
{
    if (s_key1_event)
    {
        s_key1_event = 0;
        return KEY1_DOWN;
    }
    if (s_key2_event)
    {
        s_key2_event = 0;
        return KEY2_DOWN;
    }
    return KEY_NONE;
}

void EXTI0_IRQHandler(void)
{
    uint32_t now;

    if (EXTI->PR & KEY1_EXTI_MASK)
    {
        EXTI->PR = KEY1_EXTI_MASK;    /* write 1 to clear pending */
        now = Tick_Get_ms();
        /* Ignore bouncing edges within 20ms of the accepted press */
        if ((uint32_t)(now - s_last_key1) >= KEY_DEBOUNCE_MS)
        {
            s_last_key1 = now;
            s_key1_event = 1;
        }
    }
}

void EXTI15_10_IRQHandler(void)
{
    uint32_t now;

    if (EXTI->PR & KEY2_EXTI_MASK)
    {
        EXTI->PR = KEY2_EXTI_MASK;    /* write 1 to clear pending */
        now = Tick_Get_ms();
        if ((uint32_t)(now - s_last_key2) >= KEY_DEBOUNCE_MS)
        {
            s_last_key2 = now;
            s_key2_event = 1;
        }
    }
}
