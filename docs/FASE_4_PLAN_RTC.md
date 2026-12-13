# Plan de Implementación — Fase 4: RTC DS3234 y Programación Horaria

> Proyecto: `02-mando-web-rgb` (M5StickS3, mando IR RGB "Practical Series II" de 21 teclas)
> Estado del plan: **implementado, compilado y cargado; RTC detectado y hora web validada. Pendiente probar una ejecución semanal IR y persistencia/pila tras corte de alimentación.**
> Origen: idea propuesta tras validar la Fase 3 (Paso 3.5) — conectar un reloj en
> tiempo real al StickS3 para programar acciones.
> Módulo elegido: **SparkFun DeadOn RTC Breakout (DS3234, BOB-10160)** que el
> usuario ya tiene, en lugar del Unit RTC BM8563 (I²C) previsto inicialmente.

---

## 1. Objetivo

Añadir reloj en tiempo real con pila al StickS3 para habilitar la **automatización
horaria real**: encender/apagar/colorear la bombilla a horas concretas, sin móvil
presente y sobreviviendo a reinicios.

**Alcance:**
- **4.1 — RTC:** hora fiable que persiste en reinicios (pila CR1225 del DeadOn),
  puesta en hora cómoda desde la web, hora visible en la pantalla.
- **4.2 — Programación semanal:** lista de eventos `{hora, minuto, días, acción}`
  (acción = un id de las 21 teclas), ejecutados por el propio StickS3. Persistencia
  en NVS; los días seleccionables son lunes a domingo.
- La web y el control local de la Fase 3 quedan **intactos** en su funcionamiento.
- Sin clonación: los códigos NEC siguen siendo la tabla fija de `ir_codes.h`.

## 2. Hardware: viabilidad confirmada

### 2.1 El módulo (SparkFun DeadOn RTC, BOB-10160)
- Chip **DS3234**: RTC por **SPI** (no I²C), precisión ±2 ppm (±0,17 s/día),
  calendario hasta 2100, dos alarmas programables, SRAM de 256 bytes.
- Pila de respaldo **CR1225 de 12 mm** (portapilas en la parte inferior;
  **no incluida** con el módulo — hay que comprarla).
- Alimentación **2,0–5,5 V**: funciona con **3,3 V** → usar `3V3_L2` del HAT2 y
  así todas las señales SPI quedan a nivel lógico 3,3 V, nativo del ESP32-S3
  (sin desplazadores de nivel).
- El módulo requiere **soldar el encabezado de 7 pines** (no viene soldado).

### 2.2 Conexión por el HAT2 (2.54-16P) — pines seguidos
El DeadOn tiene una sola hilera de 7 pines y el HAT2 es 2×8: **no enchufa
directo**; hay que hacer un **adaptador** (plaquita o cable fino HAT2→header).
Para minimizar cableado, las 4 señales SPI van **seguidas en la misma hilera**:

| HAT2 (pines seguidos, misma fila) | DeadOn RTC | Nota |
|---|---|---|
| `G5` | `CLK` | Reloj SPI |
| `G4` | `MISO` | Datos desde el RTC |
| `G6` | `MOSI` | Datos hacia el RTC |
| `G7` | `SS` | Chip select, activo bajo |
| `3V3_L2` | `VCC` | 3,3 V (rango admitido 2,0–5,5 V) |
| `GND` | `GND` | Común |
| `SQW` | — sin conectar | Opcional (alarmas/onda cuadrada); se deja para el futuro |

Mapa del HAT2 de referencia (StickS3): `GND | EXT_5V | Boot | G1 | G8 | BAT |
3V3_L2 | 5V_IN` en una fila y `G5 | G4 | G6 | G7 | G43 | G44 | G2 | G3` en la
otra — por eso `G5/G4/G6/G7` (con `G5` al lado de `GND`) dan la tira seguida
que pide el adaptador.

Los GPIO del ESP32-S3 permiten remapear SPI por software, así que la asignación
física no necesita coincidir con los pines SPI "naturales". En Arduino:
`SPI.begin(/*SCK=*/5, /*MISO=*/4, /*MOSI=*/6, /*SS=*/7)`.

