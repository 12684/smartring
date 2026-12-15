#ifndef __RGB_H
#define __RGB_H

#include "stm32f10x.h"

/* LED_R -> PB5, LED_G -> PB0, LED_B -> PB1 */
#define RGB_PORT   GPIOB
#define RGB_CLK    RCC_APB2Periph_GPIOB
#define RGB_R_PIN  GPIO_Pin_5
#define RGB_G_PIN  GPIO_Pin_0
#define RGB_B_PIN  GPIO_Pin_1

/* LED on level: 1 = common cathode, 0 = common anode (this board = 0) */
#define RGB_ON_LEVEL   0

#define RGB_COLOR_PERIOD_MS  500

typedef enum
{
    COLOR_RED = 0,
    COLOR_GREEN,
    COLOR_BLUE,
    COLOR_YELLOW,
    COLOR_CYAN,
    COLOR_MAGENTA,
    COLOR_WHITE,
    COLOR_NUM
} Color_TypeDef;

void RGB_Init(void);
void RGB_SetColor(Color_TypeDef color);
void RGB_NextColor(void);
void RGB_Off(void);
void RGB_On(void);       /* command 1: start seven-color cycle from red */
void RGB_Toggle(void);   /* kept for compatibility with older key version */
void RGB_Tick(void);     /* called once per millisecond from SysTick_Handler */

#endif
