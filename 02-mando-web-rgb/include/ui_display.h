#pragma once

#include <Arduino.h>
#include <M5GFX.h>
#include <M5Unified.h>

#include "ir_manager.h"

// Pantalla de estado del mando (240x135 en rotación 3).
// Fase 3: vista de estado + vista selector de funciones controlada con BtnA/BtnB.
class UIDisplay {
public:
    void begin();
    void render(const IRManager& ir, bool wifiReady, uint8_t clients, int32_t batteryPercent);

    // Vista SELECTOR (Fase 3): muestra el índice actual dentro de SELECTOR_ITEMS
    // (0 = "‹ Volver a estado"). Reutiliza la cabecera de la vista de estado.
    void renderSelector(size_t index, bool wifiReady, uint8_t clients, int32_t batteryPercent);

private:
    void drawHeader(bool wifiReady, uint8_t clients, int32_t batteryPercent);
    void drawNetwork();
    void drawLastButton(const IRManager& ir);

    M5Canvas _canvas{&M5.Display};
};
