#ifndef MAIN_SERVO_H
#define MAIN_SERVO_H
#include <stdint.h> //sirve para uint8_t

/*Inicialización del servo*/
void servo_init(void);

/*Función para establecer el porcentaje de apertura del servo (0-100%)*/
void servo_set_percent(uint8_t percent);

#endif /* MAIN_SERVO_H */