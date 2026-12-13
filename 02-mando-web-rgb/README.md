# 02 - Mando Web IR RGB (`02-mando-web-rgb`)

**Fase 2 (v1):** mando virtual por WiFi para la bombilla RGB, usando los **21 códigos NEC ya verificados** en el proyecto `01-receptor-ir-nec` (mando real **Practical Series II**: On/Off, ahorro de energía, modos Flash/Suave, temporizadores, Dim±, colores y modo de iluminación). El M5StickS3 crea su propia red **`StickS3-RGB`** y sirve una interfaz web con la misma disposición del mando físico (3 columnas × 7 filas). Al pulsar una tecla, emite la trama NEC por el emisor IR (`GPIO 46` interno o un LED externo por Grove) con portadora de **38 kHz**, y si mantienes la tecla pulsada repite el envío como un mando real.

**Fase 3:** control local **sin móvil** con los botones físicos: `BtnA` hace toggle On/Off de un toque y `BtnB` abre un **selector en pantalla** de las 21 funciones (ver "Control local" más abajo).

**Fase 4:** reloj de tiempo real **DS3234 SparkFun DeadOn** por SPI en el HAT2 y hasta 8 horarios semanales persistidos en NVS. Si el DS3234 no está conectado, el firmware mantiene el comportamiento anterior y oculta los horarios.

**Progreso validado en hardware:** DS3234 autodetectado por SPI y prueba SRAM correcta
(`0x5A/0xA5`); la hora de la web se muestra grande y centrada (confirmado por el
usuario). Pendiente: comprobar un evento semanal real, persistencia NVS y retención
de hora tras cortar alimentación usando la pila CR1225.

<details>
<summary>Ver captura del mando web con RTC y programación semanal</summary>

<p align="center">
  <img src="../docs/Screenshot_20261213_230109_Chrome.jpg"
       alt="Mando web RGB en móvil con la hora RTC centrada y selección de días semanales"
       width="360">
</p>

</details>

<details>
<summary>Ver foto de la pantalla LCD con la hora RTC</summary>

<p align="center">
  <img src="../docs/pantalla.jpg"
       alt="M5StickS3 mostrando el estado del mando IR, la hora RTC y los horarios activos en la pantalla LCD"
       width="720">
</p>

</details>

> **Nota de alcance:** el mando de la bombilla es **fijo** (siempre el mismo), así que la tabla de 21 códigos no se reasigna ni se clona: no hay aprendizaje ni NVS para los códigos.

---

## Arquitectura

```text
02-mando-web-rgb/
├── platformio.ini
├── README.md
├── include/
│   ├── config.h          # Pines, SoftAP, tiempos NEC y constantes de la app
│   ├── ir_codes.h        # Tabla fija de los 21 botones + orden del selector (Fase 3)
│   ├── ir_manager.h      # Motor IR: envío de botones y último envío
│   ├── local_control.h   # Fase 3: control local con BtnA/BtnB (toggle + selector)
│   ├── rtc_manager.h     # Fase 4: DS3234 por SPI, hora y estado OSF
│   ├── schedule_manager.h # Fase 4: horarios semanales y persistencia NVS
│   ├── ui_display.h      # Pantalla LCD 240x135: vista de estado + vista selector
│   ├── web_portal.h      # SoftAP + DNS cautivo + API REST
│   └── web_ui.h          # HTML/CSS/JS del mando (servido desde flash)
├── lib/
│   └── IRNec/
│       ├── library.json
│       └── src/
│           ├── NecDecode.*      # Decodificador NEC (reutilizado de la Fase 1)
│           ├── NecReceiver.*    # RMT RX GPIO 42 (solo diagnóstico: loopback, listen)
│           └── NecTransmitter.* # RMT TX (G46 interno o G9 Grove) con portadora 38 kHz
└── src/
    ├── main.cpp
    ├── ir_manager.cpp
    ├── local_control.cpp
    ├── rtc_manager.cpp
    ├── schedule_manager.cpp
    ├── ui_display.cpp
    └── web_portal.cpp
```

### Flujo de una pulsación

```text
Navegador  --POST /api/send id=N-->  WebPortal
                                        |
                                        v
                                   IRManager.sendButton(N)
                                        |
                                        v
                         NecTransmitter.sendNec(addr, cmd)
                                        |
                                        v
              RMT TX (G46 interno o G9 Grove, 38 kHz, duty 50 %) --> bombilla
```

---

## Requisitos de hardware aplicados

