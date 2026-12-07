#include "NecTransmitter.h"
#include "driver/gpio.h"

namespace {

// Símbolo RMT: mark (nivel alto) seguido de space (nivel bajo).
inline rmt_symbol_word_t makeSymbol(uint32_t markUs, uint32_t spaceUs) {
    rmt_symbol_word_t s{};
    s.level0    = 1;
    s.duration0 = markUs;
    s.level1    = 0;
    s.duration1 = spaceUs;
    return s;
}

// El último símbolo NEC necesita un espacio final suficiente para que el RMT
// cierre la transacción (mismo valor que el ejemplo oficial de ESP-IDF).
constexpr uint32_t NEC_ENDING_SPACE_US = 0x7FFF;

} // namespace

bool NecTransmitter::begin() {
    return begin(Config{});
}

bool NecTransmitter::begin(const Config& cfg) {
    _cfg = cfg;

    rmt_tx_channel_config_t txConfig = {};
    txConfig.gpio_num          = static_cast<gpio_num_t>(_cfg.pin);
    txConfig.clk_src           = RMT_CLK_SRC_DEFAULT;
    txConfig.resolution_hz     = _cfg.resolutionHz;
    txConfig.mem_block_symbols = _cfg.memBlockSymbols;
    txConfig.trans_queue_depth = _cfg.queueDepth;
    txConfig.flags.init_level  = 0; // La línea IR descansa a nivel bajo
    txConfig.flags.invert_out  = _cfg.invertOut ? 1 : 0;

    if (rmt_new_tx_channel(&txConfig, &_txChan) != ESP_OK) {
        _txChan = nullptr;
        return false;
    }

    rmt_copy_encoder_config_t copyConfig = {};
    if (rmt_new_copy_encoder(&copyConfig, &_copyEncoder) != ESP_OK) {
        end();
        return false;
    }

    rmt_carrier_config_t carrierConfig = {};
    carrierConfig.frequency_hz              = _cfg.carrierHz;
    carrierConfig.duty_cycle                = _cfg.dutyCycle;
    carrierConfig.flags.polarity_active_low = 0;
    carrierConfig.flags.always_on           = 0;

    if (rmt_apply_carrier(_txChan, &carrierConfig) != ESP_OK) {
        end();
        return false;
    }

    if (rmt_enable(_txChan) != ESP_OK) {
        end();
        return false;
    }

    // Máxima capacidad de drive en la puerta del MOSFET del LED IR para
    // conmutar la portadora a 38 kHz con flancos más limpios.
    gpio_set_drive_capability(static_cast<gpio_num_t>(_cfg.pin), GPIO_DRIVE_CAP_3);

    _lastError = ESP_OK;
    return true;
}

void NecTransmitter::end() {
    if (_copyEncoder != nullptr) {
        rmt_del_encoder(_copyEncoder);
        _copyEncoder = nullptr;
    }
    if (_txChan != nullptr) {
        rmt_disable(_txChan);
        rmt_del_channel(_txChan);
        _txChan = nullptr;
    }
}

size_t NecTransmitter::buildFrame(uint16_t address, uint8_t command) {
    size_t n = 0;

    // Cabecera NEC: 9 ms de mark + 4.5 ms de space
    _symbols[n++] = makeSymbol(NecTiming::HEADER_MARK_US, NecTiming::HEADER_SPACE_US);

    // 32 bits LSB-first: addr_lo, addr_hi, cmd, ~cmd
    const uint8_t bytes[4] = {
        static_cast<uint8_t>(address & 0xFF),
        static_cast<uint8_t>((address >> 8) & 0xFF),
        command,
        static_cast<uint8_t>(~command),
    };

    for (uint8_t byte : bytes) {
        for (int bit = 0; bit < 8; ++bit) {
            const bool one = ((byte >> bit) & 0x01) != 0;
            _symbols[n++] = makeSymbol(
                NecTiming::BIT_MARK_US,
                one ? NecTiming::BIT1_SPACE_US : NecTiming::BIT0_SPACE_US
            );
        }
    }

    // Pulso de parada + espacio de cierre
    _symbols[n++] = makeSymbol(NecTiming::BIT_MARK_US, NEC_ENDING_SPACE_US);
    return n;
}

