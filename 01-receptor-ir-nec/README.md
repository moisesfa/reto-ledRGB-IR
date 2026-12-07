# 01 - Receptor y Banco de Pruebas IR NEC (`01-receptor-ir-nec`)

Programa receptor de infrarrojos para el **M5StickS3 (ESP32-S3, SKU: K150)** basado en la [documentación oficial de M5Stack para IR NEC](https://docs.m5stack.com/en/arduino/m5sticks3/ir_nec), estructurado de forma modular con la librería privada `lib/IRNec`.

## Objetivo
Evaluar la recepción de los 24 botones del mando a distancia de la bombilla RGB, verificar la tasa de acierto (`OK / RPT / ERR`) y obtener los códigos exactos (`Address`, `Command`, `Raw LSB` y `MSB`) antes de construir el mando web.

---

## Arquitectura Modular

```text
01-receptor-ir-nec/
├── platformio.ini
├── README.md
├── lib/
│   └── IRNec/                  # Librería modular RMT RX + Decodificador NEC
│       ├── library.json
│       ├── README.md
│       └── src/
│           ├── NecDecode.h
│           ├── NecDecode.cpp
│           ├── NecReceiver.h
│           └── NecReceiver.cpp
└── src/
    ├── main.cpp                # Inicialización M5StickS3, eventos y salida CSV por Serial
    ├── ui_rx.h                 # Vistas de diagnóstico en pantalla 240x135
    └── ui_rx.cpp               # Renderizado sin parpadeo con M5Canvas
```

---

## Requisitos Críticos del M5StickS3 Aplicados
1. **Periférico RMT (`GPIO 42`):** Captura por hardware a `1 MHz` (`1 µs` por tick).
2. **Apagado del Amplificador de Altavoz (`M5.Speaker.end()`):** Evita el acoplamiento de ruido del chip `AW8737` en la línea del receptor IR.
3. **Alimentación IR (`M5.Power.setExtOutput(true)`):** Activa la línea `EXT_5V` que alimenta los transceptores IR internos.
4. **Distancia de Prueba (> 30 cm):** Apunta el mando de frente al M5StickS3 a una distancia de entre **30 cm y 100 cm** (más cerca puede saturar el receptor).

## Robustez de Decodificación (Fase 1.5)
- **Filtro de glitches hardware de 2 µs** (`signal_range_min_ns`): el ESP32-S3 limita el filtro a ~3187 ns (`RMT_LL_MAX_FILTER_VALUE = 255` con APB de 80 MHz); un valor mayor hace que `rmt_receive()` falle y no se reciba nada. El resto del filtrado es por software (búsqueda de cabecera + validación de timings).
- **Búsqueda de cabecera en cualquier posición** del buffer (no se asume `symbols[0]`).
- **Decodificación multi-trama**: una captura puede contener trama + repeats concatenados (hasta 8 por buffer).
- **Tolerancia ±25 %** en cabecera/repeat y umbral de bit en el punto medio (1125 µs).
- **Motivos de error explícitos**: `Sin cabecera NEC`, `Trama incompleta`, `Timing fuera de rango`, `Inverso de comando incorrecto`.

---

## Uso de los Botones Físicos
- **`BtnA` (Frontal grande - `GPIO 11`):** Reinicia los contadores (`OK`, `RPT`, `ERR`) y limpia el historial.
- **`BtnB` (Lateral derecho - `GPIO 12`):** Alterna entre las 4 vistas en pantalla:
  1. **`[Ultimo]`:** Muestra el último botón recibido con su `Addr`, `Cmd`, `Raw (M5)` y `MSB Hex`, indicando si es `NEC-STD`, `NEC-EXT`, `REPEAT` o `NO NEC`.
  2. **`[Historial]`:** Lista las últimas 5 tramas NEC válidas recibidas.
  3. **`[RAW Serial]`:** Muestra en pantalla la duración de la cabecera y vuelca todos los pulsos en microsegundos por el Monitor Serie.
  4. **`[Teclado]`:** Rejilla con las 21 teclas numeradas (1 arriba-izquierda, 21 abajo-derecha) según el mando de la bombilla (Magic Lighting); la tecla pulsada se resalta en verde y se atenúa a los 2 segundos. El pie muestra `Tecla N · Cmd 0xNN`. Solo las tramas de datos actualizan el resaltado (los `REPEAT` no llevan comando y no lo refrescan). Las etiquetas corresponden a las funciones reales (On/Auto/Off, velocidad/efecto/brillo y colores).

---

## Compilación y Carga

```bash
# Compilar
~/.platformio/penv/bin/pio run

# Subir al M5StickS3
~/.platformio/penv/bin/pio run -t upload

# Abrir Monitor Serie (115200 baudios)
~/.platformio/penv/bin/pio device monitor
```
