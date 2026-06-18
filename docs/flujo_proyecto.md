# Flujo completo del proyecto — STR 2026

Explicación paso a paso de todo el código, pensada para sustentar.

---

## 1. Arranque (`main.c` → `app_main`)

El orden de inicialización importa: primero lo básico, después lo que depende de eso.

```
1. nvs_flash_init()      → memoria persistente (registros, credenciales WiFi)
2. init_obtain_time()    → marca el estado de SNTP como "no sincronizado"
3. servo_init()          → PWM del servo listo
4. persiana_init()       → cola + tarea de la cortina
5. alarm_led_init()      → GPIO + tarea del LED de alarma
6. fan_init()            → PWM del ventilador listo
7. climate_init()        → DHT22 + tarea de clima (usa alarma y fan, por eso van antes)
8. wifi_app_start()      → arranca WiFi, servidor HTTP y scheduler horario
```

**Idea clave:** cada periférico se inicializa con su propia función `*_init()`; `app_main` solo las llama en orden y lanza WiFi al final.

---

## 2. Cortina (`servo.c` + `persiana.c`)

### `servo.c` — el músculo
- `servo_init()`: configura LEDC (TIMER_0/CH_0, 50 Hz) en GPIO10.
- `servo_set_percent()`: convierte un % a ancho de pulso. Como es un servo de **rotación continua**, el pulso fija **velocidad**, no posición: 48 abre, 52 cierra, 50 detiene.

### `persiana.c` — el cerebro
- `persiana_set(%)`: **productor** — valida y mete el destino en una cola, vuelve al instante.
- `persiana_task`: **consumidor** — duerme en la cola; al llegar un destino calcula el tiempo de giro (`|Δ| × T_full / 100`), mueve el servo ese tiempo y lo frena.
- Convención: 0 % = cerrada, 100 % = abierta. La posición se estima por tiempo (lazo abierto).

**Flujo:** web → `persiana_set(60)` → cola → tarea mueve 6 s → frena → posición = 60 %.

---

## 3. Ventilador (`fan.c`)

- `fan_init()`: LEDC TIMER_1/CH_1, 1 kHz, 10 bit, en GPIO11 (ENB del L298N).
- `fan_set_speed(%)`: clamp 0–100 → `duty = % × 1023 / 100` → aplica. El duty **es** la velocidad.
- El L298N traduce la señal de control de 3.3 V a la potencia de 12 V del fan.

**Por qué 1 kHz:** el L298N conmuta lento; a 25 kHz no entregaba par. A 1 kHz arranca desde ~28 %.

---

## 4. LED de alarma (`alarm_led.c`)

- `alarm_led_init()`: GPIO3 como salida + lanza `alarm_led_task`.
- `alarm_led_set(bool)`: solo cambia un flag `alarm_on` (rápido).
- `alarm_led_task`: si `alarm_on` → parpadea cada 500 ms (1 Hz); si no → apagado.

**Patrón:** flag + tarea. Quien detecta sobrecalentamiento solo levanta el flag; la tarea hace el parpadeo.

---

## 5. Clima (`dht22.c` + `climate.c`)

### `dht22.c` — leer el sensor
- Protocolo one-wire: el MCU baja la línea >1 ms, el sensor responde 40 bits.
- Se miden los anchos de pulso con el timer de hardware; >35 µs = '1', corto = '0'.
- `vTaskSuspendAll()` durante la lectura para que el timing no se corrompa.
- Verifica checksum y devuelve temperatura + humedad.

### `climate.c` — el control
- `climate_task` cada 2 s: lee el DHT22 (o un valor simulado), y con la temperatura:
  - **Alarma:** `alarm_led_set(temp > max)`.
  - **Ventilador proporcional:** debajo de `desired` → 0 %; entre `desired` y `max` → sube lineal; arriba de `max` → 100 %. Kick-start al arrancar desde reposo.
- `climate_set_config(desired, max)`: la web fija los umbrales.
- `climate_get_temp/hum`: la web los lee.

---

## 6. Agenda horaria (`wifi_app.c`)

- Cada registro guarda en NVS: `hora · minuto · 7 días · apertura` (formato `HHMMdddddddOOO`).
- `task_compare_hour_to_execute_action` cada 30 s: lee la hora real (SNTP) y la compara con cada registro.
- Si el día y la hora coinciden → `persiana_set(opening)` mueve la cortina sola.
- La hora viene de **SNTP** con zona horaria `COT5` (UTC-5).

---

## 7. Conectividad (`wifi_app.c` + `http_server.c`)

### WiFi
- Modo **APSTA**: crea su red (`ESP32_AP_VICTOR_test`, 192.168.0.1) **y** se conecta a un router para tener internet (SNTP).

### Servidor HTTP
- Sirve la página web embebida en flash.
- Registra **URI handlers**: cada URL apunta a una función C.
- Flujo de un comando: navegador → `POST /fan.json {speed:70}` → handler parsea JSON → `fan_set_speed(70)`.

| Endpoint | Acción |
|----------|--------|
| `/curtain.json` | `persiana_set()` |
| `/fan.json` | `fan_set_speed()` |
| `/tempconfig.json` | `climate_set_config()` |
| `/dhtSensor.json` | lee temp/hum |
| `/regchange.json` / `/regerase.json` | guarda/borra registros |
| `/readreg.json` | lista registros |

---

## 8. Mapa de tareas (tiempo real)

| Tarea | Tipo | Despierta cuando... |
|-------|------|---------------------|
| `persiana_task` | event-driven | llega un comando a la cola |
| `climate_task` | polling 2 s | pasan 2 segundos |
| `alarm_led_task` | polling 500 ms | toca cambiar el LED |
| `task_compare_hour` | polling 30 s | toca revisar la hora |
| `wifi_app_task` | event-driven | hay un evento WiFi |
| `http_server` | event-driven | llega una petición web |

**Resumen:** las tareas de actuadores son **event-driven** (duermen hasta que hay trabajo) y las de sensado/agenda son **polling temporizado** (revisan cada cierto tiempo). FreeRTOS reparte la CPU entre todas.


---

## Estado del proyecto

**COMPLETADO** — Semestre 2026-1 cerrado.

- Fecha cierre: 2026-06-18
- Materia: STR (Sistemas Tiempo Real)
- Entrega: aprobada
- Estado código: funcional, archivado