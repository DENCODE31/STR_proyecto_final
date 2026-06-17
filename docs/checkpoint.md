# Checkpoint — retomar mañana

Última sesión: 2026-06-15

## SIN PLACA hasta martes 2026-06-16
No hay hardware físico. Solo se valida con `idf.py build` (tipos/linker/prototipos). Bring-up físico + DHT22 real + convención cortina → el martes.

## Dónde quedamos
Backend en modo aprendizaje (yo escribo el código línea por línea para sustentarlo).
Frontend web ya está (neumorfismo/liquid glass, cortina de un paño que se recoge a la derecha).

**Plan por fases:** 0 infra ✅ · 1 servo ✅ (código, falta prueba física) · 2 fan · 3 DHT22 · 4 control proporcional + alarma · 5 RGB · 6 scheduler cortina · 7 AP config + NVS

## Hecho HOY (2026-06-15)
- `wifi_app.c`: comentadas las 4 líneas de `rgb_led` del curso viejo (include + 3 callbacks de estado). Reactivar en Fase 5 con `library_led_c`.
- `main.c`: bloque bring-up servo (barrido 0→50→100→0 con delay 1s entre cada paso).
- `main/CMakeLists.txt`: `servo.c` agregado a SRCS.
- `http_server.c`: endpoint `/curtain.json` (POST) → handler `http_server_curtain_json_handler` (lee body, parsea JSON, saca `opening`, clamp 0..100, `servo_set_percent`) + registro URI.
- Compila limpio.
- `docs/sustentacion.md`: 3 secciones nuevas (endpoint/desacople, registro URI, resumen Fase 1).

## Hecho
- `main/peripherals.h` → mapa de pines: DHT22=GPIO4, Servo=GPIO10, Fan=GPIO11, RGB=18/19/20, Alarma=GPIO3
- `main/servo.h` → prototipos `servo_init()`, `servo_set_percent(uint8_t)`
- `main/servo.c` → LEDC TIMER_0 / CH_0, 50 Hz, 16-bit. Bugs corregidos (SERVO_GPIO, resolución consistente)
- `main/main.c` → includes de servo + FreeRTOS ya puestos

## Pendiente para arrancar la próxima sesión (en orden)

### Software-only (se puede AHORA, sin placa)
1. **Fase 2 — ventilador.** Crear `fan.h`/`fan.c` (driver LEDC TIMER_1/CH_1 @ 25 kHz, Fan=GPIO11). Calcado del patrón servo. Luego endpoint `/fan.json` {mode, speed} en `http_server.c`, mismo molde que `/curtain.json`.
2. **Fase 6 — scheduler cortina** (alternativa: pura lógica, buena para sustentar). 8 slots horarios usando SNTP; cada slot llama `servo_set_percent`. No necesita hardware.
3. **Fase 4 — control proporcional + alarma.** Máquina de estados: lee temp, ajusta fan proporcional, enciende alarma si T>T_max.

### Requiere placa (martes 2026-06-16)
- Flashear todo lo acumulado: `idf.py build flash monitor`.
- Bring-up servo: confirmar barrido físico 0→50→100→0.
- Probar `/curtain.json` desde navegador → ver servo moverse.
- Definir convención cortina (0%=cerrada/abierta) según montaje mecánico real.
- Fase 3 DHT22: reemplazar temp hardcodeada (30.1) por sensor real (GPIO4).

## Notas técnicas
- Reparto LEDC para no chocar: Servo TIMER_0/CH_0 (50 Hz) · Fan TIMER_1/CH_1 (25 kHz) · RGB TIMER_2/CH_2-4 (~5 kHz)
- Endpoints nuevos que el frontend ya llama y faltan en firmware: `/curtain.json`, `/fan.json`, `/tempconfig.json`, `/rgb.json`, `/apconfig.json`
- `dhtSensor.json` hoy devuelve temp hardcodeada (30.1) → reemplazar con DHT22 real en Fase 3
- Frases de defensa acumuladas en `docs/sustentacion.md`

## Detalle menor
- `servo.c` línea ~55: comentario dice "0..8191" pero ahora es 0..65535 (16-bit). Cosmético.
