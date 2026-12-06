#include "ui_rx.h"
#include "keymap.h"

void UiRx::begin() {
    // Rotación 3 (240x135 horizontal), igual que el ejemplo oficial de M5StickS3 IR NEC
    M5.Display.setRotation(3);
    M5.Display.setBrightness(180);
    _canvas.createSprite(M5.Display.width(), M5.Display.height());
}

void UiRx::registerFrame(const NecFrame& frame) {
    _lastFrame = frame;
    _hasFrame  = true;

    if (frame.valid) {
        // Historial: solo tramas NEC válidas (no repeats ni errores)
        for (size_t i = MAX_HISTORY - 1; i > 0; --i) {
            _history[i] = _history[i - 1];
        }
        _history[0] = frame;
        if (_historyCount < MAX_HISTORY) {
            _historyCount++;
        }

        // Vista teclado: identificar la tecla pulsada (solo con tramas de datos)
        _hasKey        = true;
        _lastKeyId     = lookupKeyId(frame.command);
        _lastKeyCmd    = frame.command;
        _lastKeyMillis = millis();
        _keyDimmed     = false;
    }
    // Nota: los REPEAT no llevan comando, así que NO refrescan el resaltado.
    // Si se refrescaran, una tecla nueva cuya trama de datos se descarte haría que
    // los repeats "revivieran" la tecla anterior (fallo de tecla confundida).
}

void UiRx::clearHistory() {
    _hasFrame      = false;
    _lastFrame     = NecFrame{};
    _historyCount  = 0;
    _hasKey        = false;
    _lastKeyId     = 0;
    _lastKeyCmd    = 0;
    _lastKeyMillis = 0;
    _keyDimmed     = false;
}

void UiRx::nextView() {
    uint8_t next = (static_cast<uint8_t>(_viewMode) + 1) % 4;
    _viewMode = static_cast<RxViewMode>(next);
}

bool UiRx::keypadDimPending() const {
    return _hasKey && !_keyDimmed && (millis() - _lastKeyMillis >= KEYPAD_DIM_MS);
}

void UiRx::drawHeader(const NecReceiver& rx) {
    _canvas.fillRect(0, 0, 240, 22, 0x10A2);
    _canvas.setFont(&fonts::Font2);
    _canvas.setTextDatum(middle_left);
    _canvas.setTextColor(TFT_CYAN);
    _canvas.drawString("IR RX G42", 6, 11);

    char statsStr[40];
    snprintf(statsStr, sizeof(statsStr), "OK:%lu RPT:%lu ERR:%lu",
             static_cast<unsigned long>(rx.okCount()),
             static_cast<unsigned long>(rx.repeatCount()),
             static_cast<unsigned long>(rx.errorCount()));

    _canvas.setTextDatum(middle_right);
    _canvas.setTextColor(TFT_WHITE);
    _canvas.drawString(statsStr, 234, 11);
}

