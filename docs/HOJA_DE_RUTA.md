# Hoja de Ruta (Roadmap): Controlador y Clonador IR RGB con M5StickS3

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
  - Mando VARICART de 21 teclas capturado a `> 30 cm`: 19 de 21 teclas verificadas, `Address = 0x00` (NEC estándar, se muestra como `0xFF00` LSB / `0x00FF` MSB).
  - Faltan por capturar `1` (`0x0C`) y `200+` (`0x0D`).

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
Objetivo: Primera versión funcional del proyecto: un **mando virtual por WiFi** que emite los 21 códigos NEC ya verificados en la Fase 1. **Sin clonación ni aprendizaje** — esa parte se pospone a la Fase 3.

- [ ] **Paso 2.1 — Archivo `platformio.ini` y `include/config.h`**
  - Copiar el entorno validado de `01-receptor-ir-nec` (ESP32-S3-PICO-1-N8R8, 8MB Flash QIO + 8MB Octal PSRAM, USB CDC).
  - Definir pines IR del M5StickS3: `IR_TX_PIN = 46` e `IR_RX_PIN = 42` (este último reservado para la Fase 3).
  - Definir el Punto de Acceso WiFi (`SSID = "StickS3-RGB"`, IP `192.168.4.1`) y las constantes de tiempos NEC.
- [ ] **Paso 2.2 — Tabla de Botones (`include/ir_codes.h`)**
  - Definir `struct IRButton` con: `id` (1..21), `name`, `colorHex`, `address` (`uint16_t`), `command` (`uint8_t`).
  - Cargar los 21 códigos reales del mando VARICART (`address = 0x00`) como **tabla fija en flash** (sin NVS todavía).
- [ ] **Paso 2.3 — Emisor IR con RMT TX (`lib/IRNec`: `NecTransmitter`)**
  - Configurar canal `rmt_tx` en `GPIO 46` con portadora de 38 kHz y `duty_cycle = 0.33`.
  - Implementar `NECRaw(address, command)` → 32 bits + marca de parada, en símbolos RMT.
  - API: `sendButton(uint8_t id)` y `sendRawNec(uint16_t address, uint8_t command)`.
- [ ] **Paso 2.4 — Red WiFi SoftAP y Portal Cautivo**
  - `WiFi.softAP("StickS3-RGB")` con IP `192.168.4.1` y `DNSServer` redirigiendo cualquier dominio al mando web.
- [ ] **Paso 2.5 — API REST mínima**
  - `GET /` → sirve la interfaz web del mando.
  - `GET /api/buttons` → JSON con los 21 botones (id, nombre, color, cmd).
  - `POST /api/send` → emite el código del botón indicado (`id=1..21`).
  - `GET /api/status` → batería, clientes WiFi conectados y último botón enviado.
- [ ] **Paso 2.6 — Interfaz Web del Mando Virtual (`include/web_ui.h`)**
  - Maquetar los 21 botones en la misma disposición del mando físico (3 columnas × 7 filas), diseño *responsive* oscuro con los colores reales.
  - Feedback visual al pulsar y aviso de que el StickS3 debe "ver" la bombilla.
- **Criterio de aceptación:** conectado a la WiFi `StickS3-RGB` y abriendo `192.168.4.1`, las 21 teclas del mando web cambian la bombilla real.

---

## Fase 3: Clonación y Persistencia en Memoria Flash (`02-mando-web-rgb`)
Objetivo: convertir el mando web en **clonador**: aprender códigos del mando físico y guardarlos de forma permanente.

- [ ] **Paso 3.1 — Persistencia NVS (`Preferences`)**
  - Cargar al arrancar los códigos guardados y sobrescribir la tabla por defecto.
  - Guardar, borrar y restaurar de fábrica cualquiera de los 21 botones.
- [ ] **Paso 3.2 — Modo Escucha / Aprendizaje**
  - Reutilizar `NecReceiver` de `lib/IRNec` (`GPIO 42`, `M5.Speaker.end()`).
  - Asociar la próxima trama válida capturada al botón seleccionado.
- [ ] **Paso 3.3 — Endpoints de Clonación**
  - `POST /api/learn` → arma la espera de un botón físico para el botón virtual indicado.
  - `POST /api/reset` → restaura los 21 códigos de fábrica.
  - `GET /api/status` ampliado → modo aprendizaje activo y último código IR recibido.
- [ ] **Paso 3.4 — UI Web de Clonación**
  - Botón *"Aprender"* en cada tecla, panel *inspector IR* en vivo y botón de restauración.
- **Criterio de aceptación:** reasignar una tecla con el mando físico y comprobar que persiste tras reiniciar el StickS3.

---

## Fase 4: Interfaz Local en el M5StickS3 (`02-mando-web-rgb`)
Objetivo: Controlar y diagnosticar la bombilla desde la pantalla `135x240` y los botones `BtnA` y `BtnB`.

- [ ] **Paso 4.1 — Interfaz Gráfica (`ui_display.cpp`)**
  - Mostrar estado del WiFi (`StickS3-RGB`), IP (`192.168.4.1`), batería, último botón/color enviado y, en la Fase 3, la vista de clonación.
- [ ] **Paso 4.2 — Botones Físicos (`BtnA` y `BtnB`)**
  - `BtnA (G11)`: Enviar secuencia rápida de encendido/colores a la bombilla sin usar el móvil.
  - `BtnB (G12)`: Conmutar entre vista de estado e inspector de códigos IR.

---

## Fase 5: Ampliaciones Opcionales (`02-mando-web-rgb`)
Objetivo: Mejoras de usabilidad una vez que el mando web y la clonación funcionen.

- [ ] **Paso 5.1 — Escenas**: secuencias de varias teclas con retardo (p. ej. "cine" = encender + azul + brillo bajo).
- [ ] **Paso 5.2 — Renombrar teclas** y personalizar colores/iconos desde la web.
- [ ] **Paso 5.3 — Perfiles / segundo mando**: guardar varias tablas de códigos (otra bombilla, ventilador, TV…).
- [ ] **Paso 5.4 — Inspector IR en la web**: ver en vivo los códigos capturados y su RAW.

---

## Fase 6: Pruebas Finales con la Bombilla RGB y Documentación
- [ ] **Paso 6.1 — Compilación, flasheo y prueba de alcance con la bombilla E27**
- [ ] **Paso 6.2 — Documentación final (`README.md`)**
