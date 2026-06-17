# Frases clave para la sustentación — STR 2026

Banco de respuestas listas para defender el proyecto. Cada una es directa y técnica.

---

## LEDC y control de servo

> "Uso LEDC porque es el generador de PWM por hardware del ESP32; el servo se posiciona según el ancho de pulso de una señal PWM de 50 Hz, así que LEDC genera esa señal sin consumir CPU."

**Apoyo:**
- LEDC (LED Controller) = periférico de PWM general (LEDs, servos, fans, buzzers).
- Servo se controla por **ancho de pulso**: 0.5 ms → 0°, 1.5 ms → 90°, 2.5 ms → 180°. Período fijo 20 ms (50 Hz).
- Alternativa MCPWM existe (para motores con puente H, dead-time), pero es innecesaria aquí.
- LEDC = timer (frecuencia + resolución) + canal (vincula GPIO y controla duty).
- Resolución 13 bits → duty 0–8191. `duty = (pulso_us × 8191) / 20000`.

## Reparto de recursos LEDC (evitar conflictos)

> "Servo, ventilador y RGB usan LEDC, así que reparto timers y canales distintos para que no interfieran: cada uno con su frecuencia propia."

| Periférico | Timer | Canal | Frecuencia |
|---|---|---|---|
| Servo | TIMER_0 | CH_0 | 50 Hz |
| Ventilador | TIMER_1 | CH_1 | 25 kHz |
| RGB | TIMER_2 | CH_2/3/4 | ~5 kHz |

## Centralización de pines (peripherals.h)

> "Centralizo los pines en un solo header para separar la configuración de hardware de la lógica: si cambio de protoboard o de placa, modifico un solo archivo."

**Apoyo:** un GPIO = un solo periférico (compartir pin = conflicto eléctrico, salida indefinida).

## Separación header (.h) / implementación (.c) — HAL

> "Separo header e implementación para exponer una interfaz limpia: el resto del firmware solo conoce *qué* puede pedirle al servo, no *cómo* lo hace. Eso es un HAL — capa de abstracción de hardware."

**Apoyo:**
- `.h` = interfaz pública (prototipos = QUÉ hace). `.c` = implementación privada (CÓMO lo hace).
- Quien usa el driver hace `#include "servo.h"` y llama `servo_set_percent(60)` sin saber de LEDC/duty (abstracción).
- Si cambio el hardware (otro servo/motor), reescribo el `.c` y el `.h` queda igual → el resto del firmware no se entera (modularidad).
- El include guard permite incluir el header en muchos archivos sin duplicar declaraciones.

## Configuración LEDC en dos pasos (timer + canal)

> "Configuro LEDC en dos pasos: el timer fija la frecuencia de 50 Hz y la resolución de 13 bits; el canal vincula ese timer al GPIO del servo. Luego solo cambio el duty para mover el servo."

**Apoyo:**
- Patrón ESP-IDF: llenar una struct de config (`ledc_timer_config_t`, `ledc_channel_config_t`) y aplicarla con su función (`ledc_timer_config`, `ledc_channel_config`).
- `freq_hz = 50` → período 20 ms. `duty_resolution = 13 bit` → duty 0..8191. `clk_cfg = LEDC_AUTO_CLK` → IDF elige el reloj fuente.
- `LEDC_LOW_SPEED_MODE`: el ESP32-C6 solo tiene modo low-speed.
- El canal conecta un GPIO físico con un timer; `hpoint = 0` = el pulso sube al inicio del período.

## Conversión porcentaje → pulso → duty (servo_set_percent)

> "Hago dos conversiones: mapeo lineal del porcentaje al ancho de pulso (0.5–2.5 ms) con regla de tres, y luego paso ese pulso a duty según la resolución de 13 bits. Multiplico antes de dividir para no perder precisión en la división entera, y aplico con set_duty + update_duty."

