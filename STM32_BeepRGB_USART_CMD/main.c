/* main.c - SysTick precise 500ms + USART1 commands
 *
 * Hardware (same as the existing demo):
 *   BEEP  -> PA8
 *   LED_R -> PB5, LED_G -> PB0, LED_B -> PB1 (common anode)
 *   USART1 TX -> PA9, RX -> PA10, 115200-8-N-1
 *
 * Commands from PC serial terminal (send a digit, Enter optional):
 *   1 = LED on, cycle red/green/blue/yellow/cyan/magenta/white every 500ms
 *   2 = LED off
 *   3 = buzzer on, 500ms beep / 500ms silence
 *   4 = buzzer off
 *   0 = everything off
 *
 * All 500ms timing comes from SysTick (tick.c), no software delay loops.
 */
#include "stm32f10x.h"
#include "beep.h"
#include "rgb.h"
#include "tick.h"
#include "usart.h"

int main(void)
{
    uint8_t cmd;

    /* Must be configured before NVIC_Init() in usart.c */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    BEEP_Init();        /* PA8, buzzer off */
    RGB_Init();         /* PB5/PB0/PB1, LED off */
    Tick_Init();        /* SysTick 1ms, drives the 500ms schedules */
    USART_Cmd_Init();   /* USART1 115200, RX interrupt */

    USART_SendString("Ready. 1=LED ON  2=LED OFF  3=BEEP ON  4=BEEP OFF  0=ALL OFF\r\n");

    while (1)
    {
        cmd = USART_GetCmd();
        if (cmd == 0)
        {
            continue;
        }

        switch (cmd)
        {
            case '1':
                RGB_On();
                USART_SendString("CMD 1: LED ON\r\n");
                break;

            case '2':
                RGB_Off();
                USART_SendString("CMD 2: LED OFF\r\n");
                break;

            case '3':
                BEEP_Start();
                USART_SendString("CMD 3: BEEP ON\r\n");
                break;

            case '4':
                BEEP_Stop();
                USART_SendString("CMD 4: BEEP OFF\r\n");
                break;

            case '0':
                RGB_Off();
                BEEP_Stop();
                USART_SendString("CMD 0: ALL OFF\r\n");
                break;

            default:
                USART_SendString("Unknown command\r\n");
                break;
        }
    }
}
