![License](https://img.shields.io/badge/License-MIT-blue.svg)
![Status](https://img.shields.io/badge/Status-Development-yellow.svg)
![ESP32-C6](https://img.shields.io/badge/MCU-ESP32--C6-red.svg)
![ESP-IDF](https://img.shields.io/badge/Framework-ESP--IDF-orange.svg)
![Made in Colombia](https://img.shields.io/badge/Made%20in-Colombia-yellow.svg)

# Proyecto Final — Sistema de Control Ambiental IoT con ESP32-C6

**Universidad Nacional de Colombia · Sistemas de Tiempo Real · 9° Semestre**

Sistema embebido de control ambiental construido sobre **ESP32-C6** con el framework **ESP-IDF** y **FreeRTOS**. Integra varios actuadores y un sensor en un solo dispositivo controlable desde una **interfaz web** servida por el propio microcontrolador: una cortina motorizada con agenda horaria, un ventilador de velocidad proporcional a la temperatura, iluminación RGB ambiental y una alarma de sobrecalentamiento. La arquitectura combina **tareas de tiempo real** (event-driven y polling temporizado), control de actuadores por **PWM (LEDC)** y conectividad **WiFi APSTA** con servidor HTTP y sincronización de hora por SNTP.

---

## Estructura del repositorio

```
proyecto_final/
├── main/
│   ├── main.c              # Punto de entrada: inicializa periféricos y arranca WiFi/HTTP
│   ├── peripherals.h       # Mapa central de pines del proyecto
│   ├── servo.c/.h          # Driver del servo (PWM 50 Hz por LEDC)
│   ├── persiana.c/.h       # Control de la cortina por tiempo (patrón cola + tarea)
│   ├── fan.c/.h            # Driver del ventilador (PWM por LEDC vía L298N)
│   ├── alarm_led.c/.h      # LED de alarma con parpadeo 1 Hz (flag + tarea)
│   ├── climate.c/.h        # Tarea de clima: lee temperatura, dispara alarma y fan proporcional
│   ├── dht22.c/.h          # Driver bit-bang del sensor DHT22
│   ├── library_led_c.c/.h  # Librería de control del LED RGB (PWM por LEDC)
│   ├── http_server.c/.h    # Servidor HTTP + endpoints JSON
│   ├── wifi_app.c/.h       # Aplicación WiFi (APSTA), SNTP y scheduler horario
│   └── webpage/            # Interfaz web embebida (HTML/CSS/JS)
├── docs/                   # Documentación y frases de sustentación
└── CMakeLists.txt
```

---

## Módulos implementados

### Cortina motorizada — Servo + control por tiempo

**Archivos:** `servo.c`, `persiana.c`

La cortina usa un **servo de rotación continua 360°** (no posiciona por ángulo: el ancho de pulso fija velocidad y sentido). La apertura se controla en **lazo abierto por tiempo de giro**: se caracterizó el recorrido completo y se mueve el tiempo proporcional al porcentaje pedido. El módulo `persiana` aplica el patrón **productor-consumidor**: `persiana_set()` encola el destino y retorna al instante, mientras una tarea dedicada ejecuta el movimiento lento sin bloquear al servidor web.

| Parámetro | Valor |
|-----------|-------|
| Pin servo | GPIO10 |
| PWM | LEDC TIMER_0 / CH_0, 50 Hz, 16 bit |
| Velocidad abre / cierra | 48 / 52 (1500 µs = stop) |
| Recorrido completo | ~10.3 s (recalibrado) |
| Patrón | Cola FreeRTOS + tarea consumidora |

**Conceptos clave:** servo de rotación continua, control en lazo abierto por tiempo, patrón cola + tarea (event-driven), desacople temporal pedir ≠ ejecutar.

---

### Agenda horaria — Scheduler con SNTP

**Archivos:** `wifi_app.c`, `http_server.c`

La cortina puede programarse para abrir o cerrar a una **hora y días específicos**. Cada registro guarda en NVS `hora · minuto · días · apertura objetivo`. Una tarea compara periódicamente la hora real (obtenida por **SNTP**) contra los registros y, al coincidir, mueve la cortina al porcentaje programado.

| Parámetro | Valor |
|-----------|-------|
| Registros disponibles | 10 |
| Persistencia | NVS (`reg01`..`reg10`) |
| Formato | `HHMMdddddddOOO` (hora, min, 7 días, apertura) |
| Hora | SNTP (`0.co.pool.ntp.org`) |
| Zona horaria | `COT5` (UTC-5, sin DST) |

**Conceptos clave:** sincronización de hora por SNTP, zona horaria POSIX, almacenamiento persistente en NVS, tarea de comparación periódica (polling temporizado).

---

### Ventilador proporcional — PWM vía L298N

**Archivos:** `fan.c`, `climate.c`

El ventilador de 12 V se maneja con un **puente H L298N** alimentado por fuente externa; el ESP32 solo entrega la señal PWM de control (ENB). La velocidad es **proporcional a la temperatura**: por debajo del setpoint el fan está apagado, entre el setpoint y el máximo sube linealmente, y por encima va a full. Se aplica *kick-start* al arrancar desde reposo.

| Parámetro | Valor |
|-----------|-------|
| Pin (ENB) | GPIO11 |
| PWM | LEDC TIMER_1 / CH_1, 1 kHz, 10 bit |
| Driver de potencia | L298N (canal B) |
| Umbral de arranque | ~28 % (kick-start) |
| Velocidad mínima de giro | ~14 % (stall) |

**Conceptos clave:** puente H y aislamiento de potencia, límite de conmutación del L298N (PWM a 1 kHz, no 25 kHz), control proporcional, kick-start por par de arranque.

---

### Clima — Sensor DHT22 + alarma

**Archivos:** `dht22.c`, `climate.c`, `alarm_led.c`

Una tarea lee la temperatura y humedad del **DHT22** (driver bit-bang con timing por timer de hardware) cada 2 s. Si la temperatura supera el máximo configurado, activa el **LED de alarma** que parpadea a 1 Hz. Los umbrales (`desired` / `max`) se configuran desde la web.

| Parámetro | Valor |
|-----------|-------|
| Pin DHT22 | GPIO4 (one-wire) |
| Pin LED alarma | GPIO3 |
| Parpadeo alarma | 1 Hz (500 ms ON / 500 ms OFF) |
| Periodo de muestreo | 2 s |
| Protocolo sensor | Bit-bang (40 bits + checksum) |

**Conceptos clave:** protocolo one-wire del DHT22, bit-bang con `esp_timer_get_time` y `vTaskSuspendAll`, alarma con flag + tarea, control de histéresis.

---

### Iluminación RGB

**Archivos:** `library_led_c.c`

LED RGB de ánodo/cátodo común controlado por **tres canales PWM** (LEDC), con color por componentes y brillo global. La librería convierte porcentajes de brillo a duty respetando la resolución del timer.

| Parámetro | Valor |
|-----------|-------|
| Pines R / G / B | GPIO18 / GPIO19 / GPIO20 |
| PWM | LEDC TIMER_2 / CH_2-4 |
| Resolución | 13 bit |
| Control | Color (R,G,B) + brillo |

**Conceptos clave:** PWM multicanal, reparto de timers LEDC sin conflicto, mapeo porcentaje → duty.

---

### Conectividad — WiFi APSTA + Servidor HTTP

**Archivos:** `wifi_app.c`, `http_server.c`

El ESP32 corre en modo **APSTA**: crea su propio punto de acceso para control directo y, simultáneamente, se conecta a un router como estación para acceder a internet (necesario para SNTP). Sirve la interfaz web embebida en flash y expone **endpoints JSON** que la web consume.

| Endpoint | Método | Descripción |
|----------|--------|-------------|
| `/` , `/app.js` , `/app.css` | GET | Interfaz web embebida |
| `/curtain.json` | POST | Mueve la cortina a un porcentaje |
| `/fan.json` | POST | Fija la velocidad del ventilador |
| `/tempconfig.json` | POST | Configura umbrales de temperatura |
| `/dhtSensor.json` | GET | Devuelve temperatura y humedad |
| `/regchange.json` / `/regerase.json` | POST | Crea / borra registros de agenda |
| `/readreg.json` | GET | Lista los registros programados |

| Parámetro | Valor |
|-----------|-------|
| Modo WiFi | APSTA (`WIFI_MODE_APSTA`) |
| SoftAP | `ESP32_AP_VICTOR_test` → `192.168.0.1` |
| Servidor | `esp_http_server`, puerto 80 |
| Stack TCP/IP | LwIP |

**Conceptos clave:** modo APSTA (SoftAP + STA simultáneos), servidor HTTP embebido, registro de URI handlers, intercambio de datos con JSON (cJSON), servicio de hora SNTP.

---

## Arquitectura de tiempo real

| Tarea | Estilo | Función |
|-------|--------|---------|
| `persiana_task` | Event-driven (cola) | Ejecuta el movimiento de la cortina |
| `climate_task` | Polling temporizado (2 s) | Lee DHT22, controla alarma y fan |
| `alarm_led_task` | Polling temporizado (500 ms) | Parpadeo de la alarma a 1 Hz |
| `task_compare_hour...` | Polling temporizado (30 s) | Dispara la agenda horaria |
| `wifi_app_task` | Event-driven (cola) | Gestión de eventos WiFi |
| `http_server` | Event-driven | Atiende las peticiones web |

---

## Stack tecnológico

| Herramienta | Uso |
|-------------|-----|
| ESP-IDF v5.x | Framework principal |
| FreeRTOS | Multitarea y temporización |
| LEDC | Generación de PWM (servo, fan, RGB) |
| esp_http_server | Servidor web embebido |
| LwIP | Stack TCP/IP |
| SNTP | Sincronización de hora |
| NVS | Almacenamiento persistente de registros |
| L298N | Puente H para el ventilador 12 V |
| VS Code + ESP-IDF Extension | Entorno de desarrollo |

---

## Compilar y flashear

```bash
# Configurar target
idf.py set-target esp32c6

# Compilar, flashear y monitorear
idf.py -p COM<X> flash monitor
```

Para salir del monitor: `Ctrl + ]`

**Acceso a la interfaz web (modo AP):** conectarse a la red `ESP32_AP_VICTOR_test` y abrir `192.168.0.1` en el navegador.

---

## Autor

**Yeison Dénnir Termal Cuastumal**
Ingeniería Electrónica — Universidad Nacional de Colombia · 2026
[GitHub](https://github.com/DENCODE31)


---

## Estado del proyecto

**COMPLETADO** — Semestre 2026-1 cerrado.

- Fecha cierre: 2026-06-18
- Materia: STR (Sistemas Tiempo Real)
- Entrega: aprobada
- Estado código: funcional, archivado