#pragma once

#include <Arduino.h>
#include "driver/rmt_rx.h"
#include "NecDecode.h"

class NecReceiver {
public:
    struct Config {
        int      pin              = 42;        // GPIO 42 en M5StickS3
        uint32_t resolutionHz     = 1000000;   // 1 us por tick (oficial M5)
        size_t   memBlockSymbols  = 128;       // 128 símbolos en bloque RMT (oficial M5)
        uint32_t signalRangeMinNs = 2000;      // Filtro de glitches hardware: máx. ~3187 ns con APB 80 MHz (RMT_LL_MAX_FILTER_VALUE = 255)
        uint32_t signalRangeMaxNs = 20000000;  // Fin de trama a los 20 ms (oficial M5)
    };

    static constexpr size_t BUFFER_SYMBOLS = 128;

    NecReceiver() = default;

    // Inicializa el canal RMT RX y arranca la primera captura
    bool begin();
    bool begin(const Config& cfg);
    void end();

    // Consulta no bloqueante: decodifica TODAS las tramas del último buffer capturado
    // (datos y repeats) en `frames` y rearma automáticamente el RMT RX.
    // Devuelve el número de tramas escritas. Si no hay ninguna válida pero sí error,
    // frames[0] llega con el campo `error` relleno.
    size_t poll(NecFrame* frames, size_t maxFrames);

    // Estadísticas acumuladas para evaluar la calidad de recepción
    uint32_t okCount()     const { return _okCount; }
    uint32_t repeatCount() const { return _repeatCount; }
    uint32_t errorCount()  const { return _errorCount; }
    uint32_t totalCount()  const { return _okCount + _repeatCount + _errorCount; }
    NecError lastError()   const { return _lastError; }
    void     resetStats();

    // Acceso al último buffer de símbolos RMT capturado (para volcado RAW por Serial)
    const rmt_symbol_word_t* lastSymbols() const { return _lastSymbols; }
    size_t                   lastSymbolCount() const { return _lastSymbolCount; }

    // Volcado de pulsos en el mismo formato que dump_pulse_array() oficial
    void dumpLastPulsesToSerial(Stream& serial = Serial) const;

private:
    static bool IRAM_ATTR onRxDoneCallback(
        rmt_channel_handle_t channel,
        const rmt_rx_done_event_data_t* edata,
        void* user_data
    );

    bool startReceive();

    Config               _cfg{};
    rmt_channel_handle_t _rxChan = nullptr;

    rmt_symbol_word_t    _rxBuffer[BUFFER_SYMBOLS]{};
    rmt_symbol_word_t    _lastSymbols[BUFFER_SYMBOLS]{};
    size_t               _lastSymbolCount = 0;

    volatile bool        _rxDone       = false;
    volatile size_t      _rxSymbolNum  = 0;

    uint32_t             _okCount      = 0;
    uint32_t             _repeatCount  = 0;
    uint32_t             _errorCount   = 0;
    NecError             _lastError    = NecError::NONE;
};
