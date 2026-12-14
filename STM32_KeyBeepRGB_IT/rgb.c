/* RGB LED driver - R:PB5, G:PB0, B:PB1
 * Color cycling is driven by SysTick ISR (tick.c calls RGB_Tick every 1ms).
 */
#include "stm32f10x.h"

#ifndef RGB_PORT
#define RGB_PORT        GPIOB
#define RGB_CLK         RCC_APB2Periph_GPIOB
#define RGB_R_PIN       GPIO_Pin_5
#define RGB_G_PIN       GPIO_Pin_0
#define RGB_B_PIN       GPIO_Pin_1
#endif
#ifndef RGB_ON_LEVEL
#define RGB_ON_LEVEL    0             /* common anode: low level lights a channel */
#endif
#ifndef RGB_COLOR_PERIOD_MS
#define RGB_COLOR_PERIOD_MS  500
#endif

#ifndef COLOR_RED
#define COLOR_RED       0
#define COLOR_GREEN     1
#define COLOR_BLUE      2
#define COLOR_YELLOW    3
#define COLOR_CYAN      4
#define COLOR_MAGENTA   5
#define COLOR_WHITE     6
#define COLOR_NUM       7
#endif

/* Millisecond counter from tick.c */
extern uint32_t Tick_Get_ms(void);

static void RGB_WritePin(uint16_t pin, uint8_t on);
void RGB_Init(void);
void RGB_SetColor(uint8_t color);
void RGB_NextColor(void);
void RGB_Off(void);
void RGB_Toggle(void);
void RGB_Tick(void);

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

static uint8_t current_color = COLOR_RED;
static uint8_t led_state = 0;         /* 0 = off, 1 = on */
static uint32_t s_last_tick = 0;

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

void RGB_SetColor(uint8_t color)
{
    uint8_t bits;

    if (color >= COLOR_NUM)
    {
        return;
    }

    current_color = color;
    led_state = 1;
    bits = color_table[color];

    RGB_WritePin(RGB_R_PIN, (uint8_t)((bits & 0x04) ? 1 : 0));
    RGB_WritePin(RGB_G_PIN, (uint8_t)((bits & 0x02) ? 1 : 0));
    RGB_WritePin(RGB_B_PIN, (uint8_t)((bits & 0x01) ? 1 : 0));
}

void RGB_NextColor(void)
{
    RGB_SetColor((uint8_t)((current_color + 1) % COLOR_NUM));
}

void RGB_Off(void)
{
    RGB_WritePin(RGB_R_PIN, 0);
    RGB_WritePin(RGB_G_PIN, 0);
    RGB_WritePin(RGB_B_PIN, 0);
    led_state = 0;
}

/* K2: toggle LED. Turn-on always starts from red with a fresh 500ms period. */
void RGB_Toggle(void)
{
    if (led_state)
    {
        RGB_Off();
    }
    else
    {
        current_color = COLOR_RED;
        s_last_tick = Tick_Get_ms();
        RGB_SetColor(current_color);
    }
}

/* Called once per millisecond from SysTick_Handler */
void RGB_Tick(void)
{
    uint32_t now = Tick_Get_ms();

    if (!led_state)
    {
        s_last_tick = now;
        return;
    }

    if ((uint32_t)(now - s_last_tick) >= RGB_COLOR_PERIOD_MS)
    {
        s_last_tick = now;
        RGB_NextColor();
    }
}
