#ifndef MAIN_PERSIANA_H_
#define MAIN_PERSIANA_H_
#include <stdint.h> //sirve para uint8_t

void persiana_init(void);
void persiana_set(uint8_t percent); //recibe porcentaje 0-100, mapea a apertura y mueve servo
uint8_t persiana_get_pos(void); //devuelve porcentaje actual de apertura (0-100)

#endif /* MAIN_PERSIANA_H_ */