### 2.3 Sin conflictos con lo existente
- **El Grove PORT.A queda libre**: `txpin grove/groveh` (LED IR externo) sigue
  disponible tal cual; el RTC ni lo toca (ventaja frente al BM8563, que lo
  bloqueaba).
- El bus I²C interno (G47/G48: `M5PM1`, BMI270, ES8311) no se usa.
- Pines HAT2 restantes (`G1, G8, G43, G44, G2, G3, Boot, EXT_5V, BAT, 5V_IN`)
  quedan libres para el futuro.
- Consumo del DS3234: ~120 µA en activo, ~2 µA con pila — despreciable.

## 3. Diseño de software

### 3.1 Fase 4.1 — RTC (`RtcManager`)
- **Driver SPI propio mínimo** para controlar explícitamente el modo SPI,
  la prueba SRAM y el bit OSF; no requiere una dependencia RTC adicional.
  Se inicializa con SPI remapeado (`SPI.begin(5, 4, 6, 7)`), modo 3 y 1 MHz
  (como el driver oficial de SparkFun; el DS3234 admite modos 1 y 3).
- **Autodetección** en `setup()`:
  - `SPI.begin()` con los pines del HAT2 y CS en `OUTPUT` alto.
  - Prueba de vida: escribir un valor mágico en la **SRAM** del DS3234
    (256 bytes), leerlo de vuelta y comparar → detección fiable sin falsos
    positivos (no hay dirección I²C que escanear en SPI).
  - Estado expuesto: `bool ready()`.
- **Sin RTC conectado** → el firmware se comporta exactamente como hoy
  (sin hora en pantalla, sin horarios, sin regresiones).
- **Puesta en hora cómoda (web):** el navegador conoce la hora local → al abrir
  el mando, la UI hace `POST /api/rtc` con la hora de pared local codificada como
  epoch y el DS3234 se sincroniza (con confirmación visual). El chip no almacena
  zona horaria; un navegador en otra zona volverá a fijar la hora local.
- **Puesta en hora por Serial:** `rtc set HH:MM[:SS]` y `rtc` (mostrar hora leída
  del chip). Complemento si no hay navegador a mano.
- **Bit OSF (oscillator stopped)** del registro de estado: si está a 1 (hora
  perdida por falta de pila), se marca "sin hora válida" hasta sincronizar; los
  horarios no se ejecutan con hora inválida. Tras sincronizar por web/Serial se
  limpia el bit.
- **Pantalla/web:** hora en la **cabecera** LCD de estado y selector y en un bloque
  web grande centrado;
  si no hay RTC o la hora es inválida, no se muestra nada nuevo.

### 3.2 Fase 4.2 — Programación horaria (`ScheduleManager`)
- **Modelo:** evento `{enabled, hour, minute, buttonId, daysMask}` (1..8 eventos,
  límite fijado en `config.h`). `daysMask` usa bits 0..6 para lunes..domingo;
  `0x7F` significa todos los días. `buttonId` = id de `IR_BUTTONS`.
- **Persistencia:** NVS (`nvs.h`, namespace propio, p. ej. `sched`). Ya previsto
  en la Fase 4 original (los códigos NEC siguen sin NVS: solo ajustes y horarios).
- **Motor:** en `loop()`, con segundo de resolución:
  - Cargar desde NVS en `begin()`.
  - Cada vuelta: leer hora del DS3234 (cachearla ~1 s para no saturar el SPI) y
    ejecutar el evento cuya `hh:mm` y día seleccionado coincidan, marcándolo
    como ejecutado en ese minuto (evita repetir).
  - Tras reinicio: **no re-ejecutar** eventos de horas pasadas (solo coincide
    "ahora"); si la hora era inválida al reiniciar (bit OSF), no ejecutar nada
    hasta sincronizar.
  - Cada ejecución pasa por `irManager.sendButton(id)` (misma vía que web/botones)
    y queda registrada en el "último envío" + log `[SCHED]` por Serial.
