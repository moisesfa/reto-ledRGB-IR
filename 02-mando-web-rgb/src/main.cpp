#include <Arduino.h>
#include <M5Unified.h>

#include <NecReceiver.h>

#include "config.h"
#include "ir_manager.h"
#include "local_control.h"
#include "ui_display.h"
#include "web_portal.h"

IRManager irManager;
WebPortal webPortal;
UIDisplay display;
NecReceiver loopbackRx;
bool loopbackRxReady = false;
LocalControl localControl;

uint32_t lastUiRender = 0;
uint32_t lastHeartbeat = 0;
uint8_t  lastClients  = 0;
bool     extOutputOk  = false;
String   serialLine;

// Autotest IR TX -> RX usando el emisor y el receptor integrados del M5StickS3.
// Sirve para comprobar la trama NEC sin disponer de la bombilla a mano.
void runLoopbackTest() {
    if (!loopbackRxReady) {
        NecReceiver::Config rxCfg;
        rxCfg.pin = Config::IR_RX_PIN;
        loopbackRxReady = loopbackRx.begin(rxCfg);
        if (!loopbackRxReady) {
            Serial.println("[LOOP] No se pudo iniciar RMT RX en GPIO 42");
            return;
        }
        Serial.println("[LOOP] RMT RX listo en GPIO 42; emitiendo On (0x45)...");
    }
    NecFrame discard[NecTiming::MAX_FRAMES_PER_BUFFER];
    loopbackRx.poll(discard, NecTiming::MAX_FRAMES_PER_BUFFER);

    if (!irManager.sendButton(1)) {
        Serial.println("[LOOP] Fallo al emitir la trama");
        return;
    }

    bool received = false;
    bool errorShown = false;
    const uint32_t deadline = millis() + 600;
    while (!received && millis() < deadline) {
        NecFrame frames[NecTiming::MAX_FRAMES_PER_BUFFER];
        const size_t n = loopbackRx.poll(frames, NecTiming::MAX_FRAMES_PER_BUFFER);
        for (size_t i = 0; i < n; ++i) {
            if (frames[i].valid) {
                Serial.printf("[LOOP] Trama recibida: raw=0x%08lX addr=0x%04X cmd=0x%02X (%s)\n",
                              static_cast<unsigned long>(frames[i].raw),
                              frames[i].address,
                              frames[i].command,
                              frames[i].extended ? "NEC-EXT" : "NEC-STD");
                received = true;
            } else if (!frames[i].repeat && !errorShown) {
                Serial.printf("[LOOP] Error de decodificacion: %s (%u simbolos)\n",
                              necErrorName(frames[i].error),
                              static_cast<unsigned>(loopbackRx.lastSymbolCount()));
                errorShown = true;
            }
        }
        delay(2);
    }

    if (!received) {
        Serial.println("[LOOP] Sin trama valida. El receptor integrado suele no ver su propio LED");
        Serial.println("[LOOP] (saturacion/geometria); usa la bombilla real para la prueba final.");
    }

    loopbackRx.end();
    loopbackRxReady = false;
    lastUiRender = 0;
}

// Escucha el receptor IR durante N segundos y muestra las tramas válidas.
// Sirve para comprobar el código real de un mando físico (Fase 1/3).
void runListenTest(uint32_t seconds) {
    if (!loopbackRxReady) {
        NecReceiver::Config rxCfg;
        rxCfg.pin = Config::IR_RX_PIN;
        loopbackRxReady = loopbackRx.begin(rxCfg);
        if (!loopbackRxReady) {
            Serial.println("[LISTEN] No se pudo iniciar RMT RX en GPIO 42");
            return;
        }
    }

    Serial.printf("[LISTEN] Escuchando %lu s. Pulsa el mando fisico hacia el StickS3 (>30 cm)...\n",
                  static_cast<unsigned long>(seconds));

    const uint32_t deadline = millis() + seconds * 1000;
    while (millis() < deadline) {
        NecFrame frames[NecTiming::MAX_FRAMES_PER_BUFFER];
        const size_t n = loopbackRx.poll(frames, NecTiming::MAX_FRAMES_PER_BUFFER);
        for (size_t i = 0; i < n; ++i) {
            if (frames[i].valid) {
                Serial.printf("[LISTEN] raw=0x%08lX addr=0x%04X cmd=0x%02X %s\n",
                              static_cast<unsigned long>(frames[i].raw),
                              frames[i].address,
                              frames[i].command,
                              frames[i].extended ? "NEC-EXT" : "NEC-STD");
            }
        }
        delay(2);
    }

    loopbackRx.end();
    loopbackRxReady = false;
    lastUiRender = 0;
    Serial.println("[LISTEN] Fin");
}

