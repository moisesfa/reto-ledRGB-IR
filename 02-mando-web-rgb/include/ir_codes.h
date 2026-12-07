#pragma once

#include <Arduino.h>

// Tabla fija de los 21 botones del mando Magic Lighting de la bombilla RGB
// (NEC estándar, address = 0x00). Es **permanente**: el mando de la bombilla es
// siempre el mismo, así que no hay clonación ni reasignación de códigos (NVS).
//
// Los códigos NEC (comando 0x45, 0x46, ...) son los capturados en la Fase 1.
// Las funciones (On/Off/colores) corresponden al mando Magic Lighting de 21 teclas.
struct IRButton {
    uint8_t     id;       // 1..21 (orden físico del mando)
    const char* name;     // Etiqueta para la web y la pantalla LCD
    uint32_t    colorHex; // Color representativo 0xRRGGBB para la interfaz
    uint16_t    address;  // Dirección NEC (0x00 en este mando)
    uint8_t     command;  // Byte de comando NEC
};

// Disposición 3 columnas x 7 filas, igual que el mando físico.
constexpr IRButton IR_BUTTONS[] = {
    // Fila 1: encendido y modo automático
    {  1, "On",        0x4ADE80, 0x0000, 0x45 },
    {  2, "Auto",      0x38BDF8, 0x0000, 0x46 },
    {  3, "Off",       0xF87171, 0x0000, 0x47 },

    // Fila 2: velocidad, efecto y brillo (+)
    {  4, "Speed+",    0x60A5FA, 0x0000, 0x44 },
    {  5, "Effect+",   0xA78BFA, 0x0000, 0x40 },
    {  6, "Bright+",   0xFBBF24, 0x0000, 0x43 },

    // Fila 3: velocidad, efecto y brillo (-)
    {  7, "Speed-",    0x3B82F6, 0x0000, 0x07 },
    {  8, "Effect-",   0x8B5CF6, 0x0000, 0x15 },
    {  9, "Bright-",   0xD97706, 0x0000, 0x09 },

    // Fila 4: colores primarios
    { 10, "Red",       0xFF0000, 0x0000, 0x16 },
    { 11, "Green",     0x00FF00, 0x0000, 0x19 },
    { 12, "Blue",      0x0000FF, 0x0000, 0x0D },

    // Filas 5-7: colores y tonos
    { 13, "L.Yellow",  0xFFFFE0, 0x0000, 0x0C },
    { 14, "Moccasin",  0xFFE4B5, 0x0000, 0x18 },
    { 15, "Yellow",    0xFFFF00, 0x0000, 0x5E },
    { 16, "Orange",    0xFFA500, 0x0000, 0x08 },
    { 17, "GhostWht",  0xF8F8FF, 0x0000, 0x1C },
    { 18, "SkyBlue",   0x87CEEB, 0x0000, 0x5A },
    { 19, "Pink",      0xFFC0CB, 0x0000, 0x42 },
    { 20, "L.Green",   0x90EE90, 0x0000, 0x52 },
    { 21, "FloralWht", 0xFFFAF0, 0x0000, 0x4A },
};

constexpr size_t IR_BUTTON_COUNT = sizeof(IR_BUTTONS) / sizeof(IR_BUTTONS[0]);

// Devuelve el botón con ese id (1..21) o nullptr si no existe.
inline const IRButton* findButtonById(uint8_t id) {
    for (size_t i = 0; i < IR_BUTTON_COUNT; ++i) {
        if (IR_BUTTONS[i].id == id) {
            return &IR_BUTTONS[i];
        }
    }
    return nullptr;
}

// Devuelve el botón con ese comando NEC o nullptr si no está en la tabla.
inline const IRButton* findButtonByCommand(uint8_t command) {
    for (size_t i = 0; i < IR_BUTTON_COUNT; ++i) {
        if (IR_BUTTONS[i].command == command) {
            return &IR_BUTTONS[i];
        }
    }
    return nullptr;
}
