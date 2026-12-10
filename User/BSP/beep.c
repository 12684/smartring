/* BEEP driver - PA8 */
#include "stm32f10x.h"

/* Fallbacks: keep compiling even if beep.h in the Keil project is incomplete */
#ifndef BEEP_PORT
#define BEEP_PORT        GPIOA
#endif
#ifndef BEEP_CLK
#define BEEP_CLK         RCC_APB2Periph_GPIOA
#endif
#ifndef BEEP_PIN
#define BEEP_PIN         GPIO_Pin_8
#endif
#ifndef BEEP_ON_LEVEL
#define BEEP_ON_LEVEL    1
#endif

static uint8_t beep_status = 0;   /* 0 = off, 1 = on */

/* Function prototypes (declare before use) */
void BEEP_Init(void);
void BEEP_On(void);
void BEEP_Off(void);
void BEEP_Toggle(void);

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
