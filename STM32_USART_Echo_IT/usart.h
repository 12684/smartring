#ifndef __USART_H
#define __USART_H

#include "stm32f10x.h"

/* USART1 default: TX->PA9, RX->PA10 */
#define USART_ECHO_BAUDRATE   115200

void USART_Echo_Init(void);
void USART_Echo_SendChar(char ch);
void USART_Echo_Process(void);   /* call from main loop: timeout-based command end */

#endif