void handleSerialCommand(String line) {
    line.trim();
    if (line.length() == 0) {
        return;
    }

    if (line.equalsIgnoreCase("help")) {
        Serial.println("[CMD] send N | status | statusjson | buttons | duty 10..85 | repeats 0..8 | txpin int|grove|groveh | loopback | listen [s] | ledtest | help");
        return;
    }

    if (line.equalsIgnoreCase("buttons")) {
        Serial.println(webPortal.buttonsJson());
        return;
    }

    if (line.equalsIgnoreCase("statusjson")) {
        Serial.println(webPortal.statusJson());
        return;
    }

    if (line.equalsIgnoreCase("loopback")) {
        runLoopbackTest();
        return;
    }

    if (line.equalsIgnoreCase("listen") || line.startsWith("listen ")) {
        uint32_t seconds = 10;
        if (line.startsWith("listen ")) {
            const long parsed = line.substring(7).toInt();
            seconds = static_cast<uint32_t>(constrain(parsed, 2L, 60L));
        }
        runListenTest(seconds);
        return;
    }

    if (line.equalsIgnoreCase("ledtest")) {
        Serial.println("[CMD] Portadora 38 kHz durante 3 s: mira el LED IR con la camara del movil...");
        const bool ok = irManager.sendCarrierBurst(3000);
        Serial.printf("[CMD] ledtest -> %s\n", ok ? "OK" : "ERROR");
        return;
    }

    if (line.equalsIgnoreCase("status")) {
        const IRManager::Status& st = irManager.status();
        Serial.printf("[CMD] tx=%s ext5v=%s pin=G%d duty=%.0f%% repeats=%u sends=%lu last=%u cmd=0x%02X clients=%u heap=%lu uptime=%lus\n",
                      st.ready ? "RDY" : "ERR",
                      extOutputOk ? "ON" : "ERR",
                      irManager.txPin(),
                      static_cast<double>(irManager.carrierDuty() * 100.0f),
                      static_cast<unsigned>(irManager.repeatCount()),
                      static_cast<unsigned long>(st.sendCount),
                      static_cast<unsigned>(st.lastButtonId),
                      st.lastCommand,
                      static_cast<unsigned>(webPortal.clientCount()),
                      static_cast<unsigned long>(ESP.getFreeHeap()),
                      static_cast<unsigned long>(millis() / 1000));
        return;
    }

    if (line.startsWith("duty")) {
        const float pct = line.substring(5).toFloat();
        if (pct < 10.0f || pct > 85.0f) {
            Serial.println("[CMD] Uso: duty 10..85 (porcentaje de portadora)");
            return;
        }
        const bool ok = irManager.setCarrierDuty(pct / 100.0f);
        Serial.printf("[CMD] duty %.0f%% -> %s\n",
                      static_cast<double>(pct), ok ? "OK" : "ERROR");
        return;
    }

    if (line.startsWith("repeats")) {
        const long n = line.substring(8).toInt();
        if (n < 0 || n > 8) {
            Serial.println("[CMD] Uso: repeats 0..8");
            return;
        }
        irManager.setRepeatCount(static_cast<uint8_t>(n));
        Serial.printf("[CMD] repeats -> %ld\n", n);
        return;
    }

    if (line.startsWith("txpin")) {
        String arg = line.substring(6);
        arg.trim();
        int  pin = Config::IR_TX_PIN;
        bool inv = false;
        if (arg == "int") {
            pin = Config::IR_TX_PIN; inv = false;
        } else if (arg == "grove") {
            pin = Config::IR_TX_PIN_GROVE; inv = true;  // LED a masa: enciende con nivel bajo
        } else if (arg == "groveh") {
            pin = Config::IR_TX_PIN_GROVE; inv = false; // módulo con disparo alto
        } else {
            Serial.println("[CMD] Uso: txpin int | grove | groveh");
            return;
        }
        const bool ok = irManager.switchTxPin(pin, inv);
        Serial.printf("[CMD] txpin %s (GPIO %d%s) -> %s\n",
                      arg.c_str(), pin, inv ? ", invertido" : "", ok ? "OK" : "ERROR");
        return;
    }

    int id = -1;
    if (line.startsWith("send ")) {
        id = line.substring(5).toInt();
    } else if (line[0] >= '0' && line[0] <= '9') {
        id = line.toInt();
    }

    if (id >= 1 && id <= 21) {
        const bool ok = irManager.sendButton(static_cast<uint8_t>(id));
        Serial.printf("[CMD] send %d -> %s\n", id, ok ? "OK" : "ERROR");
        lastUiRender = 0; // Forzar repintado inmediato de la pantalla
        return;
    }

    Serial.println("[CMD] Comando no reconocido. Usa: send N | status | duty | repeats | txpin | loopback | listen [s] | ledtest | help");
}