1. **`M5.Power.setExtOutput(true)`** tras `M5.begin()`: alimenta el LED IR y el receptor (`EXT_5V`); se registra su resultado en el arranque (`[PWR] EXT_5V (IR): ON`).
2. **`GPIO 46` forzado a LOW** tras `M5.begin()`: M5Unified lo deja en alto en ESP32-S3 y el LED IR quedaría encendido permanentemente.
3. **`M5.Speaker.end()`**: evita el ruido del amplificador `AW8737` (crítico para el RX del diagnóstico `loopback`/`listen`).
4. **RMT TX** con resolución de `1 µs/tick`, portadora de `38 kHz` y ciclo de trabajo del `50 %` por defecto (`duty_cycle = 0.50f`, ajustable en caliente 10–85 %).
5. **Sin alimentación externa de 5 V** por Grove/Hat2 mientras `EXT_5V` está activo (usar solo USB-C o `5V_IN`).

> **Aviso sobre `duty_cycle`:** el comentario de `rmt_carrier_config_t` en ESP-IDF 5.5 indica `0~100%`, pero `rmt_tx_modulate_carrier()` calcula `high_ticks = total_ticks * duty_cycle`. Pasar `33.0f` dispara el assert `rmt_ll_tx_set_carrier_high_low_ticks` y reinicia la placa; el valor correcto es la fracción **`0.50f`**. Verificado en hardware.

---

## Uso

```bash
# Compilar
~/.platformio/penv/bin/pio run

# Flashear
~/.platformio/penv/bin/pio run -t upload

# Monitor Serie
~/.platformio/penv/bin/pio device monitor
```

1. Enciende el M5StickS3 y conecta el móvil/PC a la WiFi **`StickS3-RGB`** (red abierta en la v1; editable en `include/config.h`).
2. Abre **`http://192.168.4.1`**. El portal cautivo suele abrirlo automáticamente al conectarse.
3. Apunta el M5StickS3 hacia la bombilla y pulsa las teclas.

La pantalla LCD muestra el estado del AP, la IP, la batería, los clientes conectados y el último botón enviado con su comando NEC.

### Control local con los botones (Fase 3)

Funciona **sin móvil y sin WiFi**: la bombilla se controla con los dos botones físicos del StickS3.

| Vista | Gesto | Acción |
| :--- | :--- | :--- |
| Estado | `BtnA` corto | **Toggle On/Off** de un solo toque |
| Estado | `BtnB` corto | Abre el **selector** (en el último ítem usado) |
| Selector | `BtnA` corto | Ejecuta el ítem: envía por IR o vuelve a la vista de estado |
| Selector | `BtnB` corto | Ítem siguiente |
| Selector | `BtnB` mantenido | Auto-avance rápido por la lista |

El selector recorre las funciones **agrupadas por uso**: Encendido (On, Off, Ahorro) → Modos (Flash, Suave, Blanco) → Brillo (Dim+, Dim−) → Temporizadores (24H, 1H) → Colores (R, G, B y los 8 presets) → `‹ Volver a estado`.

> **El toggle On/Off es "a ciegas":** el receptor IR no se usa (la bombilla no responde), así que el StickS3 se fía de la última orden que él mismo envió. Si antes usaste el mando físico o la web, el primer toque de `BtnA` puede no cambiar nada; con un segundo toque se sincroniza. Los envíos de On/Off desde el selector también actualizan ese estado.

> **Nota:** `NecReceiver` ya no se usa en la Fase 3 (quedó descartado el inspector IR en pantalla); sigue disponible como diagnóstico por Monitor Serie (`loopback`, `listen`).

### RTC DS3234 y horarios (Fase 4)

El reloj opcional **SparkFun DeadOn RTC (DS3234, BOB-10160)** usa SPI por el HAT2.
Requiere soldar su header de 7 pines y fabricar un adaptador HAT2→header; no
enchufa directamente. Usa alimentación de **3,3 V** y una pila **CR1225** (no
incluida, polo `+` hacia arriba). El bus Grove PORT.A permanece libre para el LED
IR externo.

| HAT2 del StickS3 | DeadOn RTC |
| :--- | :--- |
| `G5` | `CLK` |
| `G4` | `MISO` |
| `G6` | `MOSI` |
| `G7` | `SS` |
| `3V3_L2` | `VCC` |
| `GND` | `GND` |
| `SQW` | Sin conectar |

Al entrar al mando web, el navegador sincroniza automáticamente la **hora local**
con el RTC. El módulo no guarda zona horaria: si se usa un navegador de otra zona,
al abrir la web se ajustará a la hora local de ese navegador. Sin RTC o con el bit
OSF activo (hora perdida), no se ejecutan horarios. El estado/selector LCD muestra
la hora cuando es válida; la vista de estado también indica los horarios activos.
En la interfaz web, la hora aparece en un bloque grande centrado bajo la cabecera.