**Apoyo:**
- Saturación `if (percent > 100) percent = 100;` = defensa ante datos malos de la web.
- Mapeo: `pulse = 500 + 2000 * percent / 100` → 0%=500 µs, 50%=1500 µs, 100%=2500 µs.
- **Multiplicar antes de dividir**: en C la división entera trunca; `percent/100` daría 0. Multiplicar primero conserva precisión.
- `duty = pulse_us * 8191 / 20000`. `(1 << 13) - 1 = 8191` (corrimiento de bits = potencia de 2).
- LEDC necesita doble paso: `ledc_set_duty()` carga + `ledc_update_duty()` activa.

## Resolución del timer = constante del cálculo de duty

> "La resolución del timer y el cálculo del duty máximo deben usar la misma constante; si no, el duty queda desfasado y la salida es incorrecta."

**Apoyo:**
- En ESP-IDF el enum `LEDC_TIMER_13_BIT` vale 13 numéricamente, así que sirve en `.duty_resolution` y también en `(1 << SERVO_RESOLUTION) - 1`.
- Usar el mismo `#define` en ambos lados = imposible desincronizarlos (cambio un solo lugar).
- Bug típico: timer en 16 bits pero duty calculado con `(1 << 13)` → pulso ~8× menor, servo no posiciona bien.
- ¿Por qué 13 bits y no más? A 50 Hz, 13 bits (8191 pasos) ya da resolución de sobra para el servo (paso ≈ 0.02° equivalente); más bits exigen mayor reloj fuente sin beneficio práctico.

## Endpoint /curtain.json — desacople UI ↔ actuador

> "El endpoint desacopla la interfaz del actuador: la web no sabe de PWM ni de duty, solo manda un porcentaje; el firmware lo traduce a movimiento. Si mañana cambio el servo por un motor paso a paso, la web queda igual — solo reescribo el driver."

**Apoyo:**
- Flujo: navegador `POST /curtain.json {opening:"60"}` → handler matchea la URL → parsea JSON → `servo_set_percent(60)` → PWM → cortina al 60%.
- Sin handler, el ESP32 responde 404 y el servo nunca se entera: la cortina no se mueve desde la web.
- Mismo `servo_set_percent` lo reusa el scheduler horario (Fase 6) → una sola ruta hacia el actuador, sin duplicar lógica.
- `HTTP_POST` y no GET: los datos van en el body, no en la URL.
- Clamp 0..100 en el handler = nunca confiar en el input del navegador (validación en el borde).

## Registro de URI handlers — cómo el servidor sabe a quién llamar

> "El servidor HTTP es como una recepcionista: tiene una lista de URLs y a qué función mandar cada una. Registrar el handler es anotar en esa lista: 'cuando llegue un POST a /curtain.json, llamá a esta función'. Sin registrarlo, el servidor no conoce la URL y responde 404."

**En palabras simples:**

- Escribir el handler (la función) no alcanza: es como tener un empleado pero no ponerlo en la lista de quién atiende qué.
- `httpd_uri_t` = la ficha que dice 3 cosas: **qué URL** (`.uri`), **qué método** (`.method`), **qué función la atiende** (`.handler`).
- `httpd_register_uri_handler()` = entregar esa ficha al servidor para que la agregue a su lista.
- Cuando llega un pedido del navegador, el servidor compara la URL con su lista y llama a la función que coincide.

**Por qué POST y no GET:**

- GET pide datos, lleva todo en la URL (`/pagina?x=1`). No tiene cuerpo.
- POST envía datos en el **cuerpo** (body) del mensaje. La cortina manda `{opening:"60"}` en el body → necesita POST.

**Cómo el handler lee el dato (3 pasos):**

1. Pregunta el tamaño del cuerpo (header `Content-Length`) y reserva memoria de ese tamaño.
2. Recibe el cuerpo (`httpd_req_recv`) y lo cierra como texto con `'\0'`.
3. Convierte ese texto en un árbol JSON (`cJSON_Parse`) del que saca el campo `opening`.

## Resumen Fase 1 — el viaje completo de un movimiento de cortina

