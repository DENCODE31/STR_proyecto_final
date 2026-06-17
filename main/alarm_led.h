#ifndef MAIN_ALARM_LED_H
#define MAIN_ALARM_LED_H
#include <stdbool.h>

void alarm_led_init(void); // Inicializa el GPIO del LED de alarma
void alarm_led_set(bool on);  // Enciende o apaga el LED de alarma
bool alarm_led_get(void); // Devuelve el estado actual del LED de alarma (true=encendido, false=apagado)

#endif // MAIN_ALARM_LED_H