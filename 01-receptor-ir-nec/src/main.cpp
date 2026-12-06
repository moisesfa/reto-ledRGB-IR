#include <Arduino.h>
#include <M5Unified.h>
#include <NecReceiver.h>
#include "ui_rx.h"

static constexpr int IR_RECEIVE_PIN = 42; // Pin oficial IR RX del M5StickS3

NecReceiver irRx;
UiRx        ui;
uint32_t    captureIndex = 0;
uint32_t    lastRender   = 0;
bool        needsRedraw  = false;

void printSerialBanner() {
    Serial.println("================================================================");
    Serial.println("  M5StickS3 (ESP32-S3) - 01 Banco de Pruebas Receptor IR NEC");
    Serial.println("  Pin RMT RX: GPIO 42 | Distancia recomendada: > 30 cm de frente");
    Serial.println("================================================================");
    Serial.println("Formato CSV de capturas validas:");
    Serial.println("CSV,idx,type,addr_hex,cmd_hex,raw_lsb_hex,conventional_msb_hex,symbols");
    Serial.println("----------------------------------------------------------------");
}

void logFrame(const NecFrame& frame) {
    if (frame.repeat) {
        Serial.printf("[RPT] NEC Repeat Frame (%u symbols) | OK=%lu RPT=%lu ERR=%lu\n",
                      static_cast<unsigned>(frame.symbols),
                      static_cast<unsigned long>(irRx.okCount()),
                      static_cast<unsigned long>(irRx.repeatCount()),
                      static_cast<unsigned long>(irRx.errorCount()));
        return;
    }

    if (frame.valid) {
        captureIndex++;
        const uint32_t msbCode = necToConventional(frame);
        const char* typeStr    = frame.extended ? "NEC-EXT" : "NEC-STD";

        Serial.printf(
            "[OK #%lu] %s | Addr: 0x%04X | Cmd: 0x%02X | Raw(M5): 0x%08lX | MSB: 0x%08lX | Syms: %u\n",
            static_cast<unsigned long>(captureIndex),
            typeStr,
            frame.address,
            frame.command,
            static_cast<unsigned long>(frame.raw),
            static_cast<unsigned long>(msbCode),
            static_cast<unsigned>(frame.symbols)
        );

        // Línea CSV fácil de copiar para construir ir_codes.h en la siguiente fase
        Serial.printf(
            "CSV,%lu,%s,0x%04X,0x%02X,0x%08lX,0x%08lX,%u\n",
            static_cast<unsigned long>(captureIndex),
            typeStr,
            frame.address,
            frame.command,
            static_cast<unsigned long>(frame.raw),
            static_cast<unsigned long>(msbCode),
            static_cast<unsigned>(frame.symbols)
        );
        return;
    }

    Serial.printf("[ERR] %s (%u symbols)\n",
                  necErrorName(frame.error),
                  static_cast<unsigned>(frame.symbols));
}

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);

    // 1. Requisito oficial M5StickS3: desactivar amplificador de altavoz AW8737
    // para evitar interferencias eléctricas en el receptor IR (GPIO 42).
    M5.Speaker.end();

    // 2. Habilitar salida EXT_5V para alimentar el circuito IR interno.
    M5.Power.setExtOutput(true);

    Serial.begin(115200);
    delay(250);
    printSerialBanner();

    ui.begin();

    NecReceiver::Config rxCfg{};
    rxCfg.pin = IR_RECEIVE_PIN;
    if (!irRx.begin(rxCfg)) {
        Serial.println("[ERROR] No se pudo inicializar el canal RMT RX en GPIO 42");
    } else {
        Serial.printf("[OK] Receptor RMT RX iniciado en GPIO 42 (1 us/tick, filtro %lu ns)\n",
                      static_cast<unsigned long>(rxCfg.signalRangeMinNs));
    }

    ui.render(irRx);
    lastRender = millis();
}

void loop() {
    M5.update();

    // 1. Procesar todas las tramas que haya en el buffer RMT (trama + repeats)
    NecFrame frames[NecTiming::MAX_FRAMES_PER_BUFFER];
    const size_t frameCount = irRx.poll(frames, NecTiming::MAX_FRAMES_PER_BUFFER);

    for (size_t i = 0; i < frameCount; ++i) {
        ui.registerFrame(frames[i]);
        needsRedraw = true;
        logFrame(frames[i]);

        // En la vista RAW, volcar los pulsos por Serial al capturar una trama nueva
        if (ui.currentView() == RxViewMode::RAW_INFO && !frames[i].repeat) {
            irRx.dumpLastPulsesToSerial(Serial);
        }
    }

    // 2. Botón A (GPIO 11): Resetear contadores e historial para iniciar una tanda limpia
    if (M5.BtnA.wasPressed()) {
        irRx.resetStats();
        ui.clearHistory();
        captureIndex = 0;
        Serial.println("\n[BtnA] Contadores e historial reiniciados.");
        printSerialBanner();

        ui.render(irRx);
        lastRender = millis();
        needsRedraw = false;
    }

    // 3. Botón B (GPIO 12): Cambiar vista (Último código -> Historial -> RAW Serial)
    if (M5.BtnB.wasPressed()) {
        ui.nextView();

        if (ui.currentView() == RxViewMode::RAW_INFO) {
            Serial.println("\n[BtnB] Vista RAW activada: volcando última trama capturada...");
            irRx.dumpLastPulsesToSerial(Serial);
        }

        ui.render(irRx);
        lastRender = millis();
        needsRedraw = false;
    }

    // 4. Render desacoplado (máximo ~10 fps) para no retrasar la recepción IR.
    //    En la vista teclado, repintar cuando el resaltado caduca a los 2 s.
    if (ui.currentView() == RxViewMode::KEYPAD && ui.keypadDimPending()) {
        needsRedraw = true;
    }

    if (needsRedraw && (millis() - lastRender >= 100)) {
        ui.render(irRx);
        lastRender = millis();
        needsRedraw = false;
    }

    delay(1);
}
