#include "NecReceiver.h"
#include <string.h>

bool IRAM_ATTR NecReceiver::onRxDoneCallback(
    rmt_channel_handle_t,
    const rmt_rx_done_event_data_t* edata,
    void* user_data
) {
    auto* self = static_cast<NecReceiver*>(user_data);
    if (self != nullptr && edata != nullptr) {
        self->_rxSymbolNum = edata->num_symbols;
        self->_rxDone      = true;
    }
    return true;
}

bool NecReceiver::begin() {
    return begin(Config{});
}

bool NecReceiver::begin(const Config& cfg) {
    _cfg = cfg;

    rmt_rx_channel_config_t rx_chan_config = {
        .gpio_num          = static_cast<gpio_num_t>(_cfg.pin),
        .clk_src           = RMT_CLK_SRC_DEFAULT,
        .resolution_hz     = _cfg.resolutionHz,
        .mem_block_symbols = _cfg.memBlockSymbols,
    };

    if (rmt_new_rx_channel(&rx_chan_config, &_rxChan) != ESP_OK) {
        return false;
    }

    rmt_rx_event_callbacks_t cbs = {
        .on_recv_done = &NecReceiver::onRxDoneCallback,
    };

    if (rmt_rx_register_event_callbacks(_rxChan, &cbs, this) != ESP_OK) {
        return false;
    }

    if (rmt_enable(_rxChan) != ESP_OK) {
        return false;
    }

    if (!startReceive()) {
        end();
        return false;
    }
    return true;
}

void NecReceiver::end() {
    if (_rxChan != nullptr) {
        rmt_disable(_rxChan);
        rmt_del_channel(_rxChan);
        _rxChan = nullptr;
    }
}

bool NecReceiver::startReceive() {
    if (_rxChan == nullptr) {
        return false;
    }

    rmt_receive_config_t receive_config = {
        .signal_range_min_ns = _cfg.signalRangeMinNs,
        .signal_range_max_ns = _cfg.signalRangeMaxNs,
    };

    _rxDone = false;
    return rmt_receive(_rxChan, _rxBuffer, sizeof(_rxBuffer), &receive_config) == ESP_OK;
}

size_t NecReceiver::poll(NecFrame* frames, size_t maxFrames) {
    if (!_rxDone || frames == nullptr || maxFrames == 0) {
        return 0;
    }

    const size_t count = (_rxSymbolNum <= BUFFER_SYMBOLS) ? _rxSymbolNum : BUFFER_SYMBOLS;
    memcpy(_lastSymbols, _rxBuffer, count * sizeof(rmt_symbol_word_t));
    _lastSymbolCount = count;
    _rxDone = false;

    NecError err = NecError::NONE;
    size_t n = decodeNecFrames(_lastSymbols, _lastSymbolCount, frames, maxFrames, &err);

    for (size_t i = 0; i < n; i++) {
        if (frames[i].repeat) {
            _repeatCount++;
        } else if (frames[i].valid) {
            _okCount++;
        }
    }

    _lastError = err;
    if (err != NecError::NONE) {
        _errorCount++;

        // Si no se decodificó ninguna trama, se devuelve una pseudo-trama de error
        // para que la pantalla pueda mostrar el motivo.
        if (n == 0) {
            frames[0] = NecFrame{};
            frames[0].error     = err;
            frames[0].symbols   = _lastSymbolCount;
            frames[0].timestamp = millis();
            n = 1;
        }
    }

    // Re-armar RMT RX inmediatamente para la siguiente trama (igual que el ejemplo oficial).
    // Si falla, se reintenta una vez antes de rendirse.
    if (!startReceive()) {
        startReceive();
    }
    return n;
}

void NecReceiver::resetStats() {
    _okCount         = 0;
    _repeatCount     = 0;
    _errorCount      = 0;
    _lastError       = NecError::NONE;
    _lastSymbolCount = 0;
}

void NecReceiver::dumpLastPulsesToSerial(Stream& serial) const {
    if (_lastSymbolCount == 0) {
        serial.println("[RAW] Todavía no se ha capturado ninguna trama IR.");
        return;
    }

    serial.printf("=== IR RAW DUMP (%u symbols) ===\n", static_cast<unsigned>(_lastSymbolCount));
    serial.println("Idx | Level0 Dur0 (us) | Level1 Dur1 (us)");
    serial.println("----+------------------+-----------------");
    for (size_t i = 0; i < _lastSymbolCount; i++) {
        const int32_t p0 = _lastSymbols[i].level0 ? _lastSymbols[i].duration0 : -static_cast<int32_t>(_lastSymbols[i].duration0);
        const int32_t p1 = _lastSymbols[i].level1 ? _lastSymbols[i].duration1 : -static_cast<int32_t>(_lastSymbols[i].duration1);
        serial.printf("%3u | %16ld | %15ld\n",
                      static_cast<unsigned>(i),
                      static_cast<long>(p0),
                      static_cast<long>(p1));
    }
    serial.println("================================\n");
}