void UiRx::drawLastCodeView(const NecReceiver&) {
    if (!_hasFrame) {
        _canvas.drawRoundRect(6, 26, 228, 84, 6, 0x39E7);
        _canvas.setTextDatum(middle_center);
        _canvas.setFont(&fonts::Font2);
        _canvas.setTextColor(TFT_LIGHTGRAY);
        _canvas.drawString("Esperando mando NEC...", 120, 56);
        _canvas.setTextColor(TFT_YELLOW);
        _canvas.drawString("Apunta de frente a > 30 cm", 120, 82);
        return;
    }

    uint16_t borderColor = TFT_RED;
    const char* badgeText = "NO NEC";

    if (_lastFrame.repeat) {
        borderColor = TFT_YELLOW;
        badgeText   = "REPEAT";
    } else if (_lastFrame.valid) {
        borderColor = TFT_GREEN;
        badgeText   = _lastFrame.extended ? "NEC-EXT" : "NEC-STD";
    }

    _canvas.drawRoundRect(6, 25, 228, 85, 6, borderColor);

    // Etiqueta de tipo de trama
    _canvas.fillRoundRect(160, 30, 68, 18, 4, borderColor);
    _canvas.setTextDatum(middle_center);
    _canvas.setFont(&fonts::Font2);
    _canvas.setTextColor(TFT_BLACK);
    _canvas.drawString(badgeText, 194, 39);

    _canvas.setTextDatum(top_left);

    if (_lastFrame.repeat) {
        _canvas.setTextColor(TFT_YELLOW);
        _canvas.drawString("Trama de repeticion NEC", 14, 32);
        if (_historyCount > 0) {
            char prevBuf[48];
            snprintf(prevBuf, sizeof(prevBuf), "Ultimo Cmd: 0x%02X (Addr 0x%04X)",
                     _history[0].command, _history[0].address);
            _canvas.setTextColor(TFT_WHITE);
            _canvas.drawString(prevBuf, 14, 58);
            snprintf(prevBuf, sizeof(prevBuf), "Raw M5: 0x%08lX",
                     static_cast<unsigned long>(_history[0].raw));
            _canvas.setTextColor(TFT_LIGHTGRAY);
            _canvas.drawString(prevBuf, 14, 80);
        }
    } else if (_lastFrame.valid) {
        char line1[36];
        snprintf(line1, sizeof(line1), "Addr: 0x%04X  Cmd: 0x%02X",
                 _lastFrame.address, _lastFrame.command);
        _canvas.setTextColor(TFT_GREEN);
        _canvas.drawString(line1, 14, 31);

        char line2[36];
        snprintf(line2, sizeof(line2), "Raw (M5):  0x%08lX",
                 static_cast<unsigned long>(_lastFrame.raw));
        _canvas.setTextColor(TFT_WHITE);
        _canvas.drawString(line2, 14, 56);

        char line3[36];
        snprintf(line3, sizeof(line3), "MSB Hex:   0x%08lX",
                 static_cast<unsigned long>(necToConventional(_lastFrame)));
        _canvas.setTextColor(TFT_CYAN);
        _canvas.drawString(line3, 14, 79);
    } else {
        _canvas.setTextColor(TFT_RED);
        _canvas.drawString("Trama no valida", 14, 32);

        _canvas.setTextColor(TFT_ORANGE);
        _canvas.drawString(necErrorName(_lastFrame.error), 14, 56);

        char symStr[40];
        snprintf(symStr, sizeof(symStr), "Simbolos RMT: %u",
                 static_cast<unsigned>(_lastFrame.symbols));
        _canvas.setTextColor(TFT_LIGHTGRAY);
        _canvas.drawString(symStr, 14, 79);
    }
}

void UiRx::drawHistoryView() {
    _canvas.drawRoundRect(6, 25, 228, 85, 6, TFT_CYAN);
    _canvas.setFont(&fonts::Font2);
    _canvas.setTextDatum(top_left);

    if (_historyCount == 0) {
        _canvas.setTextDatum(middle_center);
        _canvas.setTextColor(TFT_LIGHTGRAY);
        _canvas.drawString("Historial vacio", 120, 67);
        return;
    }

    for (size_t i = 0; i < _historyCount; ++i) {
        const auto& f = _history[i];
        char row[48];
        snprintf(row, sizeof(row), "#%u  A:0x%04X  C:0x%02X  R:0x%08lX",
                 static_cast<unsigned>(i + 1),
                 f.address,
                 f.command,
                 static_cast<unsigned long>(f.raw));
        _canvas.setTextColor(i == 0 ? TFT_GREEN : TFT_WHITE);
        _canvas.drawString(row, 12, 28 + static_cast<int>(i) * 16);
    }
}

void UiRx::drawRawInfoView(const NecReceiver& rx) {
    _canvas.drawRoundRect(6, 25, 228, 85, 6, TFT_MAGENTA);
    _canvas.setFont(&fonts::Font2);
    _canvas.setTextDatum(top_left);

    const size_t count = rx.lastSymbolCount();
    const auto* syms   = rx.lastSymbols();

    if (count == 0 || syms == nullptr) {
        _canvas.setTextDatum(middle_center);
        _canvas.setTextColor(TFT_LIGHTGRAY);
        _canvas.drawString("Sin captura RAW todavia", 120, 67);
        return;
    }

    char line[48];
    snprintf(line, sizeof(line), "RAW Symbols: %u (volcado en Serial)",
             static_cast<unsigned>(count));
    _canvas.setTextColor(TFT_MAGENTA);
    _canvas.drawString(line, 12, 30);

    snprintf(line, sizeof(line), "Hdr: %u us LOW | %u us HIGH",
             static_cast<unsigned>(syms[0].duration0),
             static_cast<unsigned>(syms[0].duration1));
    _canvas.setTextColor(TFT_WHITE);
    _canvas.drawString(line, 12, 54);

    if (count > 1) {
        snprintf(line, sizeof(line), "Bit0: %u us | %u us",
                 static_cast<unsigned>(syms[1].duration0),
                 static_cast<unsigned>(syms[1].duration1));
        _canvas.setTextColor(TFT_LIGHTGRAY);
        _canvas.drawString(line, 12, 78);
    }
}

