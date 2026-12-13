#include <Arduino.h>
#include <M5Unified.h>

#include <NecReceiver.h>

#include "config.h"
#include "ir_manager.h"
#include "local_control.h"
#include "rtc_manager.h"
#include "schedule_manager.h"
#include "ui_display.h"
#include "web_portal.h"

IRManager irManager;
WebPortal webPortal;
UIDisplay display;
NecReceiver loopbackRx;
bool loopbackRxReady = false;
LocalControl localControl;
RtcManager rtcManager;
ScheduleManager scheduleManager;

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
        Serial.println("[CMD] send N | status | statusjson | buttons | duty 10..85 | repeats 0..8 | txpin int|grove|groveh | rtc [set HH:MM[:SS]] | sched list|add HH:MM N [diasMask]|del N|clear|on|off N | loopback | listen [s] | ledtest | help");
        return;
    }

    if (line.equalsIgnoreCase("rtc")) {
        const RtcManager::DateTime now = rtcManager.now();
        if (!rtcManager.ready()) Serial.println("[RTC] DS3234 no detectado");
        else if (!now.valid) Serial.println("[RTC] Hora no válida (OSF o fecha incorrecta); usa rtc set HH:MM[:SS] o sincroniza desde la web");
        else Serial.printf("[RTC] %04u-%02u-%02u %02u:%02u:%02u (hora local)\n",
                           static_cast<unsigned>(now.year), static_cast<unsigned>(now.month),
                           static_cast<unsigned>(now.day), static_cast<unsigned>(now.hour),
                           static_cast<unsigned>(now.minute), static_cast<unsigned>(now.second));
        return;
    }

    if (line.startsWith("rtc set ")) {
        int hour = -1, minute = -1, second = 0;
        const int fields = sscanf(line.c_str() + 8, "%d:%d:%d", &hour, &minute, &second);
        if (fields < 2 || hour < 0 || hour > 23 || minute < 0 || minute > 59 ||
            second < 0 || second > 59 || !rtcManager.ready()) {
            Serial.println("[RTC] Uso: rtc set HH:MM[:SS] (requiere DS3234 conectado)");
            return;
        }
        RtcManager::DateTime now = rtcManager.now();
        const uint16_t year = now.valid ? now.year : 2000;
        const uint8_t month = now.valid ? now.month : 1;
        const uint8_t day = now.valid ? now.day : 1;
        const bool ok = rtcManager.set(year, month, day, hour, minute, second);
        Serial.printf("[RTC] Hora %02d:%02d:%02d -> %s%s\n", hour, minute, second,
                      ok ? "OK" : "ERROR",
                      now.valid ? "" : " (fecha inicializada a 2000-01-01; sincroniza desde la web para corregirla)");
        return;
    }

    if (line.equalsIgnoreCase("sched list")) {
        for (uint8_t i = 0; i < Config::SCHEDULE_MAX; ++i) {
            const ScheduleManager::Entry& e = scheduleManager.entry(i);
            if (!e.used) continue;
            const IRButton* button = findButtonById(e.buttonId);
            Serial.printf("[SCHED] %u %s %02u:%02u dias=0x%02X tecla=%u %s\n",
                          static_cast<unsigned>(i + 1), e.enabled ? "ON" : "OFF",
                          static_cast<unsigned>(e.hour), static_cast<unsigned>(e.minute),
                          static_cast<unsigned>(e.daysMask),
                          static_cast<unsigned>(e.buttonId), button ? button->name : "?");
        }
        if (scheduleManager.count() == 0) Serial.println("[SCHED] Sin horarios");
        return;
    }

    if (line.startsWith("sched add ")) {
        int hour = -1, minute = -1, id = -1, daysMask = 0x7F;
        const int fields = sscanf(line.c_str() + 10, "%d:%d %d %d",
                                  &hour, &minute, &id, &daysMask);
        if (fields < 3 || hour < 0 || hour > 23 || minute < 0 || minute > 59 ||
            id < 1 || id > 21 || daysMask < 1 || daysMask > 0x7F) {
            Serial.println("[SCHED] Uso: sched add HH:MM N [diasMask 1..127]; bits 0..6 = L..D");
            return;
        }
        uint8_t slot = 0;
        for (uint8_t i = 0; i < Config::SCHEDULE_MAX; ++i) {
            if (!scheduleManager.entry(i).used) { slot = i + 1; break; }
        }
        if (slot == 0) {
            Serial.println("[SCHED] Límite alcanzado (8). Libera uno con sched del N");
            return;
        }
        const bool ok = scheduleManager.save(slot, hour, minute, id,
                                             static_cast<uint8_t>(daysMask), true);
        Serial.printf("[SCHED] add slot=%u -> %s\n", static_cast<unsigned>(slot), ok ? "OK" : "ERROR");
        return;
    }

    if (line.startsWith("sched del ")) {
        const int slot = line.substring(10).toInt();
        const bool ok = slot >= 1 && slot <= Config::SCHEDULE_MAX &&
                        scheduleManager.remove(static_cast<uint8_t>(slot));
        Serial.printf("[SCHED] del %d -> %s\n", slot, ok ? "OK" : "ERROR");
        return;
    }
    if (line.equalsIgnoreCase("sched clear")) {
        scheduleManager.clear();
        Serial.println("[SCHED] Lista vaciada");
        return;
    }
    if (line.startsWith("sched on ") || line.startsWith("sched off ")) {
        const bool enabled = line.startsWith("sched on ");
        const int slot = line.substring(enabled ? 9 : 10).toInt();
        const bool ok = slot >= 1 && slot <= Config::SCHEDULE_MAX &&
                        scheduleManager.toggle(static_cast<uint8_t>(slot), enabled);
        Serial.printf("[SCHED] %s %d -> %s\n", enabled ? "on" : "off", slot, ok ? "OK" : "ERROR");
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

    Serial.println("[CMD] Comando no reconocido. Usa help para ver los comandos.");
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
    Serial.println("  M5StickS3 (ESP32-S3) - 02 Mando Web IR RGB (Fases 2-4)");
    Serial.println("  21 teclas NEC verificadas | Emisor RMT TX en GPIO 46 @ 38 kHz");
    Serial.println("================================================================");
    Serial.printf("  WiFi: %s  ->  http://%s\n", Config::AP_SSID, Config::AP_IP);
    Serial.println("  API:  GET /api/buttons · POST /api/send?id=N · GET /api/status");
    Serial.println("        GET/POST /api/rtc · GET/POST/DELETE /api/schedule");
    Serial.println("  Botones: BtnA=On/Off · BtnB=Selector (control local, Fase 3)");
    Serial.println("  Consola: send N | rtc | rtc set HH:MM[:SS] | sched list/add/del/on/off/clear | help");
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
    rtcManager.begin();

    // Fase 3: control local con BtnA/BtnB (toggle y selector en pantalla)
    localControl.begin();

    if (!irManager.begin()) {
        Serial.println("[ERROR] El mando no podra emitir IR (RMT TX no disponible).");
    }

    scheduleManager.begin(rtcManager, irManager);

    if (!webPortal.begin(irManager, rtcManager, scheduleManager)) {
        Serial.println("[ERROR] No se pudo iniciar el portal web SoftAP.");
    }

    lastUiRender = millis();
    display.render(irManager, rtcManager, scheduleManager.activeCount(),
                   webPortal.wifiReady(), webPortal.clientCount(), M5.Power.getBatteryLevel());
}

void loop() {
    M5.update();

    pollSerialConsole();

    // Fase 3: toggle On/Off con BtnA y selector en pantalla con BtnA/BtnB.
    // Devuelve true si cambió la vista/índice o se envió algo: repintar ya.
    if (localControl.update(irManager)) {
        lastUiRender = 0;
    }

    scheduleManager.update();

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
            display.renderSelector(localControl.selectedIndex(), rtcManager, webPortal.wifiReady(),
                                   clients, M5.Power.getBatteryLevel());
        } else {
            display.render(irManager, rtcManager, scheduleManager.activeCount(), webPortal.wifiReady(), clients,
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
