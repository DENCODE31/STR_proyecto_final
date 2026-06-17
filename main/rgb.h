#ifdef MAIN_RGB_H
#define MAIN_RGB_H

void rgb_init(void); // Inicializa el LED RGB y su timer PWM
void rgb_set(int r, int g, int b); // Establece el color del LED RGB usando valores de 0 a 255 para cada canal
