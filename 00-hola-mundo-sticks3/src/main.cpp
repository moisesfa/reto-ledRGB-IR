#include <Arduino.h>
#include <M5Unified.h>
#include <M5GFX.h>

// Sprite (doble buffer en RAM/PSRAM) para dibujar en la pantalla 240x135 sin parpadeos
M5Canvas canvas(&M5.Display);

// Variables de estado para la demo interactiva
uint32_t counter = 0;
uint8_t themeIndex = 0;
unsigned long lastRefresh = 0;

struct Theme {
    const char* name;
    uint16_t bgColor;
    uint16_t accentColor;
};

const Theme themes[] = {
    {"Azul Cian",   0x0863, TFT_CYAN},
    {"Verde Neon",  0x0120, TFT_GREEN},
    {"Rojo Coral",  0x2000, 0xF986},
    {"Morado RGB",  0x1804, TFT_MAGENTA}
};
const uint8_t NUM_THEMES = sizeof(themes) / sizeof(themes[0]);

void drawScreen() {
    const Theme& theme = themes[themeIndex];
    canvas.fillSprite(theme.bgColor);

    // 1. Barra superior: Título y Batería
    canvas.fillRect(0, 0, 240, 24, 0x10A2);
    canvas.setTextColor(theme.accentColor);
    canvas.setTextDatum(middle_left);
    canvas.setFont(&fonts::Font2);
    canvas.drawString("M5StickS3 - Fase 0", 8, 12);

    int32_t batLevel = M5.Power.getBatteryLevel();
    int16_t batVolt  = M5.Power.getBatteryVoltage();
    char batStr[24];
    snprintf(batStr, sizeof(batStr), "%ld%% (%.2fV)", (long)batLevel, batVolt / 1000.0f);
    canvas.setTextColor(TFT_WHITE);
    canvas.setTextDatum(middle_right);
    canvas.drawString(batStr, 232, 12);

    // 2. Cuerpo central: "HOLA MUNDO" y contador
    canvas.drawRoundRect(6, 30, 228, 76, 6, theme.accentColor);

    canvas.setTextDatum(middle_center);
    canvas.setTextColor(TFT_WHITE);
    canvas.setFont(&fonts::FreeSansBold12pt7b);
    canvas.drawString("HOLA MUNDO!", 120, 52);

    canvas.setFont(&fonts::Font2);
    canvas.setTextColor(theme.accentColor);
    char infoStr[48];
    snprintf(infoStr, sizeof(infoStr), "BtnA: %lu  |  Tema: %s",
             (unsigned long)counter, theme.name);
    canvas.drawString(infoStr, 120, 86);

    // 3. Barra inferior: Ayuda de botones físicos (G11 y G12)
    canvas.fillRect(0, 112, 240, 23, 0x10A2);
    canvas.setTextColor(TFT_LIGHTGRAY);
    canvas.setTextDatum(middle_center);
    canvas.setFont(&fonts::Font2);
    canvas.drawString("BtnA (G11): +1   |   BtnB (G12): Color", 120, 123);

    // Volcar el buffer completo a la pantalla ST7789P3
    canvas.pushSprite(0, 0);
}

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);

    // Apagar el amplificador del altavoz para evitar cualquier ruido de fondo
    M5.Speaker.end();

    // Configurar pantalla ST7789P3 en formato horizontal (240x135)
    M5.Display.setRotation(1);
    M5.Display.setBrightness(180);

    // Crear el sprite del tamaño completo de la pantalla
    canvas.createSprite(M5.Display.width(), M5.Display.height());

    Serial.begin(115200);
    delay(300);

    Serial.println("==========================================");
    Serial.println("  M5StickS3 (ESP32-S3) - Fase 0 Hola Mundo");
    Serial.println("==========================================");
    Serial.printf("Flash: %u MB | PSRAM libre: %u bytes\n",
                  ESP.getFlashChipSize() / (1024 * 1024),
                  ESP.getFreePsram());

    drawScreen();
}

void loop() {
    // Imprescindible en M5Unified para leer el estado de BtnA (G11) y BtnB (G12)
    M5.update();

    bool needsRedraw = false;

    // Botón A (frontal grande - GPIO 11): Incrementa el contador
    if (M5.BtnA.wasPressed()) {
        counter++;
        needsRedraw = true;
        Serial.printf("[BtnA - G11] Pulsado -> Contador = %lu\n", (unsigned long)counter);
    }

    // Botón B (lateral derecho - GPIO 12): Cambia el color del tema
    if (M5.BtnB.wasPressed()) {
        themeIndex = (themeIndex + 1) % NUM_THEMES;
        needsRedraw = true;
        Serial.printf("[BtnB - G12] Pulsado -> Tema = %s\n", themes[themeIndex].name);
    }

    // Refrescar batería cada 2 segundos o cuando se pulse un botón
    if (needsRedraw || (millis() - lastRefresh >= 2000)) {
        lastRefresh = millis();
        drawScreen();
    }

    delay(10);
}