Se pueden guardar hasta **8 eventos semanales**; cada uno emite una tecla del mando
en los días seleccionados, mediante el mismo IRManager que usan la web y los
botones físicos. La UI permite marcar L, M, X, J, V, S y D. Los horarios creados
antes de esta opción se conservan como eventos de todos los días. La lista y el
marcador de última ejecución se guardan en NVS.

Comandos de Monitor Serie:

```text
rtc                    # Mostrar hora o estado de validez
rtc set 18:30[:SS]     # Ajustar hora; si no hay fecha válida usa 2000-01-01
sched list              # Listar eventos (slots 1..8 y máscara semanal)
sched add 21:15 1       # Añadir On diario (id 1) en el siguiente slot libre
sched add 08:00 1 31    # On de lunes a viernes (bits 0..4 = 31)
sched add 10:00 3 96    # Off sábado y domingo (bits 5..6 = 96)
sched on 1              # Activar slot 1
sched off 1             # Desactivar slot 1
sched del 1             # Eliminar slot 1
sched clear             # Eliminar todos los horarios
```

La UI web permite añadir una hora y tecla, seleccionar los días, activar/desactivar
y eliminar eventos; también muestra el próximo horario. Un evento solo se ejecuta
cuando coinciden la hora y uno de sus días marcados. Un evento que ya se ejecutó
en ese minuto no vuelve a enviarse tras reiniciar el StickS3.

> **Importante — dónde apuntar:** el emisor IR del StickS3 está en el **borde superior** (el extremo opuesto al USB-C, junto al conector HAT2), no en la pantalla. Para controlar la bombilla, apunta ese borde directamente hacia ella, a 20–50 cm y sin obstáculos. La pantalla puede mirar hacia ti o hacia arriba.

> **Seguridad:** la red es abierta en la v1. Define `AP_PASSWORD` en `include/config.h` (mínimo 8 caracteres) para protegerla; cualquiera conectado a la red puede controlar la bombilla.

### Diagnóstico por Monitor Serie

Sin necesidad de conectarse a la WiFi se puede probar el emisor desde el Monitor Serie:

```text
send 1      # Envía el botón 1 (On)
send 3      # Envía el botón 3 (Off)
status      # Estado del TX, contador de envíos, clientes y heap
statusjson  # Imprime el JSON real de /api/status
buttons     # Imprime el JSON real de /api/buttons (misma fuente que la web)
loopback    # Emite On (0x45) y trata de capturarlo con el receptor integrado
listen 15   # Escucha el mando físico 15 s y muestra raw/addr/cmd
ledtest     # Portadora de 38 kHz durante 3 s para ver el LED IR con la cámara
help        # Ayuda
```

> `ledtest` es la forma más rápida de comprobar el emisor: apunta el StickS3 a la cámara de un móvil y ejecuta `ledtest`; el LED IR se ve como un destello violeta/blanco. Si no se ve, el problema es de alimentación o del LED, no de la web. `listen` sirve para verificar que el mando físico capturado en la Fase 1 es realmente el de la bombilla y que sus códigos coinciden.

### Si ninguna tecla responde en la bombilla

1. Ejecuta `ledtest` y mira el LED IR con la cámara de un móvil. El emisor está en el **borde superior** (extremo opuesto al USB-C); si no destella, revisa `[PWR] EXT_5V (IR): ON` en el arranque y la alimentación por USB-C.
2. Apunta el **borde superior** del StickS3 directamente al receptor de la bombilla, a 20–50 cm y sin obstáculos. No apuntes con la pantalla: el LED está en ese borde.
3. Comprueba el mando físico con `listen 15` y pulsa **On**: debe aparecer `cmd=0x45` / `raw=0xBA45FF00`. Si aparece otro código, el mando capturado no es el de esa bombilla y hay que recapturarlo.
4. En la web prueba primero **On** y **Off** (ids 1 y 3), que son los cambios más visibles.
5. Cada pulsación envía la trama de datos + **3 repeticiones NEC** (configurable con `repeats`).

### Ajuste de alcance

- **Mantén pulsada la tecla** en la web: repite el envío cada 300 ms mientras esté presionada, como un mando real. Es la forma más cómoda de llegar más lejos.
- Desde el Monitor Serie puedes ajustar la potencia y las repeticiones sin reflashear:
  ```text
  duty 75      # Ciclo de trabajo de la portadora (por defecto 50 %). Más % = más potencia media
  repeats 6    # Repeticiones NEC tras la trama (por defecto 3). Más repeticiones = más fiable
  status       # Muestra duty, repeats y pin del emisor actuales
  ```
