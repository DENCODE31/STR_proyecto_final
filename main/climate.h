#ifndef MAIN_CLIMATE_H
#define MAIN_CLIMATE_H

/* Control de clima: lee el DHT22 periodicamente, dispara la alarma si la
 * temperatura supera el maximo y maneja el ventilador de forma proporcional. */

void  climate_init(void);                       // lanza la tarea de control
void  climate_set_config(float desired, float max); // umbrales desde la web
float climate_get_temp(void);                   // ultima temperatura leida (C)
float climate_get_hum(void);                    // ultima humedad leida (%)

#endif // MAIN_CLIMATE_H
