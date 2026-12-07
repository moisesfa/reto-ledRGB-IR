#pragma once

#include <Arduino.h>

#include "NecTransmitter.h"
#include "config.h"
#include "ir_codes.h"

// Motor infrarrojo del mando: encapsula el emisor RMT TX y recuerda el último
// botón enviado para la pantalla LCD y la API de estado.
class IRManager {
public:
    struct Status {
        bool     ready          = false; // Canal RMT TX inicializado
        bool     lastOk         = false; // Resultado del último envío
        uint8_t  lastButtonId   = 0;     // 0 = todavía no se ha enviado nada
        uint16_t lastAddress    = 0;
        uint8_t  lastCommand    = 0;
        uint32_t sendCount      = 0;     // Envíos correctos acumulados
        uint32_t lastSentMillis = 0;     // millis() del último intento
    };

    bool begin();

    // Emite el botón con ese id (1..21). Devuelve false si el id no existe o si
    // el periférico RMT TX falla.
    bool sendButton(uint8_t id);

    // Emite un código NEC arbitrario (códigos extendidos o de otros mandos).
    bool sendRawNec(uint16_t address, uint8_t command);

    // Diagnóstico: portadora continua para comprobar el LED con una cámara.
    bool sendCarrierBurst(uint32_t durationMs);

    // Ajuste de alcance en caliente.
    bool  setCarrierDuty(float dutyFraction);  // fracción 0..1
    float carrierDuty() const { return _duty; }
    void  setRepeatCount(uint8_t count);
    uint8_t repeatCount() const { return _repeatCount; }

    // Cambia el pin del emisor en caliente: LED interno (46) o LED externo por Grove.
    bool switchTxPin(int pin, bool invertOut);
    int  txPin() const { return _txPin; }

    const Status& status() const { return _status; }
    const IRButton* lastButton() const;

private:
    void recordSend(uint8_t id, uint16_t address, uint8_t command, bool ok);
    bool sendRepeats();
    bool initTx(int pin, bool invertOut);

    NecTransmitter _tx;
    Status         _status{};
    float          _duty         = 0.0f;   // 0 = aún sin ajustar (se toma de Config al iniciar)
    uint8_t        _repeatCount  = 3;
    int            _txPin        = 46;
};