- Si con 75 % la bombilla empieza a fallar, vuelve a `duty 50` o `duty 33` y compara.
- Cuando encuentres la combinación que mejor funciona, la fijamos en `include/config.h`.

### Alcance: LED interno vs LED externo (Grove)

El LED IR interno del StickS3 es pequeño y de haz ancho; un mando físico lleva un LED mucho más potente y estrecho, por eso llega más lejos. El software (duty/repeats) gana algo, pero el salto real se consigue con un **LED IR externo 940 nm por el Grove PORT.A**:

```text
txpin int      # LED interno (GPIO 46), por defecto
txpin grove    # LED externo en G9 encendido con nivel BAJO (LED a masa)
txpin groveh   # LED externo en G9 encendido con nivel ALTO (módulo con disparo alto)
```

Cableado del Grove PORT.A (HY2.0-4P): **negro** = GND, **rojo** = 5V (EXT_5V), **amarillo** = `G9`, **blanco** = G10.

- **LED 940 nm suelto (a masa):** ánodo a 5 V (rojo) a través de 47–100 Ω, cátodo a G9 (amarillo). Usa `txpin grove`.
- **Módulo con disparo alto** (p. ej. una etapa MOSFET o la unidad IR de M5): señal a G9. Usa `txpin groveh`.

Con un LED de 5 mm a 940 nm y ~50–80 mA de pico el alcance se acerca mucho al del mando físico. El ajuste de `duty`/`repeats` funciona igual con el LED externo.

---

## API REST (Fases 2 y 4)

| Método | Ruta | Descripción |
| :--- | :--- | :--- |
| `GET` | `/` | Interfaz web del mando (21 teclas). |
| `GET` | `/api/buttons` | JSON con los 21 botones: `id`, `name`, `color`, `address`, `command`, `commandHex`. |
| `POST` | `/api/send` | Emite el botón indicado. Cuerpo `application/x-www-form-urlencoded`: `id=1..21`. También acepta `GET /api/send?id=N`. |
| `GET` | `/api/status` | Batería, clientes WiFi, uptime, heap, duty, repeats, pin del emisor, estado del TX y último botón enviado. |
| `GET` | `/api/rtc` | Estado del RTC y hora (si está conectado). |
| `POST` | `/api/rtc` | Ajusta el reloj. Cuerpo `epoch=<segundos>`; el navegador envía hora de pared local codificada como epoch. |
| `GET` | `/api/schedule` | Lista de eventos, validez del RTC y próximo evento. |
| `POST` | `/api/schedule` | Añade/actualiza evento: `id` opcional (1..8), `hour`, `minute`, `buttonId` (1..21), `daysMask` opcional (bits 0..6 = L..D; omitir = todos los días), `enabled` opcional. Sin `id`, usa un slot libre. |
| `POST` | `/api/schedule` | Cambia estado con `id` y `enabled=true|false`. |
| `DELETE` | `/api/schedule?id=N` | Elimina el slot indicado. |

Ejemplos:

```bash
curl http://192.168.4.1/api/buttons          # Tabla completa
curl http://192.168.4.1/api/status           # Estado del StickS3
curl -X POST -d 'id=3' http://192.168.4.1/api/send   # Off
curl http://192.168.4.1/api/rtc
curl -X POST -d 'hour=21&minute=15&buttonId=1&daysMask=31' http://192.168.4.1/api/schedule
curl -X DELETE 'http://192.168.4.1/api/schedule?id=1'
```

Respuesta de `/api/send`:

```json
{"ok":true,"id":3,"name":"Off","commandHex":"0x47"}
```

---

## Tabla de botones implementada

Los 21 códigos capturados corresponden al mando real de la bombilla (**Practical Series II**, NEC estándar, `address = 0x00`), posición por posición. Las etiquetas iniciales (On/Auto/Off, Speed±, Effect±, Bright±, LightYellow…) venían del mapa genérico del mando "Magic Lighting"; se corrigieron con la función real de cada tecla:

| id | Tecla | Cmd | id | Tecla | Cmd | id | Tecla | Cmd |
| :---: | :--- | :---: | :---: | :--- | :---: | :---: | :--- | :---: |
| 1 | On | `0x45` | 8 | Dim+ | `0x15` | 15 | Azul | `0x5E` |
| 2 | Ahorro | `0x46` | 9 | Dim− | `0x09` | 16 | Granate | `0x08` |
| 3 | Off | `0x47` | 10 | R | `0x16` | 17 | Naranja | `0x1C` |
| 4 | Flash | `0x44` | 11 | G | `0x19` | 18 | Cielo | `0x5A` |
| 5 | Timer24H | `0x40` | 12 | B | `0x0D` | 19 | Violeta | `0x42` |
| 6 | Timer1H | `0x43` | 13 | Rojo | `0x0C` | 20 | Lima | `0x52` |
| 7 | Suave | `0x07` | 14 | Verde | `0x18` | 21 | Blanco | `0x4A` |

