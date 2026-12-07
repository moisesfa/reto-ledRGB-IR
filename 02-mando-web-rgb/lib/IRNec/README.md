# Librería `IRNec` (RMT RX + RMT TX para ESP32-S3 / M5StickS3)

Librería modular para **capturar, decodificar y emitir** tramas infrarrojas **NEC** (estándar y extendido) utilizando el periférico hardware **RMT** de ESP-IDF:

- `NecReceiver` (`driver/rmt_rx.h`): recepción y decodificación en `GPIO 42`.
- `NecTransmitter` (`driver/rmt_tx.h`): emisión en `GPIO 46` con portadora de 38 kHz (nuevo en la Fase 2).

## Características

- Basada en las especificaciones y ejemplos oficiales de **M5Stack StickS3** y ESP-IDF (`1 MHz` = `1 µs/tick`).
- **Independiente de M5Unified/M5GFX:** solo depende del driver nativo RMT de ESP-IDF.
- **Recepción robusta:** búsqueda de cabecera en cualquier posición, decodificación multi-trama, tolerancias ±25 %, motivos de error explícitos y contadores `OK/RPT/ERR`.
- **Emisión NEC completa:** cabecera `9 ms/4.5 ms`, 32 bits LSB-first (`addr`, `~addr`, `cmd`, `~cmd`), pulso de parada y espacio de cierre. `sendNec()` compone el inverso de la dirección; `sendRawNec()` permite enviar un campo de 16 bits ya compuesto.
- **Portadora configurable:** 38 kHz y duty como fracción 0–1 (`0.33f`). Ojo: `rmt_carrier_config_t` documenta 0–100 pero el driver multiplica `total_ticks * duty_cycle`; usar `33.0f` provoca un assert y reinicio.
- **Doble representación en recepción:**
  - `raw` (LSB-first): formato oficial de M5Stack (`[~cmd:8][cmd:8][addr_hi:8][addr_lo:8]`).
  - `necToConventional()` (MSB-first): formato habitual en tablas online de mandos RGB.
- **Detección de NEC estándar vs extendido** y API de repetición (`sendRepeat()`).

## Uso básico

```cpp
#include <NecTransmitter.h>

NecTransmitter tx;

void setup() {
    tx.begin();                                   // GPIO 46, 38 kHz, duty 33 %
    tx.sendNec(0x00, 0x45);                       // On del mando Magic Lighting
    tx.sendRepeat();                              // Trama de repetición NEC
}
```

```cpp
#include <NecReceiver.h>

NecReceiver rx;

void setup() {
    rx.begin();                                   // GPIO 42, 1 µs/tick
}

void loop() {
    NecFrame frames[NecTiming::MAX_FRAMES_PER_BUFFER];
    size_t n = rx.poll(frames, NecTiming::MAX_FRAMES_PER_BUFFER);
    // ...
}
```

> Recuerda llamar a `M5.Power.setExtOutput(true)` y `M5.Speaker.end()` antes de usar el IR del M5StickS3.
