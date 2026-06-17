/* ============================================================
 *   Proyecto STR 2026 - Automated Environmental Control System
 *   ESP32-C6 | ESP-IDF
 *   Yeison Dennir Cuastumal
 *   ------------------------------------------------------------
 *   Sistema IoT de control ambiental con interfaz web:
 *     - Ventilador PWM con control proporcional por temperatura
 *     - Servo para cortinas con scheduler horario (8 slots)
 *     - LED RGB de iluminacion ambiental (color + intensidad)
 *     - LED rojo de alarma (blink 1Hz si T > T_max)
 *     - WiFi STA/AP configurable desde web + OTA firmware update
 *   ============================================================ */
#include "servo.h"
#include "persiana.h"
#include "alarm_led.h"
#include "fan.h"
#include "climate.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include <stdio.h>
#include <stdlib.h>


#include "wifi_app.h"

static const char *TAG = "main";

/* ===== PROVISIONAL: prueba de servo por UART/monitor =====
 * Escribe un porcentaje 0-100 y ENTER -> servo se mueve a esa posicion.
 * Sirve para mapear que apertura corresponde a cada %.
 * BORRAR esta tarea y su xTaskCreate cuando ya conozcas los porcentajes. */
static void servo_uart_test_task(void *arg)
{
    setvbuf(stdin, NULL, _IONBF, 0); // stdin sin buffer: leer caracter a caracter
    char buf[8];
    int idx = 0;
    ESP_LOGI(TAG, "[TEST SERVO] Escribe porcentaje 0-100 + ENTER:");
    while (1) {
        int c = fgetc(stdin);              // no bloqueante: EOF si no hay dato
        if (c == EOF) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (c == '\n' || c == '\r') {      // fin de linea -> procesar
            if (idx > 0) {
                buf[idx] = '\0';
                int p = atoi(buf);
                if (p < 0)   p = 0;
                if (p > 100) p = 100;
                servo_set_percent((uint8_t)p);
                ESP_LOGI(TAG, "[TEST SERVO] -> %d%%", p);
                idx = 0;
            }
        } else if (idx < (int)sizeof(buf) - 1) {
            buf[idx++] = (char)c;          // acumula digitos
        }
    }
}
/* ===== FIN PROVISIONAL ===== */

/* ===== PROVISIONAL: velocidad del fan por UART =====
 * Escribe un porcentaje 0-100 y ENTER -> el fan gira a esa velocidad.
 * BORRAR esta tarea y su xTaskCreate cuando termines de mapear. */
static void fan_uart_test_task(void *arg)
{
    setvbuf(stdin, NULL, _IONBF, 0); // stdin sin buffer: leer caracter a caracter
    char buf[8];
    int idx = 0;
    ESP_LOGI(TAG, "[TEST FAN] Escribe velocidad 0-100 + ENTER:");
    while (1) {
        int c = fgetc(stdin);              // no bloqueante: EOF si no hay dato
        if (c == EOF) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (c == '\n' || c == '\r') {      // fin de linea -> procesar
            if (idx > 0) {
                buf[idx] = '\0';
                int p = atoi(buf);
                if (p < 0)   p = 0;
                if (p > 100) p = 100;
                fan_set_speed((uint8_t)p);
                ESP_LOGI(TAG, "[TEST FAN] -> %d%%", p);
                idx = 0;
            }
        } else if (idx < (int)sizeof(buf) - 1) {
            buf[idx++] = (char)c;          // acumula digitos
        }
    }
}
/* ===== FIN PROVISIONAL ===== */


void app_main(void)
{
    /* Inicializa NVS para credenciales WiFi y configuraciones persistentes. */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "=== STR 2026 - Automated Environmental Control System ===");
    ESP_LOGI(TAG, "Boot OK. Iniciando WiFi + HTTP server...");

    /* Inicializa estado de sincronizacion SNTP. */
    init_obtain_time();

    servo_init(); // Inicializa el servo motor
    persiana_init(); // Inicializa la tarea de control de la persiana
    alarm_led_init(); // Inicializa el LED de alarma
    fan_init(); // Inicializa el ventilador
    climate_init(); // Lee DHT22 y controla alarma + ventilador proporcional

    /* PROVISIONAL: control de velocidad del fan por UART. Desactivado: ahora el fan
     * lo maneja la tarea de clima; las dos pelearian por el mismo actuador. */
    // xTaskCreate(fan_uart_test_task, "fan_uart_test", 4096, NULL, 5, NULL);

    /* Arranca aplicacion WiFi (APSTA), HTTP server y tareas de mantenimiento. */
    wifi_app_start();
}
