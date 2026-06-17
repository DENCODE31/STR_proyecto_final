#include "persiana.h"
#include "servo.h"          // usa servo_set_percent
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"  // tarea + vTaskDelay
#include "freertos/queue.h" // la cola
#include <stdlib.h>         // abs()

/* Constantes para el control de la persiana. */

#define PERSIANA_T_FULL_MS  10300  // recorrido completo 0<->100 (recalibrado: antes 6780 daba 50% fisico con 76% HTML)
#define PERSIANA_SPD_OPEN   48    // abre lento
#define PERSIANA_SPD_CLOSE  52    // cierra lento
#define PERSIANA_STOP       50    // detiene

/* Variables privadas solo para este archivo */

static QueueHandle_t persiana_queue;  // recibe destinos
static uint8_t       persiana_pos;    // posición estimada 0-100


static void persiana_task(void *arg)
{
    uint8_t target;
    while (1) {
        if (xQueueReceive(persiana_queue, &target, portMAX_DELAY) == pdTRUE) {
            int delta = (int)target - (int)persiana_pos;
            if (delta == 0) {
                continue; // ya estamos en el destino
            } else if (delta > 0) {
                servo_set_percent(PERSIANA_SPD_OPEN); // abre
            } else {
                servo_set_percent(PERSIANA_SPD_CLOSE); // cierra
            }
            int time_ms = abs(delta) * PERSIANA_T_FULL_MS / 100; // tiempo proporcional al cambio
            vTaskDelay(pdMS_TO_TICKS(time_ms)); // espera a que se mueva
            servo_set_percent(PERSIANA_STOP); // detiene el servo
            persiana_pos = target; // actualiza la posición estimada
        }
    }
}

void persiana_init(void)
{
    persiana_queue = xQueueCreate(5, sizeof(uint8_t)); // cola para 5 destinos,1 byte cada uno
    servo_set_percent(PERSIANA_STOP); // inicia con persiana detenida
    xTaskCreate(persiana_task, "persiana_task", 2048, NULL, 5, NULL); // lanza la tarea de control de la persiana
}

void persiana_set(uint8_t percent)//recibe porcentaje 0-100, mapea a apertura y mueve servo
{
    if (percent > 100) {
        percent = 100; // limita el porcentaje al máximo
    }
    xQueueSend(persiana_queue, &percent, portMAX_DELAY); // envía el nuevo destino a la tarea
}

uint8_t persiana_get_pos(void)
{
    return persiana_pos; // devuelve la posición estimada actual
}   
