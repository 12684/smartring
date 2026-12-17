#include "serial_display.h"
#include "usart.h"
#include <stdio.h>

void SerialDisplay_Init(uint32_t baud) {
  USART1_Init(baud);
  printf("DHT11 serial monitor ready\r\n");
}

void SerialDisplay_Print(const Dht11Data *data) {
  printf("Temp: %u C | Hum: %u %%\r\n",
         (unsigned int)data->temperatureInt,
         (unsigned int)data->humidityInt);
}

void SerialDisplay_Error(void) {
  printf("DHT11 read failed, check wiring\r\n");
}
