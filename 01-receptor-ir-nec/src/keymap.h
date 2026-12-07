#pragma once

#include <Arduino.h>

// Mapa del mando de la bombilla (Magic Lighting) de 21 teclas del banco de pruebas 01.
// Numeración 1..21: 1 arriba-izquierda, 21 abajo-derecha (orden físico del mando).
// Las etiquetas son las funciones reales (On/Auto/Off, velocidad/efecto/brillo y colores).
struct KeypadKey {
    uint8_t     id;       // 1..21
    uint8_t     command;  // Byte de comando NEC
    const char* label;    // Etiqueta corta de la tecla
};

constexpr KeypadKey KEYMAP[] = {
    { 1, 0x45, "On"   }, { 2, 0x46, "Auto" }, { 3, 0x47, "Off"  },
    { 4, 0x44, "Spd+" }, { 5, 0x40, "Eff+"  }, { 6, 0x43, "Bri+" },
    { 7, 0x07, "Spd-" }, { 8, 0x15, "Eff-"  }, { 9, 0x09, "Bri-" },
    {10, 0x16, "Rojo" }, {11, 0x19, "Verde" }, {12, 0x0D, "Azul" },
    {13, 0x0C, "AmCla"}, {14, 0x18, "Moc"   }, {15, 0x5E, "Amar" },
    {16, 0x08, "Naran"}, {17, 0x1C, "Blanc" }, {18, 0x5A, "Cielo"},
    {19, 0x42, "Rosa" }, {20, 0x52, "VerCl" }, {21, 0x4A, "Flora"},
};

constexpr size_t KEYMAP_SIZE = sizeof(KEYMAP) / sizeof(KEYMAP[0]);

// Devuelve el id (1..21) de la tecla con ese comando NEC, o 0 si no está en la tabla.
inline uint8_t lookupKeyId(uint8_t command) {
    for (size_t i = 0; i < KEYMAP_SIZE; ++i) {
        if (KEYMAP[i].command == command) {
            return KEYMAP[i].id;
        }
    }
    return 0;
}
