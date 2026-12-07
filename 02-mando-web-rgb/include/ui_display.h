#pragma once

#include <Arduino.h>
#include <M5GFX.h>
#include <M5Unified.h>

#include "ir_manager.h"

// Pantalla de estado del mando (240x135 en rotación 3).
// La Fase 3 añadirá los controles con BtnA/BtnB y el inspector IR; en la v1 solo informa.
class UIDisplay {
public:
    void begin();
    void render(const IRManager& ir, bool wifiReady, uint8_t clients, int32_t batteryPercent);

private:
    void drawHeader(bool wifiReady, uint8_t clients, int32_t batteryPercent);
    void drawNetwork();
    void drawLastButton(const IRManager& ir);

    M5Canvas _canvas{&M5.Display};
};
