# Hoja de Ruta (Roadmap): Controlador IR RGB con M5StickS3

Esta hoja de ruta desglosa paso a paso todas las tareas necesarias para desarrollar, probar y documentar los proyectos en **PlatformIO** sobre el **M5StickS3 (ESP32-S3)**.

---

## Fase 0: Validación del Entorno y "Hola Mundo" (`00-hola-mundo-sticks3`) ✅
Objetivo: Comprobar que PlatformIO compila y sube firmware al M5StickS3 correctamente, verificando la pantalla LCD (`135x240`), los botones físicos (`BtnA=G11`, `BtnB=G12`), la lectura de batería (`M5PM1`) y el Monitor Serie por USB-C.

- [x] **Paso 0.1 — Crear proyecto `00-hola-mundo-sticks3/platformio.ini`**
  - Configurar el entorno para `ESP32-S3-PICO-1-N8R8` (8MB Flash QIO, 8MB Octal PSRAM, USB CDC habilitado) con `M5Unified` y `M5GFX`.
- [x] **Paso 0.2 — Implementar `00-hola-mundo-sticks3/src/main.cpp`**
  - Inicializar `M5.begin()`, renderizar interfaz "Hola Mundo" sin parpadeos usando `M5Canvas`, mostrar nivel de batería, contador de pulsaciones con `BtnA`, cambio de color de tema con `BtnB` y logs por Monitor Serie (`115200`).
- [x] **Paso 0.3 — Compilar y subir al M5StickS3 físico**
  - Verificado en hardware real funcionando correctamente.

---

## Fase 1: Receptor IR NEC y Banco de Pruebas (`01-receptor-ir-nec`) ✅
Objetivo: Evaluar la recepción infrarroja en `GPIO 42` usando el periférico RMT oficial del M5StickS3 y una librería modular (`lib/IRNec`), para capturar y verificar los 24 botones reales del mando RGB.

- [x] **Paso 1.1 — Librería modular `01-receptor-ir-nec/lib/IRNec`**
  - Implementar decodificador puro `NecDecode` (cabecera `9ms/4.5ms`, repeat `9ms/2.25ms`, validación `count >= 33` y `cmd ^ ~cmd == 0xFF`, detección de NEC estándar vs extendido y conversión MSB/LSB).
  - Implementar clase `NecReceiver` sobre `driver/rmt_rx.h` (`GPIO 42`, `1 MHz`, re-armado automático tras cada trama, contadores `OK/RPT/ERR` y volcado RAW de pulsos).
- [x] **Paso 1.2 — Interfaz de Diagnóstico en Pantalla (`src/ui_rx.h` y `src/ui_rx.cpp`)**
  - Vista 1 (`[Ultimo]`): `Addr`, `Cmd`, `Raw (M5)`, `MSB Hex` y etiqueta `NEC-STD` / `NEC-EXT` / `REPEAT` / `NO NEC`.
  - Vista 2 (`[Historial]`): Últimos 5 códigos NEC válidos capturados.
  - Vista 3 (`[RAW Serial]`): Duraciones de cabecera y volcado automático de pulsos por Monitor Serie.
- [x] **Paso 1.3 — Aplicación Principal (`src/main.cpp`)**
  - Inicializar `M5.Speaker.end()` y `M5.Power.setExtOutput(true)`.
  - Imprimir línea `CSV` por cada botón capturado para construir la tabla real de los 24 botones.
- [x] **Paso 1.4 — Prueba con el mando físico de la bombilla RGB**
  - Mando de la bombilla (Magic Lighting) de 21 teclas capturado a `> 30 cm`: 19 de 21 teclas verificadas, `Address = 0x00` (NEC estándar, se muestra como `0xFF00` LSB / `0x00FF` MSB).
  - Faltan por capturar `1` (`0x0C`) y `200+` (`0x0D`).

> **Nota:** las etiquetas funcionales usadas al principio (On/Auto/Off, Speed±/Effect±/Bright±, LightYellow…) provenían del mapa genérico del mando "Magic Lighting". El mando real de la bombilla es un **"Practical Series II"** con otras funciones; los códigos NEC capturados siguen siendo válidos y las etiquetas se corrigieron en el **Paso 2.10**.

---

## Fase 1.5: Robustez de Recepción (`01-receptor-ir-nec`) ✅
Objetivo: Reducir los errores de decodificación observados en la primera captura (`OK=21 / RPT=64 / ERR=42`) recuperando tramas que llegaban con glitches o símbolos extra.