void pollSerialConsole() {
    while (Serial.available() > 0) {
        const char c = static_cast<char>(Serial.read());
        if (c == '\r' || c == '\n') {
            handleSerialCommand(serialLine);
            serialLine = "";
        } else if (serialLine.length() < 48) {
            serialLine += c;
        }
    }
}

void printBanner() {
    Serial.println();
    Serial.println("================================================================");
    Serial.println("  M5StickS3 (ESP32-S3) - 02 Mando Web IR RGB (Fases 2-3)");
    Serial.println("  21 teclas NEC verificadas | Emisor RMT TX en GPIO 46 @ 38 kHz");
    Serial.println("================================================================");
    Serial.printf("  WiFi: %s  ->  http://%s\n", Config::AP_SSID, Config::AP_IP);
    Serial.println("  API:  GET /api/buttons · POST /api/send?id=N · GET /api/status");
    Serial.println("  Botones: BtnA=On/Off · BtnB=Selector (control local, Fase 3)");
    Serial.println("  Consola: send N | status | duty | repeats | txpin | loopback | listen | ledtest | help");
    Serial.println("  Apunta el StickS3 hacia la bombilla RGB.");
    Serial.println("================================================================");
    Serial.println();
}

void setup() {
    auto m5cfg = M5.config();
    M5.begin(m5cfg);

    // En ESP32-S3, M5Unified deja GPIO46 en alto (pin de power-hold de otras
    // placas). En el StickS3 ese pin ataca la puerta del MOSFET del LED IR:
    // hay que dejarlo bajo para que el LED no quede encendido permanentemente.
    pinMode(Config::IR_TX_PIN, OUTPUT);
    digitalWrite(Config::IR_TX_PIN, LOW);

    // Requisitos del M5StickS3 para infrarrojos:
    //  - Apagar el amplificador AW8737 (evita ruido; imprescindible para el RX)
    //  - Activar EXT_5V para alimentar el LED IR y el receptor
    M5.Speaker.end();

    Serial.begin(Config::SERIAL_BAUD);
    delay(250);

    const bool extOk = M5.Power.setExtOutput(true);
    extOutputOk = extOk;
    Serial.printf("[PWR] EXT_5V (IR): %s\n", extOk ? "ON" : "ERROR");
    printBanner();

    display.begin();

    // Fase 3: control local con BtnA/BtnB (toggle y selector en pantalla)
    localControl.begin();

    if (!irManager.begin()) {
        Serial.println("[ERROR] El mando no podra emitir IR (RMT TX no disponible).");
    }

    if (!webPortal.begin(irManager)) {
        Serial.println("[ERROR] No se pudo iniciar el portal web SoftAP.");
    }

    lastUiRender = millis();
    display.render(irManager, webPortal.wifiReady(), webPortal.clientCount(),
                   M5.Power.getBatteryLevel());
}

void loop() {
    M5.update();

    pollSerialConsole();

    // Fase 3: toggle On/Off con BtnA y selector en pantalla con BtnA/BtnB.
    // Devuelve true si cambió la vista/índice o se envió algo: repintar ya.
    if (localControl.update(irManager)) {
        lastUiRender = 0;
    }

    // Atiende DNS (portal cautivo) y peticiones HTTP del mando web
    webPortal.loop();

    const uint8_t clients = webPortal.clientCount();
    if (clients != lastClients) {
        lastClients = clients;
        Serial.printf("[WiFi] Clientes conectados: %u\n", static_cast<unsigned>(clients));
    }

    // Refresco desacoplado de la pantalla LCD (vista según LocalControl)
    if (millis() - lastUiRender >= Config::UI_REFRESH_MS) {
        if (localControl.view() == LocalControl::View::SELECTOR) {
            display.renderSelector(localControl.selectedIndex(), webPortal.wifiReady(),
                                   clients, M5.Power.getBatteryLevel());
        } else {
            display.render(irManager, webPortal.wifiReady(), clients,
                           M5.Power.getBatteryLevel());
        }
        lastUiRender = millis();
    }

    // Latido de diagnóstico cada 15 s (útil para comprobar el estado sin navegador)
    if (millis() - lastHeartbeat >= 15000) {
        lastHeartbeat = millis();
        const IRManager::Status& st = irManager.status();
        Serial.printf("[STATUS] uptime=%lus heap=%lu clients=%u tx=%s ext5v=%s sends=%lu last=%u\n",
                      static_cast<unsigned long>(millis() / 1000),
                      static_cast<unsigned long>(ESP.getFreeHeap()),
                      static_cast<unsigned>(clients),
                      st.ready ? "RDY" : "ERR",
                      extOutputOk ? "ON" : "ERR",
                      static_cast<unsigned long>(st.sendCount),
                      static_cast<unsigned>(st.lastButtonId));
    }

    delay(1);
}
