/* ============================================================
 *   Driver DHT22 (AM2302) - lectura bit-bang
 *   ------------------------------------------------------------
 *   El DHT22 usa un solo hilo de datos con un protocolo de tiempos
 *   estrictos: el MCU baja la linea >1ms para pedir lectura, el
 *   sensor responde y envia 40 bits (5 bytes: humedad H/L, temp H/L,
 *   checksum). Cada bit se distingue por la duracion del pulso alto:
 *   ~26us = '0', ~70us = '1'. Los anchos se miden con el timer de
 *   hardware (esp_timer_get_time, resolucion 1us). Durante el bit-bang
 *   se suspende el scheduler (vTaskSuspendAll) para que ningun cambio
 *   de tarea corrompa el conteo de microsegundos. El pin alterna
 *   OUTPUT (para la senal de inicio) e INPUT (para leer la respuesta).
 *   Modulo de 3 pines: trae el pull-up integrado en la placa.
 *   ============================================================ */
#include "dht22.h"
#include "peripherals.h"      // DHT_GPIO
#include "driver/gpio.h"
#include "esp_rom_sys.h"      // esp_rom_delay_us
#include "esp_timer.h"        // esp_timer_get_time
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"    // vTaskSuspendAll / xTaskResumeAll

int dht22_last_fail_stage = 0;   // diagnostico: -2/-3/-4 = sensor no responde; 0..39 = bit que fallo

void dht22_init(void)
{
    gpio_set_direction(DHT_GPIO, GPIO_MODE_INPUT); // reposo: entrada (el pull-up del modulo sube la linea)
    gpio_set_pull_mode(DHT_GPIO, GPIO_PULLUP_ONLY); // refuerza el pull-up
}

/* Espera a que la linea llegue a 'level'. Devuelve el tiempo en microsegundos
 * que tardo (medido con el timer de hardware), o -1 si supero el timeout. */
static int wait_for_level(int level, int timeout_us)
{
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(DHT_GPIO) != level) {
        if ((esp_timer_get_time() - start) >= timeout_us) {
            return -1;
        }
    }
    return (int)(esp_timer_get_time() - start);
}

bool dht22_read(float *temperature, float *humidity)
{
    uint8_t data[5] = {0};

    /* --- Señal de inicio: el MCU maneja la linea, la baja >1ms y la suelta --- */
    gpio_set_direction(DHT_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(DHT_GPIO, 0);
    esp_rom_delay_us(1100);          // >1ms en bajo: pide lectura
    gpio_set_level(DHT_GPIO, 1);
    esp_rom_delay_us(30);            // sube y espera 30us
    gpio_set_direction(DHT_GPIO, GPIO_MODE_INPUT); // suelta la linea: ahora lee al sensor

    /* Suspende el scheduler durante los ~4ms del bit-bang */
    vTaskSuspendAll();

    bool ok = true;
    int stage = 0;

    /* --- Respuesta del sensor: 80us bajo + 80us alto --- */
    if (wait_for_level(0, 100) < 0) { ok = false; stage = -2; }
    else if (wait_for_level(1, 100) < 0) { ok = false; stage = -3; }
    else if (wait_for_level(0, 100) < 0) { ok = false; stage = -4; }
    else {
        /* --- 40 bits de datos --- */
        for (int i = 0; i < 40; i++) {
            if (wait_for_level(1, 100) < 0) { ok = false; stage = i; break; } // fin del 50us bajo
            int width = wait_for_level(0, 100);                    // mide el pulso alto
            if (width < 0) { ok = false; stage = i; break; }

            data[i / 8] <<= 1;
            if (width > 35) {        // alto largo (~70us) = '1'; corto (~26us) = '0'
                data[i / 8] |= 1;
            }
        }
    }

    xTaskResumeAll();

    dht22_last_fail_stage = ok ? 0 : stage;

    if (!ok) {
        return false;
    }

    /* --- Verificacion de checksum --- */
    uint8_t sum = data[0] + data[1] + data[2] + data[3];
    if (sum != data[4]) {
        return false;               // datos corruptos
    }

    /* --- Conversion a valores fisicos --- */
    *humidity = ((data[0] << 8) | data[1]) * 0.1f;

    int16_t raw_temp = ((data[2] & 0x7F) << 8) | data[3]; // bit 7 de data[2] = signo
    *temperature = raw_temp * 0.1f;
    if (data[2] & 0x80) {
        *temperature = -*temperature;
    }

    return true;
}
