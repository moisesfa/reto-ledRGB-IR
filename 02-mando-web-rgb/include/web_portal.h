#pragma once

#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>

#include "config.h"
#include "ir_manager.h"

// Portal cautivo + API REST del mando web.
class WebPortal {
public:
    bool begin(IRManager& ir);
    void loop();

    void    setClientCount(uint8_t count) { _clientCount = count; }
    uint8_t clientCount()  const { return _clientCount; }
    bool    wifiReady()    const { return _wifiReady; }
    uint32_t requestCount() const { return _requestCount; }

    // JSON de /api/buttons (también accesible por la consola serie para diagnóstico).
    String buttonsJson() const;

    // JSON de /api/status (batería, clientes, último envío).
    String statusJson() const;

private:
    void handleRoot();
    void handleButtons();
    void handleSend();
    void handleStatus();
    void handleNotFound();
    void handleCaptiveProbe();

    WebServer  _server{Config::HTTP_PORT};
    DNSServer  _dns;
    IRManager* _ir           = nullptr;
    bool       _wifiReady    = false;
    uint8_t    _clientCount  = 0;
    uint32_t   _requestCount = 0;
    uint32_t   _bootMillis   = 0;
};
