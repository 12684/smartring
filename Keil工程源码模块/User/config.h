#ifndef CONFIG_H
#define CONFIG_H

#include "stm32f10x.h"

/* DHT11 ???:?? PA0,????? */
#define DHT11_PORT GPIOA
#define DHT11_PIN  0

/* ??:USART1,PA9=TX,PA10=RX */
#define SERIAL_BAUD 9600

/* ???? */
#define READ_INTERVAL_MS 2000

#endif