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
| **02** | [`02-mando-web-rgb`](./02-mando-web-rgb/) | **Fases 2–4:** mando web IR con 21 teclas, control local por pantalla/BtnA/BtnB, RTC DS3234 opcional por SPI y hasta 8 horarios semanales persistidos en NVS. | RTC detectado y hora web validada ✅; falta probar ejecución semanal IR |

<details>
<summary>Ver captura del mando web con RTC y programación semanal</summary>

<p align="center">
  <img src="docs/Screenshot_20261213_230109_Chrome.jpg"
       alt="Mando web RGB en móvil con la hora RTC centrada y selección de días semanales"
       width="360">
</p>

</details>

<details>
<summary>Ver foto de la pantalla LCD con la hora RTC</summary>

<p align="center">
  <img src="docs/pantalla.jpg"
       alt="M5StickS3 mostrando el estado del mando IR, la hora RTC y los horarios activos en la pantalla LCD"
       width="720">
</p>

</details>

---

## Hardware Base Común (M5StickS3 - SKU: K150)
- **SoC:** `ESP32-S3-PICO-1-N8R8` (8MB Flash QIO, 8MB Octal PSRAM)
- **IR TX (Emisor):** `GPIO 46` — el LED está en el **borde superior** (extremo opuesto al USB-C), no en la pantalla. Requiere `M5.Power.setExtOutput(true)` y forzar GPIO46 a LOW al arrancar (M5Unified lo deja en alto en ESP32-S3).
- **IR RX (Receptor):** `GPIO 42` (requiere periférico RMT y desactivar altavoz con `M5.Speaker.end()`)
- **LED IR externo opcional:** Grove `PORT.A` (`G9` + 5V) activable con `txpin grove` / `groveh` en el proyecto 02
- **Pantalla LCD:** `ST7789P3` (135x240 px)
- **Botones de usuario:** `BtnA` (`GPIO 11`) y `BtnB` (`GPIO 12`)
- **IMU 6 ejes:** `BMI270` (`I2C 0x68`, `SDA=G47`, `SCL=G48`)
- **Audio:** Codec `ES8311` (`I2C 0x18`) + Micrófono MEMS + Altavoz `AW8737`
