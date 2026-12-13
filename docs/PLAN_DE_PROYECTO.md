# Plan de Proyecto y Hoja de Ruta: Controlador IR RGB con M5StickS3

## 1. Resumen del Proyecto
Desarrollo de un sistema autónomo basado en la placa **M5StickS3 (ESP32-S3)** para controlar una bombilla LED RGB por infrarrojos (tipo E27, mando "Practical Series II" de 21 teclas) emitiendo los códigos NEC verificados de su mando original.

El dispositivo crea su propio Punto de Acceso WiFi (**SoftAP**) y aloja una interfaz web interactiva (mando virtual), apoyándose además en la pantalla LCD integrada y los botones físicos del M5StickS3 para el control directo y el diagnóstico de señales IR. El mando de la bombilla es **fijo** (siempre el mismo), por lo que no se contempla clonación ni reasignación de códigos.

---

## 2. Especificaciones de Hardware (M5StickS3 - SKU: K150)

### 2.1. Componentes Integrados Utilizados
| Componente | Especificación / Pin GPIO | Función en el Proyecto |
| :--- | :--- | :--- |
| **SoC** | `ESP32-S3-PICO-1-N8R8` | Dual-core 240MHz, 8MB Flash QIO, 8MB Octal PSRAM, Wi-Fi 2.4 GHz |
| **Emisor IR (TX)** | `GPIO 46` | Envío de tramas NEC moduladas a 38 kHz hacia la bombilla RGB. El LED está físicamente en el **borde superior** del StickS3 (extremo opuesto al USB-C), no en la pantalla. |
| **Receptor IR (RX)** | `GPIO 42` | Captura y decodificación para diagnóstico (`loopback` y `listen`) |
| **Pantalla LCD** | `ST7789P3` (135x240 px) | Visualización de red WiFi, IP, estado de batería, último comando y modo actual |
| **Botón A (`BtnA`)** | `GPIO 11` | Toggle On/Off y ejecución de tecla desde selector local |
| **Botón B (`BtnB`)** | `GPIO 12` | Entrada y navegación por el selector de 21 funciones |
| **PMIC** | `M5PM1` (I2C `0x6E`) | Gestión de energía, lectura de batería y habilitación de línea `EXT_5V` |

### 2.2. Requisitos Críticos de Hardware del M5StickS3
1. **Habilitación de Alimentación IR (`EXT_5V_EN`):**
   - `M5Unified` habilita la salida de 5V (`EXT_5V`) por defecto al arrancar; si se desactiva, el LED IR y el receptor quedan sin alimentación.
   - **Solución:** Invocar `M5.Power.setExtOutput(true)` tras `M5.begin()` y registrar su resultado (`[PWR] EXT_5V (IR): ON`).
2. **GPIO 46 debe quedar en BAJO al arrancar:**
   - `M5Unified` deja `GPIO 46` en alto en todos los ESP32-S3 (lo usa como pin de power-hold en otras placas). En el StickS3 ese pin ataca la puerta del MOSFET del LED IR, por lo que el LED quedaría encendido de forma permanente.
   - **Solución:** Tras `M5.begin()`, ejecutar `pinMode(46, OUTPUT); digitalWrite(46, LOW);` y dejar que el canal RMT controle el pin después.
3. **Aislamiento de Ruido del Amplificador de Audio:**
   - El amplificador de audio (`AW8737`) acopla interferencias eléctricas en la línea del receptor IR (`GPIO 42`), impidiendo la recepción limpia.
   - **Solución:** Invocar `M5.Speaker.end()` antes de iniciar la recepción IR.
4. **Uso Obligatorio del Periférico Hardware RMT:**
   - El receptor IR en `GPIO 42` requiere captura mediante el periférico **RMT** (`driver/rmt_rx.h` y `driver/rmt_tx.h`) del ESP32-S3.
5. **Distancia de recepción:**
   - Para evitar saturación del fotodiodo receptor durante las pruebas con el mando físico (`listen`), apuntarlo al M5StickS3 a una distancia mínima recomendada de **30 cm**.
6. **Emisor IR físico en el borde superior:**
   - El LED IR del StickS3 está en el **borde superior** (extremo opuesto al USB-C, junto al HAT2), no en la pantalla. Para controlar la bombilla hay que apuntar ese borde.
7. **Alcance del LED interno:**
   - El LED SMD interno es de haz ancho y potencia limitada: el mando físico llega bastante más lejos. Subir `duty` (hasta 85 %) o `repeats` ayuda poco; el salto real se logra con un LED 940 nm externo por el Grove `PORT.A` (`G9`), soportado con `txpin`.
