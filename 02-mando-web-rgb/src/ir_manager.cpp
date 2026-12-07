#include "ir_manager.h"

bool IRManager::begin() {
    _status = Status{};
    return initTx(Config::IR_TX_PIN, false);
}

bool IRManager::initTx(int pin, bool invertOut) {
    const float previousDuty = _duty;

    NecTransmitter::Config txConfig;
    txConfig.pin              = pin;
    txConfig.resolutionHz     = Config::RMT_RESOLUTION_HZ;
    txConfig.carrierHz        = Config::NEC_CARRIER_HZ;
    txConfig.dutyCycle        = Config::NEC_DUTY_CYCLE;
    txConfig.waitTimeoutMs    = Config::NEC_TX_TIMEOUT_MS;
    txConfig.invertOut        = invertOut;

    _tx.end();
    _status.ready  = _tx.begin(txConfig);
    _duty          = Config::NEC_DUTY_CYCLE;
    _repeatCount   = Config::NEC_REPEAT_COUNT;
    _txPin         = pin;

    // Conservar el duty ajustado en caliente al cambiar de LED
    if (_status.ready && previousDuty > 0 && previousDuty != Config::NEC_DUTY_CYCLE) {
        _tx.setCarrierDuty(previousDuty);
        _duty = previousDuty;
    }

    if (_status.ready) {
        Serial.printf("[IR] Emisor NEC listo en GPIO %d%s (portadora %lu Hz, duty %.2f)\n",
                      pin,
                      invertOut ? " invertido" : "",
                      static_cast<unsigned long>(Config::NEC_CARRIER_HZ),
                      static_cast<double>(_duty));
    } else {
        Serial.printf("[IR][ERROR] No se pudo inicializar RMT TX en GPIO %d (err 0x%X)\n",
                      pin,
                      static_cast<unsigned>(_tx.lastError()));
    }
    return _status.ready;
}

bool IRManager::switchTxPin(int pin, bool invertOut) {
    return initTx(pin, invertOut);
}

bool IRManager::sendButton(uint8_t id) {
    if (!_status.ready) {
        return false;
    }

    const IRButton* button = findButtonById(id);
    if (button == nullptr) {
        Serial.printf("[IR][WARN] Boton desconocido: id=%u\n", static_cast<unsigned>(id));
        return false;
    }

    const bool ok = [&]() {
        bool sent = _tx.sendNec(static_cast<uint8_t>(button->address & 0xFF), button->command);
        if (sent) {
            sent = sendRepeats();
        }
        return sent;
    }();
    recordSend(button->id, button->address, button->command, ok);

    if (ok) {
        Serial.printf("[IR] Boton %2u %-5s | Addr 0x%04X | Cmd 0x%02X | t=%lu ms\n",
                      static_cast<unsigned>(button->id),
                      button->name,
                      button->address,
                      button->command,
                      static_cast<unsigned long>(_status.lastSentMillis));
    } else {
        Serial.printf("[IR][ERROR] Fallo al enviar %s (err 0x%X)\n",
                      button->name,
                      static_cast<unsigned>(_tx.lastError()));
    }
    return ok;
}

bool IRManager::sendRawNec(uint16_t address, uint8_t command) {
    if (!_status.ready) {
        return false;
    }

    const bool ok = [&]() {
        bool sent = _tx.sendRawNec(address, command);
        if (sent) {
            sent = sendRepeats();
        }
        return sent;
    }();
    const IRButton* known = findButtonByCommand(command);
    recordSend(known != nullptr ? known->id : 0, address, command, ok);

    Serial.printf("[IR] Raw %s | Addr 0x%04X | Cmd 0x%02X\n",
                  ok ? "OK" : "ERROR", address, command);
    return ok;
}

bool IRManager::sendCarrierBurst(uint32_t durationMs) {
    return _status.ready && _tx.sendCarrierBurst(durationMs);
}

bool IRManager::setCarrierDuty(float duty) {
    if (!_status.ready || !_tx.setCarrierDuty(duty)) {
        return false;
    }
    _duty = duty;
    return true;
}

void IRManager::setRepeatCount(uint8_t count) {
    _repeatCount = count;
}

bool IRManager::sendRepeats() {
    for (uint8_t i = 0; i < _repeatCount; ++i) {
        delay(Config::NEC_REPEAT_GAP_MS);
        if (!_tx.sendRepeat()) {
            return false;
        }
    }
    return true;
}

const IRButton* IRManager::lastButton() const {
    return findButtonById(_status.lastButtonId);
}

void IRManager::recordSend(uint8_t id, uint16_t address, uint8_t command, bool ok) {
    _status.lastOk         = ok;
    _status.lastButtonId   = id;
    _status.lastAddress    = address;
    _status.lastCommand    = command;
    _status.lastSentMillis = millis();
    if (ok) {
        _status.sendCount++;
    }
}
