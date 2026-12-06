#pragma once

#include <Arduino.h>
#include <M5Unified.h>
#include <M5GFX.h>
#include <NecReceiver.h>

enum class RxViewMode : uint8_t {
    LAST_CODE = 0,  // Vista principal: último código en grande
    HISTORY   = 1,  // Vista historial: últimos 5 códigos capturados
    RAW_INFO  = 2,  // Vista RAW: resumen de duraciones del último paquete + aviso de dump Serial
    KEYPAD    = 3,  // Vista teclado: las 21 teclas numeradas con la pulsada resaltada
};

class UiRx {
public:
    static constexpr size_t   MAX_HISTORY         = 5;
    static constexpr uint32_t KEYPAD_DIM_MS       = 2000; // Atenuación del resaltado

    void begin();
    void registerFrame(const NecFrame& frame);
    void clearHistory();
    void nextView();
    RxViewMode currentView() const { return _viewMode; }

    // true cuando el resaltado del teclado acaba de caducar y hay que repintar
    bool keypadDimPending() const;

    void render(const NecReceiver& rx);

private:
    void drawHeader(const NecReceiver& rx);
    void drawLastCodeView(const NecReceiver& rx);
    void drawHistoryView();
    void drawRawInfoView(const NecReceiver& rx);
    void drawKeypadView();
    void drawFooter();

    M5Canvas   _canvas{&M5.Display};
    RxViewMode _viewMode     = RxViewMode::LAST_CODE;
    bool       _hasFrame     = false;
    NecFrame   _lastFrame{};
    NecFrame   _history[MAX_HISTORY]{};
    size_t     _historyCount = 0;

    // Estado de la vista teclado
    bool       _hasKey        = false;
    uint8_t    _lastKeyId     = 0;   // 0 = comando desconocido
    uint8_t    _lastKeyCmd    = 0;
    uint32_t   _lastKeyMillis = 0;
    bool       _keyDimmed     = false;
};
