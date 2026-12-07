#pragma once

#include <Arduino.h>

#include "ir_codes.h"
#include "ir_manager.h"

// Control local del mando con los botones físicos (Fase 3, solo transmisión).
// Dos vistas:
//   - STATUS: la vista de estado habitual (WiFi, IP, batería, último envío).
//   - SELECTOR: recorre las 21 funciones del mando (orden SELECTOR_ITEMS) y
//     las envía por IR; el último ítem del ciclo es "‹ Volver a estado".
//
// Modelo de interacción:
//   BtnA corto  = ejecutar (toggle On/Off en STATUS; enviar ítem / salir en SELECTOR)
//   BtnB corto  = entrar al selector / ítem siguiente
//   BtnB mant.  = auto-avance rápido por la lista
class LocalControl {
public:
    enum class View : uint8_t { STATUS, SELECTOR };

    // Configura el control local (el auto-avance se mide en update(): M5Unified
    // 0.2.x no genera eventos de repetición en los botones).
    void begin();

    // Lee BtnA/BtnB y envía IR cuando toca. Devuelve true si algo cambió en
    // pantalla (vista, índice o envío) para forzar un repintado inmediato.
    // Llamar en cada loop() después de M5.update().
    bool update(IRManager& ir);

    View   view() const { return _view; }
    size_t selectedIndex() const { return _selIndex; }

    // true si el ítem actual del selector es "‹ Volver a estado".
    bool isExitItem() const { return SELECTOR_ITEMS[_selIndex] == 0; }

private:
    // Alterna On/Off (estado "ciego": la bombilla no confirma nada por IR,
    // se confía en la última orden enviada desde este dispositivo).
    void sendToggle(IRManager& ir);

    // Ejecuta el ítem actual del selector (enviar función o volver a STATUS).
    void runSelectedItem(IRManager& ir);

    // Avanza al ítem siguiente del selector (con log por Serial si no es
    // producto del auto-avance mantenido).
    void advanceItem(bool quiet);

    View   _view     = View::STATUS;
    size_t _selIndex = 0;
    bool   _bulbOn   = false; // Último estado On/Off enviado desde este dispositivo

    // Control del auto-avance manteniendo BtnB
    uint32_t _btnBPressMillis   = 0;
    uint32_t _lastAdvanceMillis = 0;
};
