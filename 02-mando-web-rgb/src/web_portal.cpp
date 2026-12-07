#include "web_portal.h"

#include <M5Unified.h>
#include <WiFi.h>

#include "web_ui.h"

namespace {

// Rutas que usan los sistemas operativos para detectar el portal cautivo.
const char* const CAPTIVE_PROBES[] = {
    "/generate_204",
    "/gen_204",
    "/hotspot-detect.html",
    "/library/test/success.html",
    "/connecttest.txt",
    "/ncsi.txt",
    "/redirect",
    "/canonical.html",
    "/success.txt",
};

String redirectUrl() {
    return String("http://") + Config::AP_IP + "/";
}

String buttonCommandHex(uint8_t command) {
    char buf[8];
    snprintf(buf, sizeof(buf), "0x%02X", command);
    return String(buf);
}

void sendJson(WebServer& server, int code, const String& body) {
    server.sendHeader("Cache-Control", "no-store");
    server.send(code, "application/json", body);
}

} // namespace

bool WebPortal::begin(IRManager& ir) {
    _ir         = &ir;
    _bootMillis = millis();

    WiFi.mode(WIFI_AP);

    IPAddress ip;
    ip.fromString(Config::AP_IP);
    WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0));

    const char* password = (Config::AP_PASSWORD[0] != '\0') ? Config::AP_PASSWORD : nullptr;
    _wifiReady = WiFi.softAP(Config::AP_SSID, password, Config::AP_CHANNEL, 0, Config::AP_MAX_CLIENTS);

    if (!_wifiReady) {
        Serial.println("[WiFi][ERROR] No se pudo crear el SoftAP StickS3-RGB");
        return false;
    }

    _dns.setErrorReplyCode(DNSReplyCode::NoError);
    _dns.start(Config::DNS_PORT, "*", ip);

    _server.on("/", HTTP_GET, [this]() { handleRoot(); });
    _server.on("/api/buttons", HTTP_GET, [this]() { handleButtons(); });
    _server.on("/api/send", HTTP_POST, [this]() { handleSend(); });
    _server.on("/api/send", HTTP_GET, [this]() { handleSend(); }); // Cómodo para probar con curl
    _server.on("/api/status", HTTP_GET, [this]() { handleStatus(); });

    for (const char* route : CAPTIVE_PROBES) {
        _server.on(route, HTTP_GET, [this]() { handleCaptiveProbe(); });
    }

    _server.onNotFound([this]() { handleNotFound(); });
    _server.begin();

    Serial.printf("[WiFi] SoftAP '%s' activo en http://%s (canal %u)\n",
                  Config::AP_SSID, Config::AP_IP, Config::AP_CHANNEL);
    return true;
}

void WebPortal::loop() {
    _dns.processNextRequest();
    _server.handleClient();
    _clientCount = WiFi.softAPgetStationNum();
}

void WebPortal::handleRoot() {
    _requestCount++;
    _server.sendHeader("Cache-Control", "no-store");
    _server.send_P(200, "text/html; charset=utf-8", WEB_UI_HTML);
}

void WebPortal::handleCaptiveProbe() {
    _requestCount++;
    _server.sendHeader("Location", redirectUrl());
    _server.send(302, "text/plain", "");
}

void WebPortal::handleNotFound() {
    _requestCount++;
    if (_server.uri().startsWith("/api/")) {
        sendJson(_server, 404, F("{\"ok\":false,\"error\":\"Ruta no encontrada\"}"));
        return;
    }
    // Cualquier dominio desconocido (portal cautivo) vuelve al mando web.
    _server.sendHeader("Location", redirectUrl());
    _server.send(302, "text/plain", "");
}

void WebPortal::handleButtons() {
    _requestCount++;
    sendJson(_server, 200, buttonsJson());
}