8. **RTC opcional (Fase 4):**
   - Módulo SparkFun DeadOn RTC **DS3234**, conectado por SPI en HAT2: `G5=CLK`, `G4=MISO`, `G6=MOSI`, `G7=SS`, `3V3_L2=VCC`, `GND=GND`.
   - Requiere adaptador HAT2→header de 7 pines, header soldado y pila CR1225 (no incluida). El Grove PORT.A no se comparte y sigue disponible para TX IR externo.

---

## 3. Arquitectura de Software

### 3.1. Estructura de Directorios (PlatformIO)
```text
reto-ledRGB-IR/
├── README.md                   # Índice general de prácticas/retos con M5StickS3 y bombilla RGB
├── docs/
│   ├── PLAN_DE_PROYECTO.md     # Arquitectura técnica, hardware y especificaciones generales
│   └── HOJA_DE_RUTA.md         # Roadmap detallado por fases (Fase 0, Fase 1, Proyecto 02...)
├── 00-hola-mundo-sticks3/      # Proyecto 00 (Fase 0): Validación de entorno, pantalla y botones
├── 01-receptor-ir-nec/         # Proyecto 01 (Fase 1): Banco de pruebas RMT RX + librería modular IRNec
│   ├── platformio.ini
│   ├── README.md
│   ├── lib/
│   │   └── IRNec/              # Librería modular independiente (NecDecode + NecReceiver)
│   └── src/
│       ├── main.cpp
│       ├── ui_rx.h
│       └── ui_rx.cpp
└── 02-mando-web-rgb/           # Proyecto 02 (Fases 2-5): mando web IR + interfaz local (SoftAP)
    ├── platformio.ini
    ├── README.md
    ├── lib/
    │   └── IRNec/              # Librería IRNec ampliada con NecTransmitter (RMT TX 38kHz)
    ├── include/
    │   ├── config.h
    │   ├── ir_codes.h
    │   ├── ir_manager.h
    │   ├── rtc_manager.h
    │   ├── schedule_manager.h
    │   ├── ui_display.h
    │   ├── web_portal.h
    │   └── web_ui.h
    └── src/
        ├── main.cpp
        ├── ir_manager.cpp
        ├── rtc_manager.cpp
        ├── schedule_manager.cpp
        ├── ui_display.cpp
        └── web_portal.cpp
```

### 3.2. Módulos Principales
1. **`IRManager` (Motor Infrarrojo):**
   - **Transmisión (RMT TX):** `sendButton(id)` usa `NecTransmitter::sendNec(addr8, cmd)`, que compone la dirección estándar (`addr` + `~addr`) y emite 32 bits + pulso de parada con portadora de 38 kHz y `duty_cycle = 0.50` por defecto (fracción 0–1, ajustable en caliente entre 10–85 %). Cada pulsación envía la trama + 3 repeticiones NEC (configurables 0–8). `sendRawNec(uint16_t, uint8_t)` queda para tramas extendidas/clonadas y `sendCarrierBurst()` es un test de portadora continua.
   - **Emisor seleccionable:** LED interno (`GPIO 46`) o LED IR externo por el Grove `PORT.A` (`G9`), con `txpin int | grove | groveh` (invertido para LED a masa).
    - **Recepción (RMT RX):** Captura símbolos de pulso/espacio en un buffer RMT y valida las marcas NEC (Header: 9000µs/4500µs, Bit 0: 560µs/560µs, Bit 1: 560µs/1690µs). El RX no se usa en el mando: queda como herramienta de diagnóstico (`loopback`, `listen`).
   - **Tabla de botones:** Los 21 códigos verificados del mando de la bombilla (Practical Series II, `address = 0x00`) viven como **tabla fija en flash** (`include/ir_codes.h`), permanente: el mando es siempre el mismo y no se contempla clonación ni NVS para los códigos.
2. **`WebPortal` (SoftAP + WebServer + Portal Cautivo):**
   - Crea la red WiFi `StickS3-RGB` con IP estática `192.168.4.1`.
   - Servidor DNS en puerto 53 para redirigir automáticamente cualquier dominio al mando web (Portal Cautivo).
    - **Endpoints API REST (Fases 2 y 4):**
     - `GET /` -> Interfaz web del mando de 21 botones.
     - `GET /api/buttons` -> Lista en JSON de los 21 botones (id, nombre, color, comando).
     - `POST /api/send` -> Emite el código del botón indicado (`id=1..21`); también acepta `GET /api/send?id=N`.
      - `GET /api/status` -> Estado actual: batería, clientes WiFi, uptime, heap, duty, repeats, pin del emisor y último botón enviado.
      - `GET/POST /api/rtc` -> Estado del reloj y sincronización desde el navegador.
      - `GET/POST/DELETE /api/schedule` -> Lista, alta/edición, activación y borrado de hasta 8 horarios semanales persistidos en NVS.
   - No hay endpoints de clonación ni aprendizaje: la tabla de códigos es fija.
