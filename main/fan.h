#ifndef MAIN_FAN_H
#define MAIN_FAN_H
#include <stdint.h>

/// Funciones para controlar el ventilador usando PWM. El ventilador se conecta a un GPIO con capacidad de PWM y se controla mediante un timer LEDC.

void fan_init(void); // Inicializa el ventilador y su timer PWM
void fan_set_speed(uint8_t percentage); // Establece la velocidad del ventilador usando un porcentaje

#endif // MAIN_FAN_H