> "Cuando muevo el slider en la web, el navegador manda un mensaje al ESP32 con el porcentaje. El servidor reconoce la dirección /curtain.json, llama a mi función, esa función saca el número, lo limita entre 0 y 100, y se lo pasa al servo. Todo eso pasa en milisegundos."

**Paso a paso, sin tecnicismos:**

1. **Web:** muevo el slider a 60% → el navegador envía `POST /curtain.json` con `{opening:"60"}`.
2. **Recepción:** el servidor mira su lista de direcciones, encuentra `/curtain.json` y llama a mi handler.
3. **Lectura:** el handler lee el mensaje y saca el `60`.
4. **Seguridad:** lo recorta a 0..100 por si llega un valor raro.
5. **Acción:** llama a `servo_set_percent(60)` → el servo gira → la cortina queda al 60%.
6. **Respuesta:** el ESP32 le avisa al navegador "listo" y cierra la conexión.

**Por qué está bien diseñado:**

- La web solo manda un número, no sabe nada de servos ni de PWM (cada parte hace su trabajo).
- La misma función `servo_set_percent` la usará después el reloj automático (Fase 6) → no repito código.
- Valido el dato antes de mover el motor → el hardware nunca recibe basura.

---

## Cierre Fase 1 — control manual de la cortina

### Qué se logró

La cortina ya se controla desde la página web. El usuario mueve un slider y el servo posiciona la cortina en ese porcentaje, en tiempo real. Quedó armado el camino completo: **interfaz web → servidor HTTP → driver del servo → movimiento físico**.

### Las 4 piezas que lo hacen posible

| Pieza | Archivo | Rol |
|---|---|---|
| Driver del servo | `servo.c` / `servo.h` | Traduce un porcentaje (0-100) a señal PWM de 50 Hz (HAL) |
| Bring-up | `main.c` | Barrido de prueba 0→50→100→0 que valida el hardware al arrancar |
| Endpoint | `http_server.c` | Recibe el porcentaje desde la web y llama al driver |
| Registro de URL | `http_server.c` | Conecta la dirección `/curtain.json` con su función |

### Decisiones de ingeniería (para defender)

- **Capas separadas:** la web no sabe de PWM, solo manda un número. El driver no sabe de la web, solo recibe un porcentaje. Cada parte cambia sin romper la otra.
- **Validación en el borde:** el porcentaje se recorta a 0..100 antes de tocar el motor → el hardware nunca recibe un valor inválido.
- **Sin código repetido:** `servo_set_percent()` es la única puerta al servo; mañana el scheduler horario (Fase 6) usará exactamente la misma función.
- **Validación incremental:** sin placa física, el `idf.py build` confirma tipos, prototipos y enlazado; el movimiento real se prueba con el hardware.

### Conclusión

Fase 1 demuestra el patrón base de todo el proyecto: **un periférico se controla con un driver propio (HAL) y se expone a la web mediante un endpoint que valida la entrada**. Las fases siguientes (ventilador, RGB, alarma) repiten este mismo molde, lo que hace el sistema predecible, modular y fácil de mantener.

---

## Fase 2 — Persiana asíncrona (patrón cola + tarea)

> "`persiana_set()` no mueve el motor: solo encola el destino y vuelve al instante. Una tarea dedicada hace el trabajo lento en segundo plano, así quien la llama nunca se bloquea."

### Apoyo

- **El problema:** mover la persiana toma ~6.8 s (servo de rotación continua, control por tiempo). Si la función moviera el motor directo, congelaría 6.8 s a quien la llame (servidor web, scheduler).
- **La solución (productor-consumidor):** `persiana_set()` es el *productor* — mete el destino en una cola y retorna en microsegundos. `persiana_task` es el *consumidor* — duerme en `xQueueReceive` hasta que llega un destino, mueve el servo y hace el `vTaskDelay` ahí adentro, aislado.
- **Por qué importa en tiempo real:** la web responde al instante aunque la persiana siga moviéndose; el sistema nunca queda bloqueado esperando un actuador lento. Es desacoplamiento temporal: pedir ≠ ejecutar.
- **El delay vive en un solo lugar:** solo la tarea se bloquea con `vTaskDelay`; el resto del sistema (otras tareas) sigue corriendo gracias al planificador de FreeRTOS.