String WebPortal::buttonsJson() const {
    String json;
    json.reserve(96 + IR_BUTTON_COUNT * 110);
    char baseAddr[8];
    snprintf(baseAddr, sizeof(baseAddr), "0x%04X",
             static_cast<unsigned>(IR_BUTTONS[0].address));
    json += F("{\"count\":");
    json += static_cast<unsigned>(IR_BUTTON_COUNT);
    json += F(",\"addressHex\":\"");
    json += baseAddr;
    json += F("\",\"buttons\":[");

    char color[10];
    char hex[8];
    char entry[180];

    for (size_t i = 0; i < IR_BUTTON_COUNT; ++i) {
        const IRButton& b = IR_BUTTONS[i];
        snprintf(color, sizeof(color), "#%06lX", static_cast<unsigned long>(b.colorHex & 0xFFFFFF));
        snprintf(hex, sizeof(hex), "0x%02X", b.command);
        snprintf(entry, sizeof(entry),
                 "%s{\"id\":%u,\"name\":\"%s\",\"color\":\"%s\","
                 "\"address\":%u,\"command\":%u,\"commandHex\":\"%s\"}",
                 (i == 0) ? "" : ",",
                 static_cast<unsigned>(b.id),
                 b.name,
                 color,
                 static_cast<unsigned>(b.address),
                 static_cast<unsigned>(b.command),
                 hex);
        json += entry;
    }

    json += F("]}");
    return json;
}

void WebPortal::handleSend() {
    _requestCount++;

    if (_ir == nullptr) {
        sendJson(_server, 503, F("{\"ok\":false,\"error\":\"IR no inicializado\"}"));
        return;
    }

    if (!_server.hasArg("id")) {
        sendJson(_server, 400, F("{\"ok\":false,\"error\":\"Falta el parametro id\"}"));
        return;
    }

    const int id = _server.arg("id").toInt();
    const IRButton* button = (id >= 1 && id <= 21)
                                 ? findButtonById(static_cast<uint8_t>(id))
                                 : nullptr;
    if (button == nullptr) {
        sendJson(_server, 400, F("{\"ok\":false,\"error\":\"id fuera de rango (1..21)\"}"));
        return;
    }

    const bool ok = _ir->sendButton(button->id);

    String json;
    json.reserve(160);
    json += F("{\"ok\":");
    json += ok ? F("true") : F("false");
    json += F(",\"id\":");
    json += static_cast<unsigned>(button->id);
    json += F(",\"name\":\"");
    json += button->name;
    json += F("\",\"commandHex\":\"");
    json += buttonCommandHex(button->command);
    json += F("\"}");

    sendJson(_server, ok ? 200 : 500, json);
}

void WebPortal::handleStatus() {
    _requestCount++;
    sendJson(_server, 200, statusJson());
}

String WebPortal::statusJson() const {
    const IRManager::Status& st = _ir->status();
    const int32_t batteryPercent = M5.Power.getBatteryLevel();
    const int32_t batteryMv      = M5.Power.getBatteryVoltage();
    const uint32_t clients       = WiFi.softAPgetStationNum();

    String json;
    json.reserve(420);
    char buf[260];

    snprintf(buf, sizeof(buf),
             "{\"ok\":true,\"ssid\":\"%s\",\"ip\":\"%s\",\"clients\":%lu,"
             "\"batteryPercent\":%ld,\"batteryMv\":%ld,\"uptime\":%lu,"
             "\"heap\":%lu,\"txReady\":%s,\"sendCount\":%lu,"
             "\"duty\":%.0f,\"repeats\":%u,\"txpin\":%d,",
             Config::AP_SSID,
             WiFi.softAPIP().toString().c_str(),
             static_cast<unsigned long>(clients),
             static_cast<long>(batteryPercent),
             static_cast<long>(batteryMv),
             static_cast<unsigned long>((millis() - _bootMillis) / 1000),
             static_cast<unsigned long>(ESP.getFreeHeap()),
             st.ready ? "true" : "false",
             static_cast<unsigned long>(st.sendCount),
             static_cast<double>(_ir->carrierDuty() * 100.0f),
             static_cast<unsigned>(_ir->repeatCount()),
             _ir->txPin());
    json += buf;

    if (st.lastButtonId != 0) {
        const IRButton* b = findButtonById(st.lastButtonId);
        snprintf(buf, sizeof(buf),
                 "\"lastButton\":{\"id\":%u,\"name\":\"%s\",\"commandHex\":\"0x%02X\","
                 "\"ageMs\":%lu,\"ok\":%s}}",
                 static_cast<unsigned>(st.lastButtonId),
                 (b != nullptr) ? b->name : "?",
                 st.lastCommand,
                 static_cast<unsigned long>(millis() - st.lastSentMillis),
                 st.lastOk ? "true" : "false");
    } else {
        snprintf(buf, sizeof(buf), "\"lastButton\":null}");
    }
    json += buf;

    return json;
}
