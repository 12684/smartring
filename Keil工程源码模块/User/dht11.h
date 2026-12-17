#ifndef DHT11_DRV_H
#define DHT11_DRV_H

#include "config.h"

typedef struct {
  uint8_t humidityInt;
  uint8_t humidityDec;
  uint8_t temperatureInt;
  uint8_t temperatureDec;
  uint8_t valid;
} Dht11Data;

uint8_t DHT11_Read(Dht11Data *data);

#endif