---

## Fase 2 — Las 4 piezas del módulo `persiana`

> "La persiana es un servo de rotación continua: no posiciona por ángulo, gira mientras le mando pulso. Por eso controlo la apertura por TIEMPO de giro (lazo abierto), no por ángulo."

### Apoyo — el modelo físico

- El servo recibe siempre 50 Hz. El ancho de pulso fija velocidad y sentido, no posición: `48` abre lento, `52` cierra lento, `50` (1500 µs) lo detiene.
- Caractericé en hardware el recorrido completo: cerrada→abierta tarda **6780 ms** a esa velocidad (`PERSIANA_T_FULL_MS`).
- Posición estimada por regla de tres: para moverse `|Δ|%` espero `|Δ| × 6780 / 100` ms, luego freno. Guardo la posición en `persiana_pos`.

### `persiana_task` — el consumidor

> "La tarea duerme en la cola sin gastar CPU hasta que llega un destino; ahí mueve el servo, espera el tiempo proporcional y lo frena."

- `xQueueReceive(..., portMAX_DELAY)` bloquea la tarea sin consumir CPU hasta que haya un comando.
- `int delta = (int)target - (int)persiana_pos;` — fuerzo `int` a propósito: si restara en `uint8_t` y el destino fuera menor, habría underflow a un número gigante.
- El signo de `delta` decide el sentido: positivo = abrir, negativo = cerrar. `abs(delta)` da el tiempo.
- El `vTaskDelay` vive **solo aquí dentro**; ninguna otra parte del sistema se bloquea mientras la persiana se mueve.

### `persiana_init` — el arranque

> "Init crea la cola, deja el servo detenido y lanza la tarea de control."

- `xQueueCreate(5, sizeof(uint8_t))` — buffer de hasta 5 destinos de 1 byte; absorbe comandos rápidos sin perderlos.
- `servo_set_percent(PERSIANA_STOP)` — estado seguro al boot: la persiana no se mueve sola.
- `xTaskCreate(...)` sin fijar core → corre en el core 0. (En el ESP32-C6, single-core, fijar al core 1 provoca un assert y boot-loop.)

### `persiana_set` — el productor (la pieza clave del patrón)

> "`persiana_set` no mueve el motor: valida el porcentaje, lo encola y vuelve al instante. El trabajo lento lo hace la tarea."

- Recorta `percent > 100` antes de encolar → validación en el borde: basura nunca entra a la cola ni llega al motor.
- `xQueueSend(...)` entrega el destino a la tarea y retorna en microsegundos → el servidor web o el scheduler nunca se quedan esperando los 6.8 s del movimiento.

### `persiana_get_pos` — lectura de estado

> "Devuelve la posición estimada actual; la web la usa para mostrar dónde está la persiana sin preguntarle al hardware."

---

## LED de alarma — Interfaz del módulo (`alarm_led.h`)

> "El LED de alarma es una salida digital simple: lo declaro como un módulo propio con su header, igual que el resto de periféricos. El header expone solo qué puede pedírsele al LED, no cómo parpadea."

### Apoyo — diseño del periférico

- El LED de alarma (GPIO3, enciende con nivel alto) parpadea a **1 Hz** cuando la temperatura supera el máximo, y queda apagado si no hay alarma.
- Es una **salida GPIO digital**, no PWM: no consume timer ni canal LEDC → cero conflicto con servo, ventilador y RGB.
- **Por qué 1 Hz por tarea y no por timer de hardware:** 1 Hz no exige precisión dura; una tarea con `vTaskDelay` de 500 ms (500 encendido + 500 apagado = período de 1 s) sobra. Es consistente con el patrón de la persiana y fácil de defender.

### Las 3 funciones del header

> "Mismo molde que mis otros módulos: init, set y get. Init configura el pin y lanza la tarea de parpadeo; set activa o apaga la alarma; get devuelve el estado actual."

