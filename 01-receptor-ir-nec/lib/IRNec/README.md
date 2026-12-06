# Librería `IRNec` (RMT RX para ESP32-S3 / M5StickS3)

Librería modular para capturar y decodificar tramas infrarrojas **NEC** (estándar y extendido) utilizando el periférico hardware **RMT** (`driver/rmt_rx.h`) de ESP-IDF.

## Características
- Basada en las especificaciones y ejemplo oficial de **M5Stack StickS3** (`GPIO 42`, `1 MHz` = `1 µs/tick`).
- **Independiente de M5Unified/M5GFX:** Solo depende del driver nativo RMT de ESP-IDF.
- **Protección de longitud de buffer:** Verifica `count >= 33` símbolos antes de decodificar los 32 bits de datos.
- **Doble representación:**
  - `raw` (LSB-first): Formato oficial de M5Stack (`[~cmd:8][cmd:8][addr_hi:8][addr_lo:8]`).
  - `necToConventional()` (MSB-first): Formato habitual en tablas online de mandos RGB (`0x00F7C03F`).
- **Detección de NEC Estándar vs NEC Extendido:** Identifica automáticamente si el campo `address` incluye su byte inverso (`addr_lo ^ addr_hi == 0xFF`) o si es una dirección extendida de 16 bits.
- **Contadores de diagnóstico:** Tramas válidas (`OK`), repeticiones (`RPT`) y tramas inválidas/ruido (`ERR`).
