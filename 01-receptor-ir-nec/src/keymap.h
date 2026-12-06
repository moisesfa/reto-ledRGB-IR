#pragma once

#include <Arduino.h>

// Mapa del mando VARICART de 21 teclas del banco de pruebas 01.
// Numeración 1..21: 1 arriba-izquierda, 21 abajo-derecha (orden físico del mando).
struct KeypadKey {
    uint8_t     id;       // 1..21
    uint8_t     command;  // Byte de comando NEC
    const char* label;    // Etiqueta corta de la tecla
};

constexpr KeypadKey KEYMAP[] = {
    { 1, 0x45, "CH-"  }, { 2, 0x46, "CH"   }, { 3, 0x47, "CH+"  },
    { 4, 0x44, "Prev" }, { 5, 0x40, "Next" }, { 6, 0x43, "Play" },
    { 7, 0x07, "Vol-" }, { 8, 0x15, "Vol+" }, { 9, 0x09, "EQ"   },
    {10, 0x16, "0"    }, {11, 0x19, "100+"}, {12, 0x0D, "200+" },
    {13, 0x0C, "1"    }, {14, 0x18, "2"    }, {15, 0x5E, "3"    },
    {16, 0x08, "4"    }, {17, 0x1C, "5"    }, {18, 0x5A, "6"    },
    {19, 0x42, "7"    }, {20, 0x52, "8"    }, {21, 0x4A, "9"    },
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
