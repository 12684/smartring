/* rgb.c - PB5/PB0/PB1 RGB LED, seven-color cycle driven by SysTick 500ms */
#include "stm32f10x.h"
#include "rgb.h"
#include "tick.h"

/* bit2 = R, bit1 = G, bit0 = B */
static const uint8_t color_table[COLOR_NUM] =
{
    0x04,   /* red     R     */
    0x02,   /* green     G   */
    0x01,   /* blue        B */
    0x06,   /* yellow  R+G   */
    0x03,   /* cyan      G+B */
    0x05,   /* magenta  R+B  */
    0x07    /* white  R+G+B  */
};

static Color_TypeDef current_color = COLOR_RED;
static uint8_t       led_state = 0;         /* 0 = off, 1 = on */
static uint32_t      next_color = 0;        /* absolute ms of next color change */

static void RGB_WritePin(uint16_t pin, uint8_t on)
{
    if (on)
    {
#if RGB_ON_LEVEL
        GPIO_SetBits(RGB_PORT, pin);
#else
        GPIO_ResetBits(RGB_PORT, pin);
#endif
    }
    else
    {
#if RGB_ON_LEVEL
        GPIO_ResetBits(RGB_PORT, pin);
#else
        GPIO_SetBits(RGB_PORT, pin);
#endif
    }
}

void RGB_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RGB_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = RGB_R_PIN | RGB_G_PIN | RGB_B_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(RGB_PORT, &GPIO_InitStructure);

    RGB_Off();
}

void RGB_SetColor(Color_TypeDef color)
{
    uint8_t bits;

    if ((uint8_t)color >= COLOR_NUM)
    {
        return;
    }

    current_color = color;
    led_state = 1;
    bits = color_table[(uint8_t)color];

    RGB_WritePin(RGB_R_PIN, (uint8_t)((bits & 0x04) ? 1 : 0));
    RGB_WritePin(RGB_G_PIN, (uint8_t)((bits & 0x02) ? 1 : 0));
    RGB_WritePin(RGB_B_PIN, (uint8_t)((bits & 0x01) ? 1 : 0));
}

void RGB_NextColor(void)
{
    RGB_SetColor((Color_TypeDef)(((uint8_t)current_color + 1) % COLOR_NUM));
}

void RGB_Off(void)
{
    RGB_WritePin(RGB_R_PIN, 0);
    RGB_WritePin(RGB_G_PIN, 0);
    RGB_WritePin(RGB_B_PIN, 0);
    led_state = 0;
}

/* Command 1: light on, start from red with a fresh precise 500ms window */
void RGB_On(void)
{
    next_color = Tick_Get_ms() + RGB_COLOR_PERIOD_MS;
    RGB_SetColor(COLOR_RED);
}

void RGB_Toggle(void)
{
    if (led_state)
    {
        RGB_Off();
    }
    else
    {
        RGB_On();
    }
}

/* Called from SysTick_Handler once per ms.
 * Absolute deadline + += gives exactly 500ms per color, no accumulated drift.
 */
void RGB_Tick(void)
{
    uint32_t now = Tick_Get_ms();
    uint8_t  steps = 0;

    if (!led_state)
    {
        return;
    }

    while ((int32_t)(now - next_color) >= 0)
    {
        next_color += RGB_COLOR_PERIOD_MS;
        steps++;
    }

    if (steps)
    {
        current_color = (Color_TypeDef)(((uint8_t)current_color + steps) % COLOR_NUM);
        RGB_SetColor(current_color);
    }
}