| Función | Rol |
|---|---|
| `alarm_led_init(void)` | Configura GPIO3 como salida y lanza la tarea de parpadeo |
| `alarm_led_set(bool on)` | Activa/desactiva la alarma (la tarea arranca o detiene el parpadeo) |
| `alarm_led_get(void)` | Devuelve el estado actual de la alarma |

- `#ifndef / #define / #endif` → include guard: permite incluir el header en muchos archivos sin duplicar declaraciones.
- `#include <stdbool.h>` → C no trae el tipo `bool` nativo (a diferencia de C++); este header lo aporta.
- La decisión de cuándo sonar la alarma (lógica `T > T_max → alarm_led_set(true)`) vive fuera del driver: el módulo solo sabe encender/apagar/parpadear, no decide cuándo. Separación de responsabilidades.

---

## LED de alarma — Las 4 funciones del módulo (`alarm_led.c`)

> "El módulo se divide en cuatro funciones: una tarea que parpadea, un init que prepara el hardware, y un set/get que solo tocan un flag. El trabajo lento lo hace la tarea; pedir es instantáneo."

### `alarm_led_task` — el que parpadea

> "Es una tarea de FreeRTOS que corre sola en segundo plano. Vigila el estado de la alarma: si está activa, prende y apaga el LED cada 500 ms, lo que da 1 Hz; si no, lo deja apagado."

- **Cómo está formado:** un `while(1)` infinito con un `if/else`. Rama activa: prende, espera 500 ms, apaga, espera 500 ms (período de 1 s = 1 Hz). Rama inactiva: apaga y espera, sin quemar CPU.

### `alarm_led_init` — el que prepara

> "Alista el LED al arrancar: configura el pin como salida, lo deja apagado y lanza la tarea de parpadeo. Se llama una sola vez desde main."

- **Cómo está formado:** llena una struct `gpio_config_t` (qué pin, modo salida, sin pull-up/down, sin interrupción), la aplica con `gpio_config()`, pone el pin en 0 (estado seguro al boot) y crea la tarea con `xTaskCreate`.
- `pin_bit_mask = (1ULL << ALARM_LED_GPIO)` → máscara de bits que selecciona solo el GPIO3. `ULL` (64 bits) porque el número de pin puede pasar de 31.

### `alarm_led_set` — el interruptor

> "Enciende o apaga la alarma sin tocar el LED directamente: solo cambia un flag. La tarea es la que reacciona a ese flag y parpadea."

- **Cómo está formado:** una línea, `alarm_on = on;`. Lo llamará la lógica que detecte que la temperatura superó el máximo.

### `alarm_led_get` — la lectura de estado

> "Devuelve si la alarma está activa o no. La web lo usa para mostrar el estado sin preguntarle al hardware."

- **Cómo está formado:** una línea, `return alarm_on;`.

### Idea clave para defender

- `set` y `get` solo tocan un flag → retornan en microsegundos. El trabajo lento (parpadeo con `vTaskDelay`) vive aislado en la tarea. Es el mismo desacople de la persiana: **pedir ≠ ejecutar**.
- El flag `alarm_on` es `static volatile`: `static` lo hace privado del archivo (encapsulado); `volatile` evita que el compilador lo cachee, porque lo escriben y leen desde contextos distintos (la tarea y `alarm_led_set`).

---

## Ventilador — Driver L298N + PWM (`fan.c`)

> "El ventilador es de 12 V, así que el ESP32 no puede alimentarlo directo: solo entrega 3.3 V en señales chiquitas. Uso un L298N (puente H) como intermediario de potencia: el ESP manda una señal PWM de control y el L298N conmuta los 12 V de una fuente externa hacia el fan."

### Por qué un L298N y no manejar el fan directo

