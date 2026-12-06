# Retos M5StickS3 + Bombilla LED RGB IR

Repositorio de proyectos y experimentos utilizando la placa **M5StickS3 (ESP32-S3-PICO-1-N8R8)** y una bombilla inteligente RGB controlada por infrarrojos (protocolo NEC 38 kHz).

Cada carpeta numerada (`00-...`, `01-...`, etc.) es un proyecto **PlatformIO** independiente con su propio código fuente y configuración.

## Documentación General
- [**Plan de Proyecto (`docs/PLAN_DE_PROYECTO.md`)**](./docs/PLAN_DE_PROYECTO.md): Especificaciones de hardware del M5StickS3, arquitectura y diseño técnico.
- [**Hoja de Ruta (`docs/HOJA_DE_RUTA.md`)**](./docs/HOJA_DE_RUTA.md): Roadmap paso a paso desde la Fase 0 ("Hola Mundo") hasta las siguientes fases.

---

## Índice de Proyectos

| Nº | Carpeta | Descripción | Estado |
| :---: | :--- | :--- | :---: |
| **00** | [`00-hola-mundo-sticks3`](./00-hola-mundo-sticks3/) | **Fase 0:** Proyecto base "Hola Mundo" para validar entorno PlatformIO, pantalla LCD ST7789P3, botones (`BtnA`/`BtnB`), IMU, batería y Monitor Serie USB-C. | Completado ✅ |
| **01** | [`01-receptor-ir-nec`](./01-receptor-ir-nec/) | **Fases 1, 1.5 y 1.6:** Banco de pruebas del receptor IR NEC (`GPIO 42`, RMT RX) con librería modular `lib/IRNec`, decodificación multi-trama, tolerancias ±25 %, motivos de error, estadísticas `OK/RPT/ERR`, historial, volcado RAW y vista de teclado de 21 botones con atenuación a 2 s. | Completado ✅ (21/21 teclas) |
| **02** | [`02-mando-web-rgb`](./02-mando-web-rgb/) | **Fase 2 (v1):** Mando virtual por WiFi (SoftAP `StickS3-RGB`) con las 21 teclas ya verificadas del mando VARICART; emisión NEC por RMT TX en `GPIO 46`. **Fase 3 (v2):** clonación y persistencia en NVS. | En planificación |

---

## Hardware Base Común (M5StickS3 - SKU: K150)
- **SoC:** `ESP32-S3-PICO-1-N8R8` (8MB Flash QIO, 8MB Octal PSRAM)
- **IR TX (Emisor):** `GPIO 46` (requiere activar `M5.Power.setExtOutput(true)`)
- **IR RX (Receptor):** `GPIO 42` (requiere periférico RMT y desactivar altavoz con `M5.Speaker.end()`)
- **Pantalla LCD:** `ST7789P3` (135x240 px)
- **Botones de usuario:** `BtnA` (`GPIO 11`) y `BtnB` (`GPIO 12`)
- **IMU 6 ejes:** `BMI270` (`I2C 0x68`, `SDA=G47`, `SCL=G48`)
- **Audio:** Codec `ES8311` (`I2C 0x18`) + Micrófono MEMS + Altavoz `AW8737`
