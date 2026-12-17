#ifndef __USART_H
#define __USART_H

#include "stm32f10x.h"

/* USART1: TX -> PA9, RX -> PA10, 115200 8N1 */
#define USART_CMD_BAUDRATE   115200

void USART_Cmd_Init(void);
uint8_t USART_GetCmd(void);            /* return 0 = no command, else command char */
void USART_SendString(const char *s);  /* blocking send, called from main loop */

#endif
