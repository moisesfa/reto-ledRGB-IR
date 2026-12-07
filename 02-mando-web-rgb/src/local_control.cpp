#include "local_control.h"

#include <M5Unified.h>

#include "config.h"

void LocalControl::begin() {
    // El auto-avance del selector se implementa con millis() en update()
    // (Button_Class de M5Unified 0.2.x no ofrece setRepeat/wasRepeat).
}

bool LocalControl::update(IRManager& ir) {
    bool dirty = false;

    // --- BtnA: ejecutar ---
    if (M5.BtnA.wasPressed()) {
        if (_view == View::STATUS) {
            sendToggle(ir);
        } else {
            runSelectedItem(ir);
        }
        dirty = true;
    }

    // --- BtnB: entrar al selector / ítem siguiente / auto-avance mantenido ---
    if (M5.BtnB.wasPressed()) {
        if (_view == View::STATUS) {
            // Entrar al selector en el último ítem usado (nunca en "‹ Volver")
            _view = View::SELECTOR;
            if (_selIndex == SELECTOR_EXIT_INDEX) {
                _selIndex = 0;
            }
            Serial.println("[BTN] Selector abierto");
        } else {
            advanceItem(false);
        }
        _btnBPressMillis   = millis();
        _lastAdvanceMillis = _btnBPressMillis;
        dirty = true;
    } else if (_view == View::SELECTOR && M5.BtnB.isPressed()) {
        // Auto-avance rápido tras mantener BtnB (retención inicial + intervalo)
        const uint32_t heldMs = millis() - _btnBPressMillis;
        if (heldMs >= Config::SELECTOR_HOLD_ADVANCE_MS &&
            millis() - _lastAdvanceMillis >= Config::SELECTOR_ADVANCE_EVERY_MS) {
            advanceItem(true);
            _lastAdvanceMillis = millis();
            dirty = true;
        }
    }

    return dirty;
}

void LocalControl::sendToggle(IRManager& ir) {
    // El IR es solo de ida: si el mando físico o la web cambiaron el estado,
    // el primer toque puede "no hacer nada"; el segundo ya sincroniza.
    const uint8_t id = _bulbOn ? 3 : 1; // 3 = Off, 1 = On
    const bool ok = ir.sendButton(id);
    if (ok) {
        _bulbOn = !_bulbOn;
    }
    Serial.printf("[BTN] Toggle On/Off -> %s (%s)\n",
                  _bulbOn ? "On" : "Off", ok ? "OK" : "ERROR");
}

void LocalControl::runSelectedItem(IRManager& ir) {
    if (_selIndex == SELECTOR_EXIT_INDEX) {
        _view = View::STATUS;
        Serial.println("[BTN] Volver a la vista de estado");
        return;
    }

    const uint8_t id = SELECTOR_ITEMS[_selIndex];
    const IRButton* b = findButtonById(id);
    const bool ok = ir.sendButton(id);
    if (ok) {
        if (id == 1) {
            _bulbOn = true;
        } else if (id == 3) {
            _bulbOn = false;
        }
    }
    Serial.printf("[BTN] Enviar id=%u %s (cmd 0x%02X) -> %s\n",
                  static_cast<unsigned>(id), b ? b->name : "?",
                  b ? b->command : 0, ok ? "OK" : "ERROR");
}

void LocalControl::advanceItem(bool quiet) {
    _selIndex = (_selIndex + 1) % SELECTOR_ITEM_COUNT;

    if (!quiet) {
        const uint8_t id = SELECTOR_ITEMS[_selIndex];
        if (id == 0) {
            Serial.println("[BTN] Selector -> item Volver");
        } else {
            const IRButton* b = findButtonById(id);
            Serial.printf("[BTN] Selector -> item %u %s\n",
                          static_cast<unsigned>(id), b ? b->name : "?");
        }
    }
}