size_t NecTransmitter::buildRepeat() {
    size_t n = 0;
    _symbols[n++] = makeSymbol(NecTiming::HEADER_MARK_US, NecTiming::REPEAT_SPACE_US);
    _symbols[n++] = makeSymbol(NecTiming::BIT_MARK_US, NEC_ENDING_SPACE_US);
    return n;
}

bool NecTransmitter::transmit() {
    if (_txChan == nullptr || _copyEncoder == nullptr || _symbolCount == 0) {
        _lastError = ESP_ERR_INVALID_STATE;
        return false;
    }

    rmt_transmit_config_t txConfig = {};
    txConfig.loop_count      = 0; // Sin repetición
    txConfig.flags.eot_level = 0; // Nivel bajo al terminar

    const size_t bytes = _symbolCount * sizeof(rmt_symbol_word_t);
    esp_err_t err = rmt_transmit(_txChan, _copyEncoder, _symbols, bytes, &txConfig);
    if (err != ESP_OK) {
        _lastError = err;
        return false;
    }

    err = rmt_tx_wait_all_done(_txChan, _cfg.waitTimeoutMs);
    if (err != ESP_OK) {
        _lastError = err;
        return false;
    }

    _lastError = ESP_OK;
    _frameCount++;
    return true;
}

bool NecTransmitter::setCarrierDuty(float duty) {
    if (_txChan == nullptr || duty <= 0.0f || duty >= 1.0f) {
        return false;
    }

    rmt_carrier_config_t carrierConfig = {};
    carrierConfig.frequency_hz              = _cfg.carrierHz;
    carrierConfig.duty_cycle                = duty;
    carrierConfig.flags.polarity_active_low = 0;
    carrierConfig.flags.always_on           = 0;

    if (rmt_apply_carrier(_txChan, &carrierConfig) != ESP_OK) {
        return false;
    }
    _cfg.dutyCycle = duty;
    return true;
}

bool NecTransmitter::sendNec(uint8_t address, uint8_t command) {
    // NEC estándar: address seguido de su complemento a 1.
    const uint8_t addressInv = static_cast<uint8_t>(~address);
    const uint16_t addressField = static_cast<uint16_t>(address) |
                                  (static_cast<uint16_t>(addressInv) << 8);
    return sendRawNec(addressField, command);
}

bool NecTransmitter::sendRawNec(uint16_t address, uint8_t command) {
    _symbolCount = buildFrame(address, command);
    return transmit();
}

bool NecTransmitter::sendRepeat() {
    _symbolCount = buildRepeat();
    return transmit();
}

bool NecTransmitter::sendCarrierBurst(uint32_t durationMs) {
    if (_txChan == nullptr || _copyEncoder == nullptr || durationMs == 0) {
        _lastError = ESP_ERR_INVALID_ARG;
        return false;
    }

    // Un símbolo de ~32 ms en nivel alto; el carrier se modula sobre el nivel alto.
    rmt_symbol_word_t symbol = makeSymbol(32000, 10);
    const int loops = static_cast<int>((durationMs + 31) / 32);

    rmt_transmit_config_t txConfig = {};
    txConfig.loop_count      = loops;
    txConfig.flags.eot_level = 0;

    esp_err_t err = rmt_transmit(_txChan, _copyEncoder, &symbol,
                                 sizeof(symbol), &txConfig);
    if (err == ESP_OK) {
        err = rmt_tx_wait_all_done(_txChan, static_cast<int>(durationMs) + 500);
    }

    _lastError = err;
    return err == ESP_OK;
}