- **Edición por web:** `GET /api/schedule` (lista con estado del RTC), `POST
  /api/schedule` (añadir/actualizar evento), `DELETE /api/schedule?id=N`
  (eliminar) o `POST` con `enabled` para conmutar. La UI añade una sección
  "Horarios": lista de eventos, selector de tecla (reutiliza `/api/buttons`),
  activar/desactivar, y vista del **próximo evento** y de si el RTC está en hora.
- **Edición por Serial:** `sched list` / `sched add HH:MM N [diasMask]` /
  `sched del N` / `sched clear` / `sched on|off N`. Si se omite la máscara,
  el evento se repite todos los días.
- **LCD:** en la vista de estado, junto a la hora, un indicador discreto del
  horario activo (p. ej. nº de eventos activos). El próximo evento se ve en la web.

## 4. Cambios por archivo

### 4.1 `platformio.ini`
- Se usa un driver SPI mínimo propio, sin dependencia RTC adicional.

### 4.2 Modificar: `include/config.h`
- `RTC_SPI_SCK = 5`, `RTC_SPI_MISO = 4`, `RTC_SPI_MOSI = 6`, `RTC_SPI_CS = 7`,
  `SCHEDULE_MAX = 8` (y frecuencia SPI del DS3234, ≤ 4 MHz por seguridad).

### 4.3 Nuevo: `include/rtc_manager.h` + `src/rtc_manager.cpp`
- `begin()` (SPI remapeado, detección por SRAM, `ready()`), `now()` (estructura de
  hora válida o invalidada por OSF, cacheada durante ~1 s), `set(...)` (desde web/Serial),
  `setFromEpoch(uint32_t)`. **Sin** guardias de Grove: el RTC no comparte pines
  con nada del proyecto.

### 4.4 Nuevo: `include/schedule_manager.h` + `src/schedule_manager.cpp`
- Motor de eventos + NVS (cargar/guardar). API: `begin(RtcManager&, IRManager&)`,
  `update()` (llamar en `loop()`), `list/add/remove/toggle`, `nextEvent()`,
  `activeCount()`.

### 4.5 Modificar: `include/web_portal.h` + `src/web_portal.cpp`
- `GET/POST /api/rtc`, `GET/POST/DELETE /api/schedule`.
- `/api/status` ampliado: `rtc` (ready/hora válida), `sched` (activos, próximo).

### 4.6 Modificar: `include/web_ui.h`
- Puesta en hora automática al abrir el mando (`POST /api/rtc` con la hora del
  navegador; aviso si falla).
- Sección "Horarios" (oculta si `rtc: ready == false`): alta/baja/activar
  eventos, selector de tecla con los colores de `/api/buttons`, próximo evento.

### 4.7 Modificar: `src/main.cpp`
- Instanciar `RtcManager` y `ScheduleManager`; `begin()` en `setup()`,
  `update()` en `loop()` (antes del refresco de UI).
- Logs `[RTC]` / `[SCHED]`; banner actualizado. **Sin** cambios en `txpin`
  (el Grove queda libre con esta configuración).

### 4.8 Modificar: `include/ui_display.h` + `src/ui_display.cpp`
- Cabecera: hora `hh:mm` a la izquierda del icono de batería (si RTC válido);
  contador discreto de horarios activos en la vista de estado. Selector intacto.

### 4.9 Sin cambios
- `ir_codes.h` (ids/comandos intactos), `lib/IRNec`, `local_control` (Fase 3),
  `ir_manager` y el Grove PORT.A. `web_portal` conserva el flujo existente y añade
  los endpoints RTC/horarios.

## 5. Documentación (al cerrar la fase)

1. `docs/HOJA_DE_RUTA.md` — Fase 4 ya reordenada: ajustar el Paso 4.1 a DS3234/SPI
   y marcar pasos según se completen.
2. `02-mando-web-rgb/README.md` — sección "RTC y horarios": cableado HAT2 (tabla
   y nota del adaptador), pila CR1225 (no incluida), puesta en hora, comandos
   Serial y ejemplos de la API.
3. `docs/PLAN_DE_PROYECTO.md` — arquitectura y hardware (SPI remapeado en HAT2,
   RTC DS3234, Grove libre).

