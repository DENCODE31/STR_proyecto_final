#include "servo.h"
#include "peripherals.h" //sirve para definir el pin del servo
#include "driver/ledc.h" //sirve para controlar el PWM del servo

/* Configuración del canal PWM para el servo */
#define SERVO_TIMER LEDC_TIMER_0 //Timer para el canal del servo
#define SERVO_CHANNEL LEDC_CHANNEL_0 //Canal para el servo
#define SERVO_MODE LEDC_LOW_SPEED_MODE //Modo de baja velocidad para el servo
#define SERVO_FREQ_HZ 50 //Frecuencia de 50Hz para el servo
#define SERVO_RESOLUTION LEDC_TIMER_16_BIT //Resolución de 16 bits para el servo
/*Constantes de la conversion porcentaje -> pulso -> duty cycle */
#define SERVO_MIN_US 500 //Ancho de pulso mínimo en microsegundos
#define SERVO_MAX_US 2500 //Ancho de pulso máximo en microsegundos
#define SERVO_MIN_ANGLE 0 //Ángulo mínimo del servo
#define SERVO_MAX_ANGLE 180 //Ángulo máximo del servo
#define SERVO_PERIOD_US 20000 // Periodo  de 20ms (50Hz) en microsegundos

void servo_init(void)
{
    /* Configura el timer para el canal del servo */
    ledc_timer_config_t timer_conf = {
        .speed_mode = SERVO_MODE,
        .timer_num = SERVO_TIMER,
        .freq_hz = SERVO_FREQ_HZ,
        .duty_resolution = SERVO_RESOLUTION,
        .clk_cfg = LEDC_AUTO_CLK
    };
    ledc_timer_config(&timer_conf);

    /* Configura el canal PWM para el servo */
    ledc_channel_config_t channel_conf = {
        .gpio_num = SERVO_GPIO, //Pin del servo definido en peripherals.h
        .speed_mode = SERVO_MODE, 
        .channel = SERVO_CHANNEL,
        .timer_sel = SERVO_TIMER,//Utiliza el timer que configure arriba
        .duty = 0, //Inicialmente cerrado (0% duty cycle)
        .hpoint = 0 //No se utiliza hpoint para este caso
    };
    ledc_channel_config(&channel_conf);
}

 /* Función para establecer el porcentaje de apertura del servo (0-100%) */

void servo_set_percent(uint8_t percent)
{
    if (percent > 100) {
        percent = 100; // Limita el porcentaje al máximo
    }
    //M

    /* Calcula el ancho de pulso en microsegundos basado en el porcentaje */
    uint32_t pulse_us = SERVO_MIN_US + 
        ((SERVO_MAX_US - SERVO_MIN_US) * percent) / 100;

    /* Convertir ese pulso a valor de duty cycle (0..8191) */
    uint32_t max_duty = (1 << SERVO_RESOLUTION) - 1; // Max duty cycle para la resolución configurada
    uint32_t duty = (pulse_us * max_duty) / SERVO_PERIOD_US;

    /* Establece el duty cycle para el canal del servo y refrescar la salida */
    ledc_set_duty(SERVO_MODE, SERVO_CHANNEL, duty);
    ledc_update_duty(SERVO_MODE, SERVO_CHANNEL); // Aplica el nuevo duty cycle
}