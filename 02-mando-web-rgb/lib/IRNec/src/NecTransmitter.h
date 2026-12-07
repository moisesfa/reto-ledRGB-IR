#pragma once

#include <Arduino.h>
#include "driver/rmt_tx.h"
#include "NecDecode.h"

// Emisor NEC sobre el periférico RMT TX del ESP32-S3.
// Genera la trama NEC estándar (dirección de 16 bits + comando + inverso) con
// portadora de 38 kHz y ciclo de trabajo del 33 %.
class NecTransmitter {
public:
    struct Config {
        int      pin              = 46;       // GPIO 46 en M5StickS3
        uint32_t resolutionHz     = 1000000;  // 1 us por tick
        size_t   memBlockSymbols  = 64;       // Bloque RMT suficiente para 34 símbolos
        size_t   queueDepth       = 4;
        uint32_t carrierHz        = 38000;    // Portadora NEC estándar
        // Fracción 0..1. El driver multiplica total_ticks * duty_cycle; usar 33.0
        // provoca el assert rmt_ll_tx_set_carrier_high_low_ticks en ESP-IDF 5.5.
        float    dutyCycle        = 0.33f;
        int      waitTimeoutMs    = 200;      // Espera a que termine la trama
        bool     invertOut        = false;    // Para LED externo en baja (encendido con nivel bajo)
    };

    static constexpr size_t FRAME_SYMBOLS  = 1 + 32 + 1; // Cabecera + 32 bits + stop
    static constexpr size_t REPEAT_SYMBOLS = 1 + 1;      // Cabecera repeat + stop

    NecTransmitter() = default;

    bool begin();
    bool begin(const Config& cfg);
    void end();

    // Emite una trama NEC estándar a partir de una dirección lógica de 8 bits:
    // el byte alto se rellena automáticamente con ~address (0x00 -> 0xFF).
    bool sendNec(uint8_t address, uint8_t command);

    // Emite una trama NEC con el campo de dirección de 16 bits tal cual
    // (útil para mandos extendidos o códigos arbitrarios).
    // `address` se envía en orden LSB-first: byte bajo, byte alto.
    bool sendRawNec(uint16_t address, uint8_t command);

    // Emite una trama de repetición NEC (~9 ms + ~2.25 ms).
    bool sendRepeat();

    // Diagnóstico: portadora de 38 kHz continua durante `durationMs`
    // (para ver el LED IR con la cámara de un móvil).
    bool sendCarrierBurst(uint32_t durationMs);

    // Ajusta el ciclo de trabajo de la portadora en caliente (fracción 0..1).
    // Permite experimentar con el alcance sin reflashear.
    bool setCarrierDuty(float duty);
    float carrierDuty() const { return _cfg.dutyCycle; }

    uint32_t frameCount()   const { return _frameCount; }
    esp_err_t lastError()   const { return _lastError; }

private:
    size_t buildFrame(uint16_t address, uint8_t command);
    size_t buildRepeat();
    bool   transmit();

    Config               _cfg{};
    rmt_channel_handle_t _txChan      = nullptr;
    rmt_encoder_handle_t _copyEncoder = nullptr;

    rmt_symbol_word_t    _symbols[FRAME_SYMBOLS]{};
    size_t               _symbolCount = 0;
    uint32_t             _frameCount  = 0;
    esp_err_t            _lastError   = ESP_OK;
};
