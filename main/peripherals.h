#ifndef MAIN_PERIPHERALS_H_
#define MAIN_PERIPHERALS_H_
/*===========================
 PERIPHERALS.H Mapa central de los periféricos del proyecto
 STR 2026 - Automated Environmental Control System
=============================*/

/*Sensor de temperatura y humedad*/

#define DHT_GPIO GPIO_NUM_4 // Pin del sensor DHT22

/*  Actuadores */

#define SERVO_GPIO GPIO_NUM_10 // Pin del servo motor (PWM 50 Hz)
#define FAN_GPIO GPIO_NUM_11 // Pin del ventilador (PWM)

// LED RGB para iluminación ambiental
#define RGB_RED_GPIO GPIO_NUM_18 // Pin del LED RGB - Rojo
#define RGB_GREEN_GPIO GPIO_NUM_19 // Pin del LED RGB - Verde
#define RGB_BLUE_GPIO GPIO_NUM_20 // Pin del LED RGB - Azul
// LED rojo de alarma
#define ALARM_LED_GPIO GPIO_NUM_3 // Pin del LED rojo de alarma

#endif /* MAIN_PERIPHERALS_H_ */

/* el #ifndef MAIN_PERIPHERALS_H_ es para evitar que el contenido
del archivo se incluya más de una vez, lo que podría causar errores de compilación.
El código dentro de este bloque se define solo si MAIN_PERIPHERALS_H_ no ha sido
definido previamente. Al final del archivo, el #endif cierra esta condición.*/