Todos usan `address = 0x0000` (NEC estándar). Los colores de la interfaz son los de cada tecla del mando físico y se editan en `include/ir_codes.h`.

---

## Estado de validación (Fase 2)

Verificado en hardware (M5StickS3 conectado por USB-C):

- Compilación y flasheo con PlatformIO (`SUCCESS`, ~39 % de flash).
- Arranque estable, `SoftAP StickS3-RGB` en `192.168.4.1`, `EXT_5V (IR): ON` y canal RMT TX listo.
- JSON real de `/api/buttons` y `/api/status` capturado por la consola serie y validado: 21 teclas con las funciones Magic Lighting y estado con/sin último envío.
- Envío de teclas por consola: la trama NEC se completa y `sendCount` se incrementa, sin reinicios.
- **Control real de la bombilla confirmado por el usuario a corta distancia**: apuntando el borde superior del StickS3 al receptor de la bombilla, las teclas web responden.
- Ajuste de alcance probado por el usuario: subir `duty` (50→85 %) o `repeats` no mejora el alcance de forma apreciable; el límite es el LED interno (haz ancho y poca potencia frente al LED del mando físico).
- Autotest `loopback` (emite **On** 0x45 y se autorecibe): con la configuración actual (duty 50 %, 3 repeticiones) el receptor integrado capturó y decodificó la trama completa — `raw=0xBA45FF00 addr=0xFF00 cmd=0x45 (NEC-STD)` — **idéntica a la del mando físico**. Prueba end-to-end de que la trama emitida es exacta.
- Interfaz web probada de forma aislada con un servidor mock: 21 teclas en rejilla 3×7, colores, feedback al pulsar, "mantener pulsado" (repetición cada 300 ms), `POST /api/send` y sondeo de estado sin errores de consola.
- `txpin int|grove|groveh` verificado por consola: el emisor cambia de `G46` a `G9` y vuelve sin reinicios.

Incidencias detectadas y corregidas durante la validación:

1. **`duty_cycle`**: pasar `33.0f` provoca el assert `rmt_ll_tx_set_carrier_high_low_ticks` y un bucle de reinicios; el driver calcula `total_ticks * duty_cycle`, por lo que debe ser una fracción (por defecto `0.50f`).
2. **Dirección NEC**: la trama estándar debe enviar `addr` + `~addr` (`0x00` + `0xFF`). Enviar dos ceros producía una trama distinta a la del mando físico; ahora `sendNec()` compone el inverso.
3. **GPIO 46 en alto tras `M5.begin()`**: M5Unified lo deja en alto (power-hold de otras placas) y el LED IR quedaba encendido; se fuerza a LOW en el arranque.
4. **Etiquetas**: los 21 códigos son del mando Magic Lighting (On/Auto/Off, colores…), no de un mando CH-/Vol-; la web ahora muestra las funciones reales.

Alcance pendiente de mejora opcional: LED IR externo 940 nm por Grove (`txpin`), documentado arriba.

---

## Criterio de aceptación de la Fase 2

Conectado a la WiFi `StickS3-RGB` y abriendo `192.168.4.1`, **las 21 teclas del mando web deben cambiar la bombilla real**.

- [x] Validado en hardware con la bombilla real a corta distancia (apuntando el borde superior). El alcance a larga distancia queda limitado por el LED interno; mejora opcional con LED externo por Grove.

---

## Estado de las fases

- **Fase 3 — Control local:** implementada y validada; toggle On/Off con `BtnA` y selector en pantalla de las 21 funciones con `BtnA`/`BtnB` (ver "Control local"). El inspector IR en pantalla quedó descartado.
- **Fase 4 — RTC y horarios:** implementada y compilada; la validación con el módulo DS3234 conectado está pendiente. Ver "RTC DS3234 y horarios".
- Las escenas, renombrado de teclas, inspector IR en la web y persistencia de ajustes de alcance (`duty`, `repeats`, `txpin`) siguen como ampliaciones futuras.
- **Fase 5 — Pruebas finales con la bombilla y documentación.**

La clonación/aprendizaje quedó descartada: el mando de la bombilla es siempre el mismo.