- Un GPIO del ESP32-C6 da ~3.3 V y pocos mA — insuficiente para mover un motor de 12 V.
- El **L298N es un puente H doble**: cada canal conmuta una carga de potencia (hasta ~2 A) según señales lógicas de bajo nivel. Aísla la electrónica de control del motor.
- La fuente de 12 V alimenta el motor por el terminal VMS del L298N; el ESP solo aporta la señal de control. **GND común** entre ESP, L298N y fuente es obligatorio para que las señales tengan referencia.

### Cableado (canal B del L298N)

> "Uso el canal B del L298N: la salida OUT3/OUT4. La velocidad la controla el pin ENB con PWM, y el sentido de giro lo fijo por hardware con IN3 e IN4, porque el ventilador solo gira en un sentido."

| Señal L298N | Conexión | Función |
|---|---|---|
| ENB | GPIO11 (PWM) | velocidad del fan |
| IN3 | jumper a +5 V | sentido fijo |
| IN4 | jumper a GND | sentido fijo |
| OUT3 / OUT4 | terminales del fan | salida de potencia |
| VMS / GND | fuente 12 V externa | alimentación del motor |

- IN3/IN4 fijos (no a GPIO) → el fan gira un solo sentido, no malgasto pines del ESP.
- El jumper de ENB en la placa hay que **quitarlo**: si está puesto, ENB queda fijo en alto (full speed) y el PWM no controla nada.

### Por qué PWM a 1 kHz (y no 25 kHz) — límite de conmutación del L298N

> "Primero probé 25 kHz, por encima del rango audible, pero el ventilador solo arrancaba al 100%. El problema es que el L298N usa transistores bipolares que conmutan lento: a 25 kHz, con período de 40 µs, el puente pasa gran parte de cada ciclo en transición y nunca entrega voltaje pleno, así que el par es muy bajo. Bajé la frecuencia a 1 kHz y el ventilador arranca desde el 10%."

- El L298N no es un driver MOSFET rápido: su frecuencia de PWM recomendada es **baja (1–5 kHz)**, no decenas de kHz.
- A **25 kHz** los tiempos de subida/bajada del L298N (~µs) son comparables al período → voltaje efectivo bajo → poco par → solo arranca a 100%.
- A **1 kHz** (período 1 ms) el puente conmuta limpio: queda totalmente abierto/cerrado la mayor parte del ciclo → voltaje pleno → arranca desde ~10%.
- **Costo:** 1 kHz cae dentro del rango audible → un zumbido leve. Es el trade-off aceptado para que el ventilador funcione en todo el rango (un fan de enfriamiento puede zumbar un poco).
- **Lección de diseño:** la frecuencia de PWM no se elige solo por el ruido; debe respetar la velocidad de conmutación del driver de potencia. Un MOSFET driver sí soportaría 25 kHz inaudibles; el L298N no.

### Restricción clave: resolución vs frecuencia

> "La resolución del PWM no es libre: depende de la frecuencia. El LEDC necesita que frecuencia por 2 elevado a la resolución sea menor o igual que el reloj fuente de 80 MHz."

- Regla: `freq × 2^resolución ≤ 80 MHz`.
- A 25 kHz limitaba a 11 bits máx (`2^res ≤ 3200`); a 1 kHz el margen es enorme (`2^res ≤ 80000`, hasta 16 bits).
- Uso **10 bits** (1024 pasos): resolución de sobra para la velocidad y compatible con cualquiera de las dos frecuencias probadas.

### `fan_set_speed` — duty directo = velocidad

> "A diferencia del servo, el ventilador no mapea el porcentaje a un ancho de pulso: el duty del PWM es directamente la velocidad. 0% de duty = parado, 100% = máxima velocidad."

- El servo convierte %→µs porque controla **posición** (ancho de pulso). El fan controla **velocidad**, que es proporcional al duty → más simple.
- `duty = percentage × max_duty / 100` (con `max_duty = 1023`), multiplicando antes de dividir para no truncar.
- Clamp `percentage > 100` antes de calcular → validación en el borde.

### Reparto de recursos LEDC (sin chocar con el servo)

