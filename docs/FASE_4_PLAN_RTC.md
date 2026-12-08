# Plan de Implementación — Fase 4: RTC BM8563 y Programación Horaria

> Proyecto: `02-mando-web-rgb` (M5StickS3, mando IR RGB "Practical Series II" de 21 teclas)
> Estado del plan: **redactado, pendiente de visto bueno e implementación.**
> Origen: idea propuesta tras validar la Fase 3 (Paso 3.5) — conectar un reloj en
> tiempo real (Unit RTC de M5, chip BM8563) al StickS3 para programar acciones.

---

## 1. Objetivo

Añadir reloj en tiempo real con pila al StickS3 para habilitar la **automatización
horaria real**: encender/apagar/colorear la bombilla a horas concretas, sin móvil
presente y sobreviviendo a reinicios.

**Alcance:**
- **4.1 — RTC:** hora fiable que persiste en reinicios (pila CR1220 del Unit RTC),
  puesta en hora cómoda desde la web, hora visible en la pantalla.
- **4.2 — Programación horaria:** lista de eventos `{hora, minuto, acción}` (acción
  = un id de las 21 teclas), ejecutados por el propio StickS3. Persistencia en NVS.
- La web y el control local de la Fase 3 quedan **intactos** en su funcionamiento.
- El "modo ahorro" y el resto de teclas se quedan como están; sin clonación
  (los códigos siguen siendo la tabla fija).

## 2. Hardware: viabilidad confirmada

### 2.1 Conexión (sin soldaduras)
El Unit RTC (BM8563, HY2.0-4P) **enchufa directo al Grove PORT.A**:

| Señal | Pin StickS3 | Nota |
|---|---|---|
| GND | Negro | Común |
| 5V | Rojo | `EXT_5V` — ya activado por `M5.Power.setExtOutput(true)` para el IR |
| **SDA** | **G9** (amarillo) | I2C externo, dirección del BM8563: `0x51` |
| **SCL** | **G10** (blanco) | I2C externo |

Fuente: tabla de pines de M5Unified (`M5Unified.inl`): `board_M5StickS3` →
I2C interno `SCL=G48 / SDA=G47` (no expuesto, PMIC `M5PM1`) e
I2C externo `SCL=G10 / SDA=G9` (Grove PORT.A).

### 2.2 Conflicto con el LED IR externo y su resolución
G9 ya estaba reservado para el LED IR externo (`txpin grove/groveh`). RTC y LED
externo son **mutuamente excluyentes** en PORT.A:

- **Autodetección al arranque:** se escanea `0x51` en el I2C externo. Si aparece el
  BM8563 → RTC activo y `txpin grove/groveh` queda **bloqueado** (error claro por
  Serial: "RTC en PORT.A; LED externo no disponible"). Si no aparece → el
  comportamiento es idéntico al actual (LED externo disponible).
- Como la Fase 2 validó el alcance con el LED interno, el LED externo pierde
  prioridad. Documentar la limitación en el README.

### 2.3 Alimentación
El Grove entrega 5V de `EXT_5V`: mientras el StickS3 tenga USB o batería, el RTC
corre; con la pila CR1220 mantiene la hora aunque el StickS3 esté apagado
(alimentación retirada). El IR deja de emitir sin alimentación, pero los eventos
se ejecutan en cuanto vuelva la energía si coincide con su hora.

## 3. Diseño de software

### 3.1 Fase 4.1 — RTC (`RtcManager`)
- **Librería:** `m5stack/M5Unit-RTC` (oficial, soporta BM8563) añadida a
  `platformio.ini` como dependencia del proyecto.
- **Autodetección** en `setup()`: `Wire` en el bus externo (SDA=G9, SCL=G10) +
  scan de `0x51`. Estado expuesto: `bool ready()`.
- **Puesta en hora cómoda (web):** el navegador conoce la hora local → al abrir
  el mando, la UI hace `POST /api/rtc` con la hora del navegador y el RTC se
  sincroniza (con confirmación visual). Sin teclear nada.
- **Puesta en hora por Serial:** `rtc set HH:MM[:SS]` y `rtc` (mostrar hora leída
  del chip). Complemento si no hay navegador a mano.
- **Pantalla:** hora en la **cabecera** de la vista de estado (y del selector);
  si no hay RTC, no se muestra nada nuevo (sin regresiones).
- Si el RTC pierde pila/hora (valor inválido), se marca como "sin hora" hasta una
  nueva sincronización; los horarios no se ejecutan con hora inválida.

### 3.2 Fase 4.2 — Programación horaria (`ScheduleManager`)
- **Modelo:** `struct ScheduleEntry { bool enabled; uint8_t hour, minute; uint8_t buttonId; }`
  (1..8 eventos, límite fijado en `config.h`). `buttonId` = id de `IR_BUTTONS`.
- **Persistencia:** NVS (`nvs.h`, namespace propio, p. ej. `sched`). Ya previsto en
  la Fase 4 original (los códigos NEC siguen sin NVS: solo ajustes y horarios).
- **Motor:** en `loop()`, con segundo de resolución:
  - Cargar desde NVS en `begin()`.
  - Cada vuelta: leer hora del RTC (o cachearla 1 s) y ejecutar el evento cuya
    `hh:mm` coincida, marcándolo como ejecutado en ese minuto (evita repetir).
  - Tras reinicio: **no re-ejecutar** eventos de horas pasadas (solo coincide
    "ahora"); si la hora era inválida al reiniciar, no ejecutar nada hasta
    sincronizar.
  - Cada ejecución pasa por `irManager.sendButton(id)` (misma vía que web/botones)
    y queda registrada en el "último envío" + log `[SCHED] ...` por Serial.