- [x] **Paso 1.5.1 — Filtro de glitches hardware a 2 µs** (`signal_range_min_ns`). El hardware del ESP32-S3 limita el filtro a ~3187 ns (`RMT_LL_MAX_FILTER_VALUE = 255` con reloj APB de 80 MHz): 100 µs hace que `rmt_receive()` falle con `ESP_ERR_INVALID_ARG` y el receptor no reciba nada. El resto del filtrado es por software.
- [x] **Paso 1.5.2 — Búsqueda de cabecera en cualquier posición del buffer** (ya no se asume `symbols[0]`).
- [x] **Paso 1.5.3 — Decodificación multi-trama por buffer** (trama + repeats concatenados, hasta 8 tramas).
- [x] **Paso 1.5.4 — Motivos de error explícitos**: `Sin cabecera NEC`, `Trama incompleta`, `Timing fuera de rango`, `Inverso de comando incorrecto`.
- [x] **Paso 1.5.5 — Tolerancias ±25 %** en cabecera/repeat y umbral de bit ajustado al punto medio (1125 µs).
- [x] **Paso 1.5.6 — Loop a `delay(1)`** y render desacoplado (máx. ~10 fps).
- [x] **Paso 1.5.7 — Re-capturar las 21 teclas** con el nuevo firmware y confirmar que `1` y `200+` aparecen.
  - Verificado: 21/21 teclas capturadas (`1 = 0x0C`, `200+ = 0x0D`) y los errores bajan de `ERR=42` a `ERR=4`.

---

## Fase 1.6: Fiabilidad de la Vista Teclado (`01-receptor-ir-nec`) ✅
Objetivo: Evitar que el resaltado del teclado muestre una tecla distinta de la pulsada.

- [x] **Paso 1.6.1 — Los `REPEAT` ya no refrescan el resaltado**
  - Las tramas de repetición NEC no contienen comando; al atribuirlas a la última tecla válida, los repeats de una tecla nueva cuya trama de datos se descartaba "revivían" la tecla anterior.
  - Ahora solo las tramas de datos válidas actualizan la tecla y reinician el temporizador de atenuación (2 s).
- [x] **Paso 1.6.2 — Verificado en hardware**: pulsaciones seguidas y rápidas (A → B → C) ya no muestran teclas cruzadas.
- [ ] **Paso 1.6.3 — Mejoras opcionales si reaparecen fallos** (no necesarias de momento):
  - Filtrar por dirección esperada (`0xFF00`).
  - Iluminar solo comandos conocidos (`lookupKeyId != 0`).
  - Debounce de comandos idénticos en < 80 ms y contadores de diagnóstico.

---

## Fase 2: Mando Web con las 21 Teclas Conocidas (`02-mando-web-rgb`)
Objetivo: Primera versión funcional del proyecto: un **mando virtual por WiFi** que emite los 21 códigos NEC ya verificados en la Fase 1. **Sin clonación ni aprendizaje**: el mando de la bombilla es fijo, así que la tabla de códigos no cambiará.

- [x] **Paso 2.1 — Archivo `platformio.ini` y `include/config.h`**
  - Copiar el entorno validado de `01-receptor-ir-nec` (ESP32-S3-PICO-1-N8R8, 8MB Flash QIO + 8MB Octal PSRAM, USB CDC).
  - Definir pines IR del M5StickS3: `IR_TX_PIN = 46` e `IR_RX_PIN = 42` (reservado para diagnóstico: `loopback` y `listen`).
  - Definir el Punto de Acceso WiFi (`SSID = "StickS3-RGB"`, IP `192.168.4.1`) y las constantes de tiempos NEC.
- [x] **Paso 2.2 — Tabla de Botones (`include/ir_codes.h`)**
  - Definir `struct IRButton` con: `id` (1..21), `name`, `colorHex`, `address` (`uint16_t`), `command` (`uint8_t`).
  - Cargar los 21 códigos reales del mando (`address = 0x00`) como **tabla fija en flash** (permanente: el mando es siempre el mismo), con las funciones del mando físico (etiquetas corregidas después en el Paso 2.10: el mando real es un "Practical Series II").
- [x] **Paso 2.3 — Emisor IR con RMT TX (`lib/IRNec`: `NecTransmitter`)**
  - Configurar canal `rmt_tx` en `GPIO 46` con portadora de 38 kHz y `duty_cycle` como fracción 0–1 (verificado en hardware que `33.0` provoca el assert `rmt_ll_tx_set_carrier_high_low_ticks`; el valor por defecto es `0.50`).
  - Implementar `NECRaw(address, command)` → 32 bits + marca de parada, en símbolos RMT.
  - API: `sendButton(uint8_t id)` en `IRManager`, y `sendNec(uint8_t address, uint8_t command)` / `sendRawNec(uint16_t address, uint8_t command)` (más `sendRepeat()` y `sendCarrierBurst()`) en `NecTransmitter`.
  - Dirección NEC estándar compuesta como `addr` + `~addr` (enviar dos ceros no coincide con el mando físico).
  - Ajuste en caliente: `setCarrierDuty()` y cambio de pin del emisor (`txpin`) sin reflashear.
