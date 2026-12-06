# Plan de Proyecto y Hoja de Ruta: Controlador y Clonador IR RGB con M5StickS3

## 1. Resumen del Proyecto
Desarrollo de un sistema autónomo basado en la placa **M5StickS3 (ESP32-S3)** para controlar una bombilla LED RGB por infrarrojos (tipo E27 con mando de 24 botones) y clonar los códigos de su mando a distancia original.

El dispositivo creará su propio Punto de Acceso WiFi (**SoftAP**) y alojará una interfaz web interactiva (mando virtual + panel de clonación en vivo), apoyándose además en la pantalla LCD integrada y los botones físicos del M5StickS3 para el control directo y el diagnóstico de señales IR.

---

## 2. Especificaciones de Hardware (M5StickS3 - SKU: K150)

### 2.1. Componentes Integrados Utilizados
| Componente | Especificación / Pin GPIO | Función en el Proyecto |
| :--- | :--- | :--- |
| **SoC** | `ESP32-S3-PICO-1-N8R8` | Dual-core 240MHz, 8MB Flash QIO, 8MB Octal PSRAM, Wi-Fi 2.4 GHz |
| **Emisor IR (TX)** | `GPIO 46` | Envío de tramas NEC moduladas a 38 kHz hacia la bombilla RGB |
| **Receptor IR (RX)** | `GPIO 42` | Captura y decodificación de tramas del mando físico para clonación |
| **Pantalla LCD** | `ST7789P3` (135x240 px) | Visualización de red WiFi, IP, estado de batería, último comando y modo actual |
| **Botón A (`BtnA`)** | `GPIO 11` | Control rápido local (ON/OFF y ciclo de colores principales sin móvil) |
| **Botón B (`BtnB`)** | `GPIO 12` | Conmutación entre *Modo Mando* y *Modo Aprendizaje / Inspector IR* |
| **PMIC** | `M5PM1` (I2C `0x6E`) | Gestión de energía, lectura de batería y habilitación de línea `EXT_5V` |

### 2.2. Requisitos Críticos de Hardware del M5StickS3
1. **Habilitación de Alimentación IR (`EXT_5V_EN`):**
   - `M5Unified` apaga por defecto la salida de 5V (`EXT_5V`), dejando sin alimentación al circuito transmisor y receptor IR interno.
   - **Solución:** Invocar `M5.Power.setExtOutput(true)` durante el arranque.
2. **Aislamiento de Ruido del Amplificador de Audio:**
   - El amplificador de audio (`AW8737`) acopla interferencias eléctricas en la línea del receptor IR (`GPIO 42`), impidiendo la recepción limpia.
   - **Solución:** Invocar `M5.Speaker.end()` antes de iniciar la recepción IR.
3. **Uso Obligatorio del Periférico Hardware RMT:**
   - El receptor IR en `GPIO 42` requiere captura mediante el periférico **RMT** (`driver/rmt_rx.h` y `driver/rmt_tx.h`) del ESP32-S3.
4. **Distancia de Clonación:**
   - Para evitar saturación del fotodiodo receptor durante la clonación, el mando físico debe apuntarse al M5StickS3 a una distancia mínima recomendada de **30 cm**.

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
└── 02-mando-web-rgb/           # Proyecto 02 (Fases 2-6): v1 mando web IR + v2 clonador (SoftAP)
    ├── platformio.ini
    ├── lib/
    │   └── IRNec/              # Librería IRNec ampliada con NecTransmitter (RMT TX 38kHz)
    ├── include/
    │   ├── config.h
    │   ├── ir_codes.h
    │   ├── ir_manager.h
    │   ├── ui_display.h
    │   └── web_ui.h
    └── src/
        ├── main.cpp
        ├── ir_manager.cpp
        └── ui_display.cpp