- **Edición por web:** `GET /api/schedule` (lista con estado del RTC), `POST
  /api/schedule` (añadir/actualizar evento), `DELETE /api/schedule?id=N`
  (eliminar) o `POST` con `enabled` para conmutar. La UI añade una sección
  "Horarios": lista de eventos, selector de tecla (reutiliza `/api/buttons`),
  activar/desactivar, y vista del **próximo evento** y de si el RTC está en hora.
- **Edición por Serial:** `sched list` / `sched add HH:MM N` / `sched del N` /
  `sched clear` / `sched on|off N`.
- **LCD:** en la vista de estado, junto a la hora, un indicador discreto del
  horario activo (p. ej. nº de eventos activos). El próximo evento se ve en la web.

## 4. Cambios por archivo

### 4.1 `platformio.ini`
- Añadir `m5stack/M5Unit-RTC` a `lib_deps` (versión compatible con M5Unified 0.2.x).

### 4.2 Nuevo: `include/config.h`
- `RTC_SDA_PIN = 9`, `RTC_SCL_PIN = 10`, `RTC_ADDR = 0x51`, `SCHEDULE_MAX = 8`.

### 4.3 Nuevo: `include/rtc_manager.h` + `src/rtc_manager.cpp`
- `begin()` (autodetección, `ready()`), `now()` (estructura de hora válida o
  invalidada), `set(...)` (desde web/Serial), `setFromEpoch(uint32_t)`,
  y guardia `bool occupiesGrove()` (para bloquear `txpin grove/groveh`).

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
- `txpin` por Serial: rechazar `grove`/`groveh` si `rtcManager.occupiesGrove()`.
- Logs `[RTC]` / `[SCHED]`; banner actualizado.

### 4.8 Modificar: `include/ui_display.h` + `src/ui_display.cpp`
- Cabecera: hora `hh:mm` a la izquierda del icono de batería (si RTC válido);
  contador discreto de horarios activos en la vista de estado. Selector intacto.

### 4.9 Sin cambios
- `ir_codes.h` (ids/comandos intactos), `lib/IRNec`, `local_control` (Fase 3) y el
  flujo web existente.

## 5. Documentación (al cerrar la fase)

1. `docs/HOJA_DE_RUTA.md` — reordenar la Fase 4: **4.1 RTC**, **4.2 Programación
   horaria**, y después 4.3 escenas / 4.4 renombrar / 4.5 inspector web (los
   NVS de `duty`/`repeats`/`txpin` se integran con el del horario).
2. `02-mando-web-rgb/README.md` — sección "RTC y horarios": cableado, conflicto
   con `txpin grove`, puesta en hora, comandos Serial y ejemplos de la API.
3. `docs/PLAN_DE_PROYECTO.md` — arquitectura y hardware (bus I2C externo, RTC).

## 6. Orden de trabajo (checklist de implementación)

- [ ] **Paso 4.1** — `platformio.ini` + `config.h`: dependencia y constantes.
- [ ] **Paso 4.2** — `RtcManager`: autodetección, lectura/escritura de hora.
- [ ] **Paso 4.3** — Hora en la cabecera LCD + guardia `txpin` + logs `[RTC]`.
- [ ] **Paso 4.4** — API `/api/rtc` (web y Serial) + puesta en hora automática desde la web.
- [ ] **Paso 4.5** — `ScheduleManager`: motor + NVS + logs `[SCHED]`.
- [ ] **Paso 4.6** — API `/api/schedule` y sección "Horarios" en la web.
- [ ] **Paso 4.7** — Compilar y flashear (`pio run -t upload`).
- [ ] **Paso 4.8** — Validación en hardware (ver §7).
- [ ] **Paso 4.9** — Documentación (§5) y hoja de ruta.

## 7. Validación en hardware (criterios de aceptación)

1. **Sin RTC conectado** (antes de enchufarlo): arranque sin errores, sin hora en
   pantalla, `txpin grove` disponible, web sin sección "Horarios". Sin regresiones.
2. **Con RTC conectado:** autodetección OK (`[RTC] BM8563 en PORT.A (0x51)`),
   `txpin grove` rechazado con mensaje claro.
3. **Puesta en hora:** al abrir la web se sincroniza con la hora del móvil/PC; el
   RTC conserva la hora tras **desconectar la alimentación del StickS3** unos
   minutos (pila del Unit) y reconectar.
4. **Pantalla:** la cabecera muestra `hh:mm` correcta en estado y selector.
5. **Horario básico:** evento On a `hh+1:00` y Off a `hh+1:05` → se ejecutan a la
   hora exacta con log `[SCHED]`; el "último envío" de la web y la LCD lo reflejan.
6. **Persistencia:** tras reinicio, la lista de horarios se conserva en NVS y no
   se re-ejecutan eventos pasados.
7. **Fallo de hora:** borrar la pila del RTC (hora inválida) → sin ejecuciones
   hasta resincronizar; indicador claro en web/Serial.
8. **Todo lo anterior convive** con el mando web y el control local funcionando.

## 8. Fuera de alcance (explícito)

- Escenas por hora (secuencias de varias teclas): quedan para 4.3+ (el motor
  ejecuta una tecla por evento; una escena será otra acción sobre la misma tabla).
- Sincronización por NTP: imposible en SoftAP aislado (no hay internet).
- Clonación/aprendizaje de códigos: descartado (tabla fija).
- Despertar/apagar el StickS3 por tiempo (deep sleep): la placa actúa de servidor
  y emisor; se queda siempre encendido. Optimización futura opcional.
