#include "NecDecode.h"

namespace {

bool withinTolerance(uint32_t value, uint32_t nominal, uint32_t pct) {
    const uint32_t delta = (nominal * pct) / 100;
    return value >= (nominal - delta) && value <= (nominal + delta);
}

bool isHeaderMark(uint32_t v) {
    return withinTolerance(v, NecTiming::HEADER_MARK_US, NecTiming::TOLERANCE_PCT);
}

bool isHeaderSpace(uint32_t v) {
    return withinTolerance(v, NecTiming::HEADER_SPACE_US, NecTiming::TOLERANCE_PCT);
}

bool isRepeatSpace(uint32_t v) {
    return withinTolerance(v, NecTiming::REPEAT_SPACE_US, NecTiming::TOLERANCE_PCT);
}

} // namespace

const char* necErrorName(NecError err) {
    switch (err) {
        case NecError::NONE:            return "OK";
        case NecError::NO_HEADER:       return "Sin cabecera NEC";
        case NecError::SHORT_FRAME:     return "Trama incompleta";
        case NecError::BAD_MARK:        return "Timing fuera de rango";
        case NecError::BAD_CMD_INVERSE: return "Inverso de comando incorrecto";
    }
    return "Error desconocido";
}

uint8_t reverseBits8(uint8_t b) {
    b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
    b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
    b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
    return b;
}

size_t decodeNecFrames(const rmt_symbol_word_t* symbols, size_t count,
                       NecFrame* out, size_t maxFrames,
                       NecError* firstError) {
    NecError err = NecError::NONE;
    size_t found = 0;

    if (symbols == nullptr || out == nullptr || maxFrames == 0 || count == 0) {
        if (firstError) {
            *firstError = NecError::NO_HEADER;
        }
        return 0;
    }

    size_t i = 0;
    while (i < count && found < maxFrames) {
        const uint32_t mark  = symbols[i].duration0;
        const uint32_t space = symbols[i].duration1;

        // Escanear hasta encontrar una cabecera NEC (mark ~9 ms) en cualquier posición
        if (!isHeaderMark(mark)) {
            i++;
            continue;
        }

        // Trama de repetición NEC (~9 ms + ~2.25 ms)
        if (isRepeatSpace(space)) {
            NecFrame f{};
            f.repeat    = true;
            f.symbols   = count;
            f.timestamp = millis();
            out[found++] = f;
            i += 1;
            continue;
        }

        // Cabecera de datos NEC (~9 ms + ~4.5 ms)
        if (!isHeaderSpace(space)) {
            i++;
            continue;
        }

        if (i + NecTiming::NEC_FRAME_SYMBOLS > count) {
            if (err == NecError::NONE) {
                err = NecError::SHORT_FRAME;
            }
            break;
        }

        uint32_t raw = 0;
        NecError frameErr = NecError::NONE;

        for (int b = 0; b < 32; b++) {
            const rmt_symbol_word_t& s = symbols[i + 1 + b];
            const uint32_t bitMark  = s.duration0;
            const uint32_t bitSpace = s.duration1;

            if (bitMark < NecTiming::BIT_MARK_MIN_US || bitMark > NecTiming::BIT_MARK_MAX_US) {
                frameErr = NecError::BAD_MARK;
                break;
            }

            // El espacio del último bit incluye el pulso de parada y el hueco hasta la
            // siguiente trama, por eso no se valida.
            if (b < 31 && bitSpace > NecTiming::BIT_SPACE_MAX_US) {
                frameErr = NecError::BAD_MARK;
                break;
            }

            if (bitSpace > NecTiming::BIT_SPACE_THRESHOLD_US) {
                raw |= (1UL << b);
            }
        }

        if (frameErr != NecError::NONE) {
            if (err == NecError::NONE) {
                err = frameErr;
            }
            i += 1; // Seguir escaneando por si hay otra trama más adelante
            continue;
        }

        const uint8_t cmd     = (raw >> 16) & 0xFF;
        const uint8_t cmd_inv = (raw >> 24) & 0xFF;
        if ((cmd ^ cmd_inv) != 0xFF) {
            if (err == NecError::NONE) {
                err = NecError::BAD_CMD_INVERSE;
            }
            i += 1;
            continue;
        }

        NecFrame f{};
        f.raw       = raw;
        f.address   = raw & 0xFFFF;
        f.command   = cmd;
        f.extended  = (((f.address & 0xFF) ^ ((f.address >> 8) & 0xFF)) != 0xFF);
        f.valid     = true;
        f.symbols   = count;
        f.timestamp = millis();
        out[found++] = f;

        i += NecTiming::NEC_FRAME_SYMBOLS; // Saltar la trama ya decodificada
    }

    if (found == 0 && err == NecError::NONE) {
        err = NecError::NO_HEADER;
    }
    if (firstError) {
        *firstError = err;
    }
    return found;
}

bool decodeNec(const rmt_symbol_word_t* symbols, size_t count, NecFrame& out) {
    NecFrame frames[NecTiming::MAX_FRAMES_PER_BUFFER];
    const size_t n = decodeNecFrames(symbols, count, frames, NecTiming::MAX_FRAMES_PER_BUFFER);

    if (n == 0) {
        out = NecFrame{};
        out.symbols   = count;
        out.timestamp = millis();
        return false;
    }

    out = frames[0];
    return out.valid;
}

uint32_t necToConventional(const NecFrame& frame) {
    // En las tablas publicadas (MSB-first) los 4 bytes se leen con los bits invertidos:
    // Byte 0: addr_lo (invertido), Byte 1: addr_hi (invertido), Byte 2: cmd (invertido), Byte 3: ~cmd (invertido)
    const uint8_t b0 = reverseBits8(frame.raw & 0xFF);
    const uint8_t b1 = reverseBits8((frame.raw >> 8) & 0xFF);
    const uint8_t b2 = reverseBits8((frame.raw >> 16) & 0xFF);
    const uint8_t b3 = reverseBits8((frame.raw >> 24) & 0xFF);

    return ((uint32_t)b0 << 24) | ((uint32_t)b1 << 16) | ((uint32_t)b2 << 8) | (uint32_t)b3;
}