```

### 3.2. Módulos Principales
1. **`IRManager` (Motor Infrarrojo):**
   - **Transmisión (RMT TX):** Codifica dirección (`uint16_t address`) y comando (`uint8_t command`) en formato NEC estándar o extendido (32 bits + pulso de parada) con portadora de 38 kHz y ciclo de trabajo del 33 %.
   - **Recepción (RMT RX):** Captura símbolos de pulso/espacio en un buffer RMT y valida las marcas NEC (Header: 9000µs/4500µs, Bit 0: 560µs/560µs, Bit 1: 560µs/1690µs). En la **v1 (Fase 2)** el RX no se usa; se incorpora en la **Fase 3** para la clonación.
   - **Tabla de botones:** Los 21 códigos verificados del mando VARICART (`address = 0x00`) viven como **tabla fija en flash** (`include/ir_codes.h`) en la v1. La persistencia en NVS (`Preferences`) llega en la **Fase 3**, cuando exista clonación.
2. **`WebServer & Captive Portal` (Modo Punto de Acceso):**
   - Crea la red WiFi `StickS3-RGB` con IP estática `192.168.4.1`.
   - Servidor DNS en puerto 53 para redirigir automáticamente cualquier dominio al mando web (Portal Cautivo).
   - **Endpoints API REST — v1 (Fase 2):**
     - `GET /` -> Interfaz web del mando de 21 botones.
     - `GET /api/buttons` -> Lista en JSON de los 21 botones (id, nombre, color, comando).
     - `POST /api/send` -> Emite el código del botón indicado (`id=1..21`).
     - `GET /api/status` -> Estado actual: batería, clientes WiFi y último botón enviado.
   - **Endpoints añadidos en la v2 (Fase 3, clonación):**
     - `POST /api/learn` -> Activa la espera de un botón del mando físico para asociarlo al botón virtual seleccionado y guardarlo en NVS.
     - `POST /api/reset` -> Restaura los 21 botones a los códigos de fábrica.
     - `GET /api/status` ampliado con el modo aprendizaje y el último código IR capturado.
3. **`UIDisplay` (Interfaz en Pantalla LCD ST7789P3):**
   - Cabecera con nombre del WiFi, IP (`192.168.4.1`), número de clientes conectados y porcentaje/voltaje de batería.
   - Panel central dinámico con indicador visual del color enviado, nombre del botón y trama hexadecimal (`ADDR`, `CMD`, `RAW`).
   - Vista especial de **"Modo Escucha / Clonación"** a partir de la Fase 3, activable desde la web o con `BtnB`.

---

## 4. Mapeo del Mando RGB (VARICART 21 teclas, NEC estándar `Address 0x00`)

Confirmado con capturas reales del mando de la bombilla:

| Tecla | Cmd | Código MSB | Raw M5 (LSB) |
| :--- | :---: | :--- | :--- |
| CH− | `0x45` | `0x00FFA25D` | `0xBA45FF00` |
| CH | `0x46` | `0x00FF629D` | `0xB946FF00` |
| CH+ | `0x47` | `0x00FFE21D` | `0xB847FF00` |
| ⏮ | `0x44` | `0x00FF22DD` | `0xBB44FF00` |
| ⏭ | `0x40` | `0x00FF02FD` | `0xBF40FF00` |
| ⏯ | `0x43` | `0x00FFC23D` | `0xBC43FF00` |
| VOL− | `0x07` | `0x00FFE01F` | `0xF807FF00` |
| VOL+ | `0x15` | `0x00FFA857` | `0xEA15FF00` |
| EQ | `0x09` | `0x00FF906F` | `0xF609FF00` |
| 0 | `0x16` | `0x00FF6897` | `0xE916FF00` |
| 100+ | `0x19` | `0x00FF9867` | `0xE619FF00` |
| 200+ | `0x0D` | `0x00FFB04F` | `0xF20DFF00` |
| 1 | `0x0C` | `0x00FF30CF` | `0xF30CFF00` |
| 2 | `0x18` | `0x00FF18E7` | `0xE718FF00` |
| 3 | `0x5E` | `0x00FF7A85` | `0xA15EFF00` |
| 4 | `0x08` | `0x00FF10EF` | `0xF708FF00` |
| 5 | `0x1C` | `0x00FF38C7` | `0xE31CFF00` |
| 6 | `0x5A` | `0x00FF5AA5` | `0xA55AFF00` |
| 7 | `0x42` | `0x00FF42BD` | `0xBD42FF00` |
| 8 | `0x52` | `0x00FF4AB5` | `0xAD52FF00` |
| 9 | `0x4A` | `0x00FF52AD` | `0xB54AFF00` |

*(Nota: el mando usa NEC estándar con address `0x00`, por eso el receptor LSB-first de M5Stack lo muestra como `0xFF00` incluyendo el byte inverso. Las 21 teclas están verificadas con el banco de pruebas `01-receptor-ir-nec`).*