- [x] **Paso 2.4 — Red WiFi SoftAP y Portal Cautivo**
  - `WiFi.softAP("StickS3-RGB")` con IP `192.168.4.1` y `DNSServer` redirigiendo cualquier dominio al mando web.
- [x] **Paso 2.5 — API REST mínima**
  - `GET /` → sirve la interfaz web del mando (con `Cache-Control: no-store`).
  - `GET /api/buttons` → JSON con los 21 botones (id, nombre, color, cmd).
  - `POST /api/send` → emite el código del botón indicado (`id=1..21`); también acepta `GET /api/send?id=N`.
  - `GET /api/status` → batería, clientes WiFi, uptime, heap, duty, repeats, pin del emisor y último botón enviado.
- [x] **Paso 2.6 — Interfaz Web del Mando Virtual (`include/web_ui.h`)**
  - Maquetar los 21 botones en la misma disposición del mando físico (3 columnas × 7 filas), diseño *responsive* oscuro con colores reales por función.
  - Feedback visual al pulsar, sondeo de estado cada 2 s y aviso de apuntar con el **borde superior** del StickS3.
- [x] **Paso 2.7 — Validación en hardware con la bombilla real**
  - **Criterio de aceptación:** conectado a la WiFi `StickS3-RGB` y abriendo `192.168.4.1`, las 21 teclas del mando web cambian la bombilla real.
  - Verificado en hardware por el usuario: controlando la bombilla a corta distancia, todas las teclas funcionan. El alcance largo queda limitado por el LED interno (ver Paso 2.9).
- [x] **Paso 2.8 — Mantener pulsado y ajuste de alcance**
  - La web repite el envío mientras se mantiene pulsada la tecla (cada 300 ms), como un mando real.
  - `duty` (ciclo de portadora, 10–85 %) y `repeats` (repeticiones NEC, 0–8) ajustables en caliente por Monitor Serie; por defecto 50 % / 3.
  - Emisor IR localizado en el borde superior del StickS3 (no en la pantalla) y documentado.
- [x] **Paso 2.9 — LED IR externo opcional por Grove (`txpin`)**
  - `txpin int` (GPIO 46, por defecto), `txpin grove` (G9, LED a masa) y `txpin groveh` (G9, disparo alto).
  - Permite conectar un LED 940 nm externo para igualar el alcance del mando físico; documentado en `02-mando-web-rgb/README.md`.

- [x] **Paso 2.10 — Corrección del mapeo: mando real "Practical Series II"**
  - Las etiquetas iniciales (On/Auto/Off, Speed±/Effect±/Bright±, LightYellow, Moccasin…) venían del mapa genérico del "Magic Lighting". El mando real de la bombilla es un **Practical Series II**: On/Ahorro/Off, Flash (C), Timer 24H, Timer 1H, Suave (S), Dim+/Dim−, R/G/B, 8 colores predefinidos y modo de iluminación (Blanco).
  - Actualizados `name` y `colorHex` en `include/ir_codes.h`; los comandos NEC capturados en la Fase 1 no cambian. La web refleja los cambios sola (renderiza desde `/api/buttons`).
  - Mapeo completo actualizado en `docs/PLAN_DE_PROYECTO.md` (§4).

---

## Fase 3: Control Local con los Botones Físicos (`02-mando-web-rgb`)
Objetivo: controlar la bombilla **sin el móvil**, usando la pantalla `135x240` y los botones `BtnA`/`BtnB` como **transmisor IR**. La vista de estado se conserva sin cambios y se añade una vista de **selector** de las 21 funciones del mando. El inspector IR en pantalla quedó **descartado** (el RX solo se usa como diagnóstico por Serial: `loopback`/`listen`); puede revisarse como opcional en la Fase 4.

- [x] **Paso 3.0 — Corrección previa del mapeo (`include/ir_codes.h`)**
  - Etiquetas y colores del mando real "Practical Series II" (ver Paso 2.10) y tabla `SELECTOR_ITEMS` con el orden agrupado del selector (Encendido → Modos → Brillo → Temporizadores → Colores → "‹ Volver a estado").
- [x] **Paso 3.1 — Módulo `LocalControl` (`include/local_control.h`, `src/local_control.cpp`)**
  - Máquina de estados de dos vistas (`STATUS`/`SELECTOR`), toggle On/Off "a ciegas" con `BtnA` (sigue la última orden enviada por el propio dispositivo), selector con tabla índice→id y envío vía `IRManager.sendButton()`, logs `[BTN]` por Serial.
  - Auto-avance rápido del selector manteniendo `BtnB` medido con `millis()` (M5Unified 0.2.x no genera eventos de repetición en los botones): retención 600 ms, avance cada 300 ms.
