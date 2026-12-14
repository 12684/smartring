/* USART1 echo demo
 * PA9 = TX, PA10 = RX, 115200 8N1
 * A burst of characters is reduced to its last character and echoed with CRLF.
 * Command end is detected by a timeout based on the 1ms SysTick counter.
 */
#include "stm32f10x.h"

extern void Tick_Init(void);
extern void USART_Echo_Init(void);
extern void USART_Echo_Process(void);

int main(void)
{
    /* Priority group must be set before NVIC_Init() in usart.c */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    Tick_Init();              /* 1ms time base required by echo timeout */
    USART_Echo_Init();

    while (1)
    {
        USART_Echo_Process(); /* check command timeout, echo last character */
    }
}