3. **`UIDisplay` (Interfaz en Pantalla LCD ST7789P3):**
    - Vista de estado con red, batería, hora RTC cuando válida y contador de horarios activos; la cabecera web muestra un reloj grande y centrado.
    - Vista SELECTOR con las 21 funciones, controlada por `BtnA`/`BtnB`.
    - Último botón/color enviado con su comando NEC.
4. **`RtcManager` y `ScheduleManager` (Fase 4):**
    - DS3234 SPI en pines HAT2 remapeados; autodetección por SRAM validada en hardware (`0x5A/0xA5`) y hora inválida si el bit OSF está activo.
    - Hasta 8 horarios semanales `{hora, minuto, buttonId, daysMask}` almacenados en NVS y ejecutados por `IRManager`; los días se codifican de lunes a domingo en bits 0..6 y se persiste el minuto ejecutado para impedir duplicados tras reinicio.
    - Sin RTC conectado, los controles de Fases 2–3 siguen operativos y la sección de horarios permanece oculta.

---

## 4. Mapeo del Mando RGB (Practical Series II, 21 teclas, NEC estándar `Address 0x00`)

Confirmado con capturas reales del mando de la bombilla. El mando físico es un **"Practical Series II"**; las etiquetas corresponden a la función real de cada posición (las iniciales —On/Auto/Off, Speed±/Effect±/Bright±, LightYellow…— venían del mapa genérico del "Magic Lighting" y se corrigieron en el Paso 2.10 de la hoja de ruta):

| Tecla | Cmd | Código MSB | Raw M5 (LSB) |
| :--- | :---: | :--- | :--- |
| On | `0x45` | `0x00FFA25D` | `0xBA45FF00` |
| Ahorro (modo ahorro de energía) | `0x46` | `0x00FF629D` | `0xB946FF00` |
| Off | `0x47` | `0x00FFE21D` | `0xB847FF00` |
| Flash (modo C) | `0x44` | `0x00FF22DD` | `0xBB44FF00` |
| Timer 24H (ciclo diario) | `0x40` | `0x00FF02FD` | `0xBF40FF00` |
| Timer 1H (temporizador único) | `0x43` | `0x00FFC23D` | `0xBC43FF00` |
| Suave (modo S) | `0x07` | `0x00FFE01F` | `0xF807FF00` |
| Dim+ (dim up, flash acelerado) | `0x15` | `0x00FFA857` | `0xEA15FF00` |
| Dim− (dim down, destello lento) | `0x09` | `0x00FF906F` | `0xF609FF00` |
| R | `0x16` | `0x00FF6897` | `0xE916FF00` |
| G | `0x19` | `0x00FF9867` | `0xE619FF00` |
| B | `0x0D` | `0x00FFB04F` | `0xF20DFF00` |
| Rojo (preset) | `0x0C` | `0x00FF30CF` | `0xF30CFF00` |
| Verde (preset) | `0x18` | `0x00FF18E7` | `0xE718FF00` |
| Azul (preset) | `0x5E` | `0x00FF7A85` | `0xA15EFF00` |
| Granate (rojo oscuro) | `0x08` | `0x00FF10EF` | `0xF708FF00` |
| Naranja | `0x1C` | `0x00FF38C7` | `0xE31CFF00` |
| Cielo (azul claro) | `0x5A` | `0x00FF5AA5` | `0xA55AFF00` |
| Violeta (magenta) | `0x42` | `0x00FF42BD` | `0xBD42FF00` |
| Lima (amarillo-verde) | `0x52` | `0x00FF4AB5` | `0xAD52FF00` |
| Blanco (modo de iluminación) | `0x4A` | `0x00FF52AD` | `0xB54AFF00` |

*(Nota: el mando usa NEC estándar con address `0x00`, por eso el receptor LSB-first de M5Stack lo muestra como `0xFF00` incluyendo el byte inverso. Las 21 teclas están verificadas con el banco de pruebas `01-receptor-ir-nec` sobre el mando real "Practical Series II" de la bombilla).*