> "Servo y ventilador comparten el periférico LEDC, así que les asigno timer y canal distintos. El servo usa TIMER_0 / canal 0 a 50 Hz; el ventilador usa TIMER_1 / canal 1 a 1 kHz. Así cada uno tiene su frecuencia propia sin interferir."

### Nota de bring-up — caracterización del arranque

- Caractericé el **% mínimo de arranque desde reposo** con un barrido automático: la prueba lleva el fan a 0%, espera a que frene, y prueba un % cada vez más alto, registrando el primero que lo hace despegar.
- A **25 kHz solo arrancaba al 100%** (conmutación lenta del L298N). A **1 kHz** los dos umbrales medidos son: **arranque desde reposo ~28%** y **stall (giro mínimo) ~14%**. Confirma que la frecuencia era el cuello de botella, no el motor ni la fuente.
- El umbral de arranque (28%) es mayor que el de stall (14%) porque vencer la fricción estática desde parado cuesta más par que mantener el giro.
- Ventana útil de control: **14–100%**. Para el control proporcional (Fase 4) conviene un **kick-start**: si el fan está parado y se pide velocidad, arrancar con un empujón ≥28% (o 100% un instante) y luego mantener entre el piso (~18%, con margen sobre el stall) y 100% según la temperatura.

---

## Servidor HTTP — Registro de rutas (URI handlers)

> "El bloque de registros del servidor es como su agenda telefónica: una lista que dice, para cada dirección que puede pedir el navegador, qué función la atiende. Cuando llega un pedido, el servidor busca la dirección en esa lista y llama a la función que coincide."

### Por qué todos los registros están juntos y en ese lugar

- Están **dentro del `if (httpd_start(...) == ESP_OK)`**: el servidor tiene que existir antes de poder agregarle rutas. Si registrara una ruta antes de arrancar el servidor, no habría a quién agregársela.
- Se registran **una sola vez, al arrancar** el dispositivo. Después el servidor solo consulta la lista en cada pedido; no la reconstruye cada vez (sería desperdicio).
- Tenerlos agrupados en `http_server_configure()` centraliza el "mapa" del servidor: de un vistazo se ve todo lo que la web puede pedir.

### Cómo se registra una ruta (2 pasos)

> "Registrar una ruta son dos pasos: primero lleno una ficha que dice qué URL, qué método y qué función; después le entrego esa ficha al servidor para que la guarde en su lista."

1. **La ficha** — `httpd_uri_t`: tres campos clave.
   - `.uri` → la dirección (ej `/fan.json`). Es un nombre de ruta, **no un archivo en disco**.
   - `.method` → `HTTP_GET` (pedir datos) o `HTTP_POST` (enviar datos en el cuerpo).
   - `.handler` → la función en C que atiende esa ruta.
2. **Entregar la ficha** — `httpd_register_uri_handler(servidor, &ficha)`: agrega la ruta a la lista del servidor.

### Tipos de ruta que hay registradas

- **Archivos de la web** (GET): `/`, `/app.css`, `/app.js`, `/jquery...`, `/favicon.ico` → devuelven los archivos embebidos en el firmware (la página).
- **Acciones de control** (POST): `/curtain.json`, `/fan.json`, etc. → reciben un dato de la web y mueven un actuador.
- **Lectura de estado** (GET): `/dhtSensor.json` → la web pide y el firmware responde con datos (temperatura, humedad).
- **Sistema**: `/wifiConnect.json`, `/OTAupdate`, `/OTAstatus` → configuración de red y actualización de firmware.

### Detalle: el orden de registro no importa

> "El orden en que registro las rutas da igual: el servidor las guarda todas en su lista y, cuando llega un pedido, busca por coincidencia de dirección, no por orden. Por eso agregar una ruta nueva en cualquier punto del bloque funciona."

- La declaración de la ficha (`httpd_uri_t x = {...}`) y su registro (`httpd_register_uri_handler`) pueden estar en líneas separadas; lo que importa es que el registro ocurra antes de que el servidor empiece a atender. Aun así, conviene mantener cada ficha junto a su registro por legibilidad.
