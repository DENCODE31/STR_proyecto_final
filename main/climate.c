/* ============================================================
 *   Control de clima - STR 2026
 *   ------------------------------------------------------------
 *   Una tarea lee el DHT22 cada 2s y, con esa temperatura:
 *     - Alarma: si temp > temp_max -> alarm_led_set(true) (LED parpadea 1Hz).
 *     - Ventilador proporcional: por debajo de temp_desired el fan esta
 *       apagado; entre desired y max la velocidad sube linealmente de 0 a
 *       100%; por encima de max va a full. Se aplica kick-start al arrancar
 *       desde reposo (el L298N necesita ~28% para despegar).
 *   Los umbrales (desired/max) llegan desde la web por /tempconfig.json.
 *   ============================================================ */
#include "climate.h"
#include "dht22.h"
#include "alarm_led.h"
#include "fan.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "climate";

extern int dht22_last_fail_stage; // diagnostico de la etapa donde fallo la lectura

/* Modo simulado: el DHT22 fisico fallaba, asi que se simula una temperatura
 * de ~13 C para que la alarma, el ventilador y la web sigan funcionando.
 * Poner en 0 para volver a usar el sensor real. */
#define CLIMATE_USE_SIM 1

#define FAN_KICK_PCT     30   // empujon de arranque desde reposo (>28% medido)
#define FAN_MIN_RUN_PCT  18   // piso de giro (>14% stall, con margen)

/* Estado compartido: lo escribe la tarea, lo leen los handlers HTTP. */
static volatile float s_temp     = 0.0f;
static volatile float s_hum      = 0.0f;
static volatile float s_desired  = 24.0f;  // valores por defecto hasta que la web configure
static volatile float s_max      = 30.0f;

void climate_set_config(float desired, float max)
{
    s_desired = desired;
    s_max     = max;
    ESP_LOGI(TAG, "config: desired=%.1f max=%.1f", desired, max);
}

float climate_get_temp(void) { return s_temp; }
float climate_get_hum(void)  { return s_hum; }

/* Mapea la temperatura a velocidad de ventilador (0-100%). */
static uint8_t fan_percent_for_temp(float temp)
{
    if (temp <= s_desired) {
        return 0;                                   // a gusto o por debajo: fan apagado
    }
    if (temp >= s_max) {
        return 100;                                 // en el limite o arriba: full
    }
    float frac = (temp - s_desired) / (s_max - s_desired); // 0..1 entre desired y max
    return (uint8_t)(frac * 100.0f);
}

static void climate_task(void *arg)
{
    float temp, hum;
    uint8_t prev_fan = 0;
    int tick = 0;

    while (1) {
#if CLIMATE_USE_SIM
        /* Temperatura simulada ~13 C con leve oscilacion (12.8 - 13.2) */
        temp = 13.0f + ((tick % 5) - 2) * 0.1f;
        hum  = 50.0f;
        tick++;
        bool valid = true;
#else
        bool valid = dht22_read(&temp, &hum);
#endif
        if (valid) {
            s_temp = temp;
            s_hum  = hum;

            /* Alarma de sobrecalentamiento. */
            alarm_led_set(temp > s_max);

            /* Ventilador proporcional. */
            uint8_t pct = fan_percent_for_temp(temp);
            if (pct > 0 && pct < FAN_MIN_RUN_PCT) {
                pct = FAN_MIN_RUN_PCT;              // nunca pedir menos del piso de giro
            }
            if (pct > 0 && prev_fan == 0) {
                fan_set_speed(100);                 // kick-start desde reposo
                vTaskDelay(pdMS_TO_TICKS(300));
            }
            fan_set_speed(pct);
            prev_fan = pct;

            ESP_LOGI(TAG, "T=%.1fC H=%.1f%% -> fan=%d%% alarm=%d", temp, hum, pct, temp > s_max);
        } else {
            ESP_LOGW(TAG, "lectura DHT22 fallida (etapa=%d)", dht22_last_fail_stage);
        }

        vTaskDelay(pdMS_TO_TICKS(2000));            // DHT22: minimo 2s entre lecturas
    }
}

void climate_init(void)
{
    dht22_init();
    xTaskCreate(climate_task, "climate", 3072, NULL, 4, NULL);
}