- [x] **Paso 3.2 — Vista SELECTOR en la LCD (`include/ui_display.h`, `src/ui_display.cpp`)**
  - `renderSelector()`: cabecera compartida con la vista de estado, grupo actual, posición (X/22), muestra de color, nombre del ítem en grande, pistas de gesto y el ítem "‹ Volver a estado" dibujado en gris. Render desacoplado con `M5Canvas`.
- [x] **Paso 3.3 — Cableado en `main.cpp`**
  - `localControl.begin()` en `setup()` y `localControl.update(irManager)` en `loop()` (repintado inmediato si cambia la vista/índice o se envía); el refresco de pantalla elige vista según `LocalControl`. Banner de arranque actualizado.
- [x] **Paso 3.4 — Compilación** (`pio run -d 02-mando-web-rgb`: SUCCESS, RAM 16,0 %, Flash 39,3 %)
- [x] **Paso 3.5 — Validación en hardware con la bombilla real** (criterios en `docs/FASE_3_PLAN_IMPLEMENTACION.md` §6)
  - **Validado por el usuario:** toggle On/Off con `BtnA`, selector con ciclo/auto-avance mantenido, envío de funciones y colores, vuelta a la vista de estado y convivencia con el mando web. Criterios §6 superados.
- [x] **Paso 3.6 — Documentación** (`02-mando-web-rgb/README.md` con la sección "Control local"; plan de la fase en `docs/FASE_3_PLAN_IMPLEMENTACION.md`)

> **Nota:** la clonación/aprendizaje y la persistencia de códigos en NVS quedan **descartadas**: el mando de la bombilla es siempre el mismo, así que la tabla de 21 códigos es fija. Solo se prevé persistir (opcional, Fase 4) los ajustes de alcance (`duty`, `repeats`, `txpin`).

---

## Fase 4: RTC y Ampliaciones (`02-mando-web-rgb`)
Objetivo: automatización real y mejoras de usabilidad. Reordenada con el plan del reloj en tiempo real (`docs/FASE_4_PLAN_RTC.md`): primero la hora persistente (RTC DS3234 "DeadOn" de SparkFun por SPI en el HAT2) y la programación horaria, que habilitan el resto.

- [x] **Paso 4.1 — RTC DS3234 (SparkFun DeadOn RTC por SPI en el HAT2)**
  - Hora fiable que sobrevive a reinicios (pila CR1225 del DeadOn, no incluida). SPI remapeado en pines seguidos del HAT2 (`CLK=G5, MISO=G4, MOSI=G6, SS=G7`, alimentación a 3,3 V), adaptador HAT2→header de 7 pines. Detección por SRAM del DS3234 (bit OSF para hora perdida). Puesta en hora desde la web (hora del navegador) y por Serial. Hora en la cabecera LCD. **El Grove PORT.A queda libre** (`txpin grove` disponible). Plan: `docs/FASE_4_PLAN_RTC.md`.
- [x] **Paso 4.2 — Programación horaria**
  - Eventos `{hora, minuto, tecla, días}` (1–8) persistidos en NVS y ejecutados por el propio StickS3 vía `IRManager.sendButton()`. Editor web con selección semanal L–D (sección "Horarios", oculta sin RTC) y comandos `sched` por Serial. Sin re-ejecutar eventos pasados tras un reinicio; los horarios existentes se migran como diarios.
- [x] Compilación y carga de los pasos 4.1–4.2: `pio run -d 02-mando-web-rgb -t upload` correcta. DS3234 detectado en hardware (`SRAM 0x5A/0xA5`) y hora web grande/centrada confirmada por el usuario.
- [ ] Validación semanal pendiente: crear evento en días seleccionados y confirmar su envío IR; verificar persistencia NVS y conservación de hora tras corte de alimentación.
- [ ] **Paso 4.3 — Escenas**: secuencias de varias teclas con retardo (p. ej. "cine" = encender + azul + brillo bajo); con RTC se pueden programar como el resto de eventos.
- [ ] **Paso 4.4 — Renombrar teclas** y personalizar colores/iconos desde la web.
- [ ] **Paso 4.5 — Inspector IR en la web** (opcional): ver en vivo los códigos capturados y su RAW. El inspector IR en pantalla de la Fase 3 quedó descartado.
- [ ] **Paso 4.6 — Persistir ajustes de alcance** (`duty`, `repeats`, `txpin`) en NVS para que sobrevivan a los reinicios (mismo mecanismo que los horarios).

---

## Fase 5: Pruebas Finales con la Bombilla RGB y Documentación
- [ ] **Paso 5.1 — Compilación, flasheo y prueba de alcance con la bombilla E27**
- [ ] **Paso 5.2 — Documentación final (`README.md`)**
