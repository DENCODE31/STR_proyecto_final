#ifndef MAIN_DHT22_H
#define MAIN_DHT22_H
#include <stdbool.h>

/* Driver bit-bang para el sensor DHT22 (AM2302) por un solo hilo de datos. */

void dht22_init(void);                              // configura el GPIO del sensor
bool dht22_read(float *temperature, float *humidity); // lee temp (C) y humedad (%); true si OK

#endif // MAIN_DHT22_H
