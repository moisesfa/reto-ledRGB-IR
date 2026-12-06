#pragma once

#include <Arduino.h>
#include "driver/rmt_rx.h"

// Constantes de tiempos del protocolo NEC en microsegundos (resolución RMT = 1 MHz)
namespace NecTiming {
    // Valores nominales NEC
    constexpr uint32_t HEADER_MARK_US  = 9000;
    constexpr uint32_t HEADER_SPACE_US = 4500;
    constexpr uint32_t REPEAT_SPACE_US = 2250;
    constexpr uint32_t BIT_MARK_US     = 560;
    constexpr uint32_t BIT0_SPACE_US   = 560;
    constexpr uint32_t BIT1_SPACE_US   = 1690;

    // Tolerancia aplicada a la cabecera de datos y de repeat (±25 %)
    constexpr uint32_t TOLERANCE_PCT = 25;

    // Ventana aceptada para el mark de cada bit (más generosa que ±25 % para mandos clónicos)
    constexpr uint32_t BIT_MARK_MIN_US = 300;
    constexpr uint32_t BIT_MARK_MAX_US = 900;

    // Umbral para distinguir bit 0 (~560 us) de bit 1 (~1690 us)
    constexpr uint32_t BIT_SPACE_THRESHOLD_US = 1125;

    // Espacio máximo aceptable entre bits (el del último bit no se valida)
    constexpr uint32_t BIT_SPACE_MAX_US = 3000;

    constexpr size_t NEC_FRAME_SYMBOLS     = 33; // 1 cabecera + 32 bits
    constexpr size_t MAX_FRAMES_PER_BUFFER = 8;  // Trama + repeats concatenados en un mismo buffer
}

enum class NecError : uint8_t {
    NONE = 0,
    NO_HEADER,       // No se encontró cabecera NEC en el buffer
    SHORT_FRAME,     // Cabecera válida pero faltan símbolos para los 32 bits
    BAD_MARK,        // Mark de bit fuera de rango o espacio imposible
    BAD_CMD_INVERSE, // cmd ^ ~cmd != 0xFF
};

const char* necErrorName(NecError err);

struct NecFrame {
    uint32_t raw        = 0;      // 32-bit NEC raw LSB-first (formato oficial M5Stack)
    uint16_t address    = 0;      // Dirección de 16 bits tal cual viene en la trama (raw & 0xFFFF)
    uint8_t  command    = 0;      // Comando de 8 bits ((raw >> 16) & 0xFF)
    bool     extended   = false;  // false = NEC estándar (addr_lo ^ addr_hi == 0xFF), true = NEC extendido
    bool     repeat     = false;  // true = trama de repetición NEC (~9 ms + ~2.25 ms)
    bool     valid      = false;  // true = trama de datos NEC válida
    NecError error      = NecError::NONE; // Motivo cuando no es válida ni repeat
    size_t   symbols    = 0;      // Número de símbolos RMT del buffer en el que se capturó
    uint32_t timestamp  = 0;      // millis() en el momento de la decodificación
};

// Decodifica TODAS las tramas NEC contenidas en el buffer (datos y repeat),
// escaneando la cabecera en cualquier posición (no asume que esté en symbols[0]).
// Devuelve el número de tramas válidas escritas en `out` y, si se pasa `firstError`,
// el primer motivo de error encontrado (o NONE).
size_t decodeNecFrames(const rmt_symbol_word_t* symbols, size_t count,
                      NecFrame* out, size_t maxFrames,
                      NecError* firstError = nullptr);

// Compatibilidad: decodifica la primera trama del buffer.
bool decodeNec(const rmt_symbol_word_t* symbols, size_t count, NecFrame& out);

// Invierte los 8 bits de un byte (para convertir entre LSB-first y MSB-first convencional)
uint8_t reverseBits8(uint8_t b);

// Devuelve el código de 32 bits en el formato MSB-first clásico (ej. 0x00FFA25D)
uint32_t necToConventional(const NecFrame& frame);
