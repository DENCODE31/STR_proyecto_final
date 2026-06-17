#include "alarm_led.h"
#include "peripherals.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"


//Tarea que controla el parpadeo del LED de alarma cuando la alarma está activada. Se ejecuta continuamente en segundo plano.

static volatile bool alarm_on = false ; // Estado compartido del LED de alarma

static void alarm_led_task(void *arg) {
    while (1) {
        if (alarm_on) { // verificar si la alarma está activada (debe ser una variable global o función que indique el estado de la alarma)
            gpio_set_level(ALARM_LED_GPIO, 1); // Enciende el LED
            vTaskDelay(pdMS_TO_TICKS(500)); // Espera 500ms
            gpio_set_level(ALARM_LED_GPIO, 0); // Apaga el LED
            vTaskDelay(pdMS_TO_TICKS(500)); // Espera 500ms
        } else {
            gpio_set_level(ALARM_LED_GPIO, 0); // Asegura que el LED esté apagado
            vTaskDelay(pdMS_TO_TICKS(1000)); // Espera 1 segundo antes de revisar de nuevo
        }
    }
}

// Función para inicializar el LED de alarma y crear la tarea de control del parpadeo

void alarm_led_init(void) {
    // Configura el GPIO del LED de alarma como salida
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE, // Sin interrupciones
        .mode = GPIO_MODE_OUTPUT, // Modo salida
        .pin_bit_mask = (1ULL << ALARM_LED_GPIO), // Pin específico del LED de alarma
        .pull_down_en = 0, // Sin resistencia de pull-down
        .pull_up_en = 0 // Sin resistencia de pull-up
    };
    gpio_config(&io_conf); // Aplica la configuración al GPIO
    gpio_set_level(ALARM_LED_GPIO, 0); // Asegura que el LED esté apagado al inicio

    // Crea la tarea que controla el parpadeo del LED de alarma
    xTaskCreate(alarm_led_task, "alarm_led_task", 2048, NULL, 5, NULL);
}

// Función para encender o apagar el LED de alarma según el estado de la alarma

void alarm_led_set(bool on) {
    alarm_on = on; // Actualiza el estado de la alarma
}

// Función para obtener el estado actual del LED de alarma (encendido o apagado)
bool alarm_led_get(void) {
    return alarm_on; // Devuelve el estado actual de la alarma
}   