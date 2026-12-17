#ifndef SERIAL_DISPLAY_H
#define SERIAL_DISPLAY_H

#include "dht11.h"

void SerialDisplay_Init(uint32_t baud);
void SerialDisplay_Print(const Dht11Data *data);
void SerialDisplay_Error(void);

#endif