## 6. Orden de trabajo (checklist de implementación)

- [x] **Paso 4.1** — `config.h`: pines SPI y máximo de 8 horarios (driver propio, sin dependencia RTC).
- [x] **Paso 4.2** — `RtcManager`: SPI remapeado, detección por SRAM, lectura/escritura de hora y bit OSF.
- [x] **Paso 4.3** — Hora en la cabecera LCD + logs `[RTC]`.
- [x] **Paso 4.4** — API `/api/rtc` + puesta en hora automática desde la web y comandos Serial.
- [x] **Paso 4.5** — `ScheduleManager`: motor semanal + NVS + logs `[SCHED]`, con protección contra duplicados incluso tras reinicio.
- [x] **Paso 4.6** — API `/api/schedule` y sección "Horarios" en la web.
- [x] **Paso 4.7** — Compilación y carga (`pio run -d 02-mando-web-rgb -t upload`: SUCCESS).
- [x] **Paso 4.8 parcial** — DS3234 detectado en hardware; prueba SRAM devuelve `0x5A/0xA5`; hora web sincronizada y visualización grande/centrada confirmada por el usuario.
- [ ] **Paso 4.8 pendiente** — Programar evento semanal y confirmar envío IR en el día elegido; probar NVS y conservación de hora tras corte de alimentación con CR1225.
- [x] **Paso 4.9** — Documentación (§5) y hoja de ruta.

## 7. Validación en hardware (criterios de aceptación)

1. **Montaje**: adaptador HAT2 con las 6 conexiones (G5/G4/G6/G7 + 3V3_L2 + GND),
   pila CR1225 insertada con "+" hacia arriba, encabezado del módulo soldado.
2. **Sin RTC conectado** (antes de montarlo): arranque sin errores, sin hora en
   pantalla, sin sección "Horarios" en la web. Sin regresiones. (Pendiente de prueba
   física dedicada.)
3. **Con RTC conectado:** autodetección OK (`[RTC] DS3234 listo en HAT2 (SPI)`),
   SRAM de verificación leída/escrita sin errores. **Verificado:** log
   `[RTC] Prueba SRAM: leido 0x5A / 0xA5`.
4. **Puesta en hora:** al abrir la web se sincroniza con la hora del móvil/PC;
   el DS3234 conserva la hora tras **desconectar la alimentación del StickS3**
   unos minutos (pila CR1225) y reconectar. (Sin validar aún el corte de alimentación.)
5. **Pantalla/web:** la cabecera muestra `hh:mm` correcta en estado y selector;
   la web muestra la hora grande y centrada. **Visualización web confirmada por el usuario.**
6. **Horario básico/semanal:** configurar On y Off en los días elegidos y comprobar
   envío IR y log `[SCHED]`; pendiente de validación por el usuario.
7. **Persistencia:** tras reinicio, la lista de horarios se conserva en NVS y no
   se re-ejecutan eventos pasados.
8. **Fallo de hora:** quitar la pila del DS3234 (bit OSF=1, hora perdida) → sin
   ejecuciones hasta resincronizar; indicador claro en web/Serial.
9. **Grove intacto:** con el RTC montado, `txpin grove` sigue operativo (el LED IR
   externo por PORT.A no pierde su sitio).
10. **Todo lo anterior convive** con el mando web y el control local funcionando.

## 8. Fuera de alcance (explícito)

- Uso de las **alarmas del DS3234** y del pin `SQW` (el motor de horarios se hace
  por software con la hora leída; las alarmas hardware quedan para el futuro).
- Escenas por hora (secuencias de varias teclas): quedan para 4.3+ (el motor
  ejecuta una tecla por evento; una escena será otra acción sobre la misma tabla).
- Sincronización por NTP: imposible en SoftAP aislado (no hay internet).
- Clonación/aprendizaje de códigos: descartado (tabla fija).
- Despertar/apagar el StickS3 por tiempo (deep sleep): la placa actúa de servidor
  y emisor; se queda siempre encendido. Optimización futura opcional.
