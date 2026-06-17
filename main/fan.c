#include "fan.h"
#include "peripherals.h" //sirve para definir el pin del ventilador
#include "driver/ledc.h" //sirve para controlar el PWM del ventilador

#define FAN_TIMER LEDC_TIMER_1 //Timer para el canal del ventilador
#define FAN_CHANNEL LEDC_CHANNEL_1 //Canal para el ventilador
#define FAN_MODE LEDC_LOW_SPEED_MODE //Modo de baja velocidad para el ventilador
#define FAN_FREQ_HZ 1000 //Frecuencia de 1kHz para el ventilador (ruido inaudible)
#define FAN_RESOLUTION LEDC_TIMER_10_BIT //Resolución de 10 bits para el ventilador

void fan_init(void) {
    // Configura el timer LEDC para el ventilador
    ledc_timer_config_t fan_timer_config = {
        .speed_mode = FAN_MODE,
        .timer_num = FAN_TIMER,
        .freq_hz = FAN_FREQ_HZ,
        .duty_resolution = FAN_RESOLUTION,
        .clk_cfg = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&fan_timer_config)); // Aplica la configuración del timer

    // Configura el canal LEDC para el ventilador
    ledc_channel_config_t fan_channel_config = {
        .speed_mode = FAN_MODE,
        .channel = FAN_CHANNEL,
        .timer_sel = FAN_TIMER,
        .intr_type = LEDC_INTR_DISABLE,
        .gpio_num = FAN_GPIO, // Pin del ventilador definido en peripherals.h
        .duty = 0, // Velocidad inicial del ventilador (apagado)
        .hpoint = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&fan_channel_config)); // Aplica la configuración del canal
}

void fan_set_speed(uint8_t percentage) {
    if (percentage > 100) {
        percentage = 100; // Limita el porcentaje al máximo permitido
    }
    uint32_t max_duty = (1 << FAN_RESOLUTION) - 1; // Calcula el duty máximo según la resolución
    uint32_t duty = (percentage * max_duty) / 100; // Calcula el duty correspondiente al porcentaje
    ESP_ERROR_CHECK(ledc_set_duty(FAN_MODE, FAN_CHANNEL, duty)); // Establece el nuevo duty para el ventilador
    ESP_ERROR_CHECK(ledc_update_duty(FAN_MODE, FAN_CHANNEL)); // Actualiza el duty para que tenga efecto inmediato
}

