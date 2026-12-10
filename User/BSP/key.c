/* KEY driver - KEY1:PA0, KEY2:PC13 */
#include "stm32f10x.h"

/* Fallbacks: keep compiling even if key.h in the Keil project is empty */
#ifndef KEY1_PORT
#define KEY1_PORT           GPIOA
#define KEY1_CLK            RCC_APB2Periph_GPIOA
#define KEY1_PIN            GPIO_Pin_0
#define KEY2_PORT           GPIOC
#define KEY2_CLK            RCC_APB2Periph_GPIOC
#define KEY2_PIN            GPIO_Pin_13
#endif
#ifndef KEY_PRESSED_LEVEL
#define KEY_PRESSED_LEVEL   0
#endif
#ifndef KEY_NONE
#define KEY_NONE    0
#define KEY1_DOWN   1
#define KEY2_DOWN   2
#endif

/* SysTick delay: SysTick clock = HCLK/8 = 9MHz, 1ms = 9000 ticks (72MHz) */
static void KEY_Delay_ms(uint32_t ms)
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

/* Read key state: 0 = pressed, 1 = released */
static uint8_t KEY_Read(uint8_t key_id)
{
    if (key_id == KEY1_DOWN)
    {
        return (GPIO_ReadInputDataBit(KEY1_PORT, KEY1_PIN) == KEY_PRESSED_LEVEL) ? 0 : 1;
    }
    else
    {
        return (GPIO_ReadInputDataBit(KEY2_PORT, KEY2_PIN) == KEY_PRESSED_LEVEL) ? 0 : 1;
    }
}

void KEY_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(KEY1_CLK | KEY2_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStructure.GPIO_Pin = KEY1_PIN;
    GPIO_Init(KEY1_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY2_PIN;
    GPIO_Init(KEY2_PORT, &GPIO_InitStructure);
}

/* Return once on each press edge; long hold will not retrigger */
uint8_t KEY_Scan(void)
{
    static uint8_t last_key1 = 1;
    static uint8_t last_key2 = 1;

    uint8_t cur1 = KEY_Read(KEY1_DOWN);
    uint8_t cur2 = KEY_Read(KEY2_DOWN);
    uint8_t ret  = KEY_NONE;

    if ((cur1 != last_key1) || (cur2 != last_key2))
    {
        KEY_Delay_ms(20);
        cur1 = KEY_Read(KEY1_DOWN);
        cur2 = KEY_Read(KEY2_DOWN);
    }

    if ((last_key1 == 1) && (cur1 == 0))
    {
        ret = KEY1_DOWN;
    }
    else if ((last_key2 == 1) && (cur2 == 0))
    {
        ret = KEY2_DOWN;
    }

    last_key1 = cur1;
    last_key2 = cur2;

    return ret;
}