void UiRx::drawKeypadView() {
    const bool dim = _hasKey && (millis() - _lastKeyMillis >= KEYPAD_DIM_MS);
    if (dim) {
        _keyDimmed = true;
    }

    _canvas.setFont(&fonts::Font0);
    _canvas.setTextDatum(middle_center);

    for (size_t i = 0; i < KEYMAP_SIZE; i++) {
        const uint8_t id  = KEYMAP[i].id;
        const int     row = static_cast<int>(i) / 3;
        const int     col = static_cast<int>(i) % 3;
        const int     x   = 6 + col * 76;
        const int     y   = 26 + row * 12;

        const bool pressed   = _hasKey && (_lastKeyId == id);
        const bool highlight = pressed && !dim;

        uint16_t fill   = 0x2104;
        uint16_t border = 0x4208;
        uint16_t text   = TFT_LIGHTGRAY;

        if (highlight) {
            fill   = TFT_GREEN;
            border = TFT_GREEN;
            text   = TFT_BLACK;
        } else if (pressed) {
            fill   = 0x0320;
            border = TFT_DARKGREEN;
            text   = TFT_LIGHTGRAY;
        }

        _canvas.fillRect(x, y, 75, 11, fill);
        _canvas.drawRect(x, y, 75, 11, border);
        _canvas.setTextColor(text);
        _canvas.drawNumber(id, x + 37, y + 5);
    }
}

void UiRx::drawFooter() {
    _canvas.fillRect(0, 114, 240, 21, 0x10A2);
    _canvas.setFont(&fonts::Font2);
    _canvas.setTextDatum(middle_center);

    // En la vista teclado el pie muestra la tecla pulsada en lugar de la ayuda
    if (_viewMode == RxViewMode::KEYPAD) {
        const bool dim = _hasKey && (millis() - _lastKeyMillis >= KEYPAD_DIM_MS);
        char buf[40];

        if (!_hasKey) {
            snprintf(buf, sizeof(buf), "Pulsa una tecla del mando");
            _canvas.setTextColor(TFT_LIGHTGRAY);
        } else if (_lastKeyId == 0) {
            snprintf(buf, sizeof(buf), "Tecla ? . Cmd 0x%02X", _lastKeyCmd);
            _canvas.setTextColor(dim ? TFT_LIGHTGRAY : TFT_ORANGE);
        } else {
            snprintf(buf, sizeof(buf), "Tecla %u . Cmd 0x%02X", _lastKeyId, _lastKeyCmd);
            _canvas.setTextColor(dim ? TFT_LIGHTGRAY : TFT_GREEN);
        }

        _canvas.drawString(buf, 120, 124);
        return;
    }

    _canvas.setTextColor(TFT_LIGHTGRAY);

    const char* modeLabel = "Ultimo";
    if (_viewMode == RxViewMode::HISTORY) {
        modeLabel = "Historial";
    } else if (_viewMode == RxViewMode::RAW_INFO) {
        modeLabel = "RAW Serial";
    }

    char footerStr[48];
    snprintf(footerStr, sizeof(footerStr), "BtnA: Reset | BtnB: Vista [%s]", modeLabel);
    _canvas.drawString(footerStr, 120, 124);
}

void UiRx::render(const NecReceiver& rx) {
    _canvas.fillSprite(0x0841);

    drawHeader(rx);

    switch (_viewMode) {
        case RxViewMode::LAST_CODE:
            drawLastCodeView(rx);
            break;
        case RxViewMode::HISTORY:
            drawHistoryView();
            break;
        case RxViewMode::RAW_INFO:
            drawRawInfoView(rx);
            break;
        case RxViewMode::KEYPAD:
            drawKeypadView();
            break;
    }

    drawFooter();
    _canvas.pushSprite(0, 0);
}
