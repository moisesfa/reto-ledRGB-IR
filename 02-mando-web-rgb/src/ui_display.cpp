#include "ui_display.h"

#include "config.h"

namespace {

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

constexpr uint16_t COLOR_BG     = rgb565(0x0B, 0x0F, 0x14);
constexpr uint16_t COLOR_PANEL  = rgb565(0x12, 0x1A, 0x23);
constexpr uint16_t COLOR_LINE   = rgb565(0x22, 0x30, 0x3F);
constexpr uint16_t COLOR_TEXT   = rgb565(0xE9, 0xF0, 0xF7);
constexpr uint16_t COLOR_DIM    = rgb565(0x8E, 0xA3, 0xB8);
constexpr uint16_t COLOR_ACCENT = rgb565(0x38, 0xBD, 0xF8);
constexpr uint16_t COLOR_OK     = rgb565(0x4A, 0xDE, 0x80);
constexpr uint16_t COLOR_BAD    = rgb565(0xF8, 0x71, 0x71);

// Convierte 0xRRGGBB a RGB565 para la pantalla.
uint16_t colorFromHex(uint32_t hex) {
    return rgb565(static_cast<uint8_t>((hex >> 16) & 0xFF),
                  static_cast<uint8_t>((hex >> 8) & 0xFF),
                  static_cast<uint8_t>(hex & 0xFF));
}

} // namespace

void UIDisplay::begin() {
    M5.Display.setRotation(3);
    M5.Display.setBrightness(160);
    _canvas.createSprite(M5.Display.width(), M5.Display.height());
    _canvas.setTextWrap(false);

    _canvas.fillScreen(COLOR_BG);
    _canvas.setTextDatum(middle_center);
    _canvas.setFont(&fonts::Font2);
    _canvas.setTextColor(COLOR_DIM);
    _canvas.drawString("Iniciando mando IR...", 120, 67);
    _canvas.pushSprite(0, 0);
}

void UIDisplay::render(const IRManager& ir, RtcManager& rtc, size_t activeSchedules,
                       bool wifiReady, uint8_t clients, int32_t batteryPercent) {
    _canvas.fillScreen(COLOR_BG);

    drawHeader(wifiReady, clients, batteryPercent);
    drawNetwork(activeSchedules, rtc);
    drawLastButton(ir);

    _canvas.pushSprite(0, 0);
}

void UIDisplay::drawHeader(bool wifiReady, uint8_t clients, int32_t batteryPercent) {
    _canvas.fillRect(0, 0, 240, 24, COLOR_PANEL);
    _canvas.drawFastHLine(0, 24, 240, COLOR_LINE);

    _canvas.setFont(&fonts::Font2);
    _canvas.setTextDatum(middle_left);
    _canvas.setTextColor(COLOR_ACCENT);
    _canvas.drawString("MANDO IR", 8, 12);

    // Indicador WiFi + clientes
    _canvas.fillCircle(104, 12, 3, wifiReady ? COLOR_OK : COLOR_BAD);
    char wifiText[16];
    if (wifiReady) {
        snprintf(wifiText, sizeof(wifiText), "AP %u", static_cast<unsigned>(clients));
    } else {
        snprintf(wifiText, sizeof(wifiText), "AP --");
    }
    _canvas.setTextColor(COLOR_DIM);
    _canvas.drawString(wifiText, 111, 12);

    // Batería: icono + porcentaje
    const int bx = 188;
    const int by = 7;
    _canvas.drawRoundRect(bx, by, 26, 11, 2, COLOR_DIM);
    _canvas.fillRect(bx + 26, by + 3, 3, 5, COLOR_DIM);

    const int level = (batteryPercent < 0) ? 100 : constrain(batteryPercent, 0, 100);
    const int fillW = (24 * level) / 100;
    const uint16_t batteryColor = (batteryPercent < 0) ? COLOR_ACCENT
                                : (level <= 20 ? COLOR_BAD : COLOR_OK);
    if (fillW > 0) {
        _canvas.fillRect(bx + 1, by + 1, fillW, 9, batteryColor);
    }

    char batteryText[12];
    if (batteryPercent < 0) {
        snprintf(batteryText, sizeof(batteryText), "USB");
    } else {
        snprintf(batteryText, sizeof(batteryText), "%ld%%", static_cast<long>(batteryPercent));
    }
    _canvas.setTextDatum(middle_right);
    _canvas.setTextColor(COLOR_TEXT);
    _canvas.drawString(batteryText, bx - 4, 12);
}

void UIDisplay::drawNetwork(size_t activeSchedules, RtcManager& rtc) {
    _canvas.setFont(&fonts::Font0);
    _canvas.setTextDatum(top_left);
    _canvas.setTextColor(COLOR_DIM);
    _canvas.drawString("WiFi / Mando web", 10, 31);

    const RtcManager::DateTime now = rtc.now();
    if (now.valid) {
        char timeText[8];
        snprintf(timeText, sizeof(timeText), "%02u:%02u",
                 static_cast<unsigned>(now.hour), static_cast<unsigned>(now.minute));
        _canvas.setFont(&fonts::Font2);
        _canvas.setTextDatum(top_right);
        _canvas.setTextColor(COLOR_ACCENT);
        _canvas.drawString(timeText, 232, 29);
        _canvas.setFont(&fonts::Font0);
        _canvas.setTextDatum(top_left);
        _canvas.setTextColor(COLOR_DIM);
    }

    _canvas.setFont(&fonts::Font4);
    _canvas.setTextDatum(top_left);
    _canvas.setTextColor(COLOR_TEXT);
    _canvas.drawString(Config::AP_IP, 8, 43);

    _canvas.setFont(&fonts::Font0);
    _canvas.setTextColor(COLOR_DIM);
    _canvas.drawString(Config::AP_SSID, 10, 75);
    _canvas.setTextDatum(top_right);
    if (rtc.ready()) {
        char scheduleText[24];
        snprintf(scheduleText, sizeof(scheduleText), "Horarios: %u",
                 static_cast<unsigned>(activeSchedules));
        _canvas.drawString(scheduleText, 232, 75);
    } else {
        _canvas.drawString("Abre el mando en el navegador", 232, 75);
    }

    _canvas.drawFastHLine(8, 91, 224, COLOR_LINE);
}

void UIDisplay::drawLastButton(const IRManager& ir) {
    const IRManager::Status& st = ir.status();

    _canvas.setFont(&fonts::Font0);
    _canvas.setTextDatum(top_left);
    _canvas.setTextColor(COLOR_DIM);
    _canvas.drawString("ULTIMO ENVIO", 10, 98);

    if (st.lastButtonId == 0) {
        _canvas.setFont(&fonts::Font2);
        _canvas.setTextColor(COLOR_DIM);
        _canvas.drawString("Sin enviar todavia", 10, 112);
        return;
    }

    const IRButton* b = ir.lastButton();
    const uint32_t ageS = (millis() - st.lastSentMillis) / 1000;

    // Muestra de color del boton
    const uint16_t color = colorFromHex(b != nullptr ? b->colorHex : 0x64748B);
    _canvas.fillRoundRect(10, 112, 34, 20, 5, color);
    _canvas.drawRoundRect(10, 112, 34, 20, 5, COLOR_LINE);

    _canvas.setFont(&fonts::Font2);
    _canvas.setTextDatum(middle_left);
    _canvas.setTextColor(COLOR_TEXT);
    _canvas.drawString(b != nullptr ? b->name : "?", 52, 120);

    char cmdText[24];
    snprintf(cmdText, sizeof(cmdText), "Cmd 0x%02X", st.lastCommand);
    _canvas.setFont(&fonts::Font0);
    _canvas.setTextColor(COLOR_DIM);
    _canvas.drawString(cmdText, 112, 120);

    char ageText[20];
    if (ageS < 1) {
        snprintf(ageText, sizeof(ageText), "ahora");
    } else {
        snprintf(ageText, sizeof(ageText), "hace %lus", static_cast<unsigned long>(ageS));
    }
    _canvas.setTextDatum(middle_right);
    _canvas.setTextColor(st.lastOk ? COLOR_OK : COLOR_BAD);
    _canvas.drawString(ageText, 232, 120);
}

// ---------------------------------------------------------------------------
// Vista SELECTOR (Fase 3)
// ---------------------------------------------------------------------------

void UIDisplay::renderSelector(size_t index, RtcManager& rtc, bool wifiReady,
                               uint8_t clients, int32_t batteryPercent) {
    _canvas.fillScreen(COLOR_BG);

    drawHeader(wifiReady, clients, batteryPercent);

    // Etiqueta del grupo y posición en el ciclo
    const bool isExit = (index == SELECTOR_EXIT_INDEX);
    const char* group = selectorGroupName(index);

    _canvas.setFont(&fonts::Font0);
    _canvas.setTextDatum(top_left);
    _canvas.setTextColor(isExit ? COLOR_DIM : COLOR_ACCENT);
    _canvas.drawString(group, 10, 31);

    char posText[16];
    snprintf(posText, sizeof(posText), "%u/%u",
             static_cast<unsigned>(index + 1), static_cast<unsigned>(SELECTOR_ITEM_COUNT));
    _canvas.setTextDatum(top_right);
    _canvas.setTextColor(COLOR_DIM);
    _canvas.drawString(posText, 232, 31);

    const RtcManager::DateTime now = rtc.now();
    if (now.valid) {
        char timeText[8];
        snprintf(timeText, sizeof(timeText), "%02u:%02u",
                 static_cast<unsigned>(now.hour), static_cast<unsigned>(now.minute));
        _canvas.setFont(&fonts::Font2);
        _canvas.setTextDatum(middle_center);
        _canvas.setTextColor(COLOR_ACCENT);
        _canvas.drawString(timeText, 120, 35);
    }

    // Panel central con el ítem actual
    _canvas.drawRoundRect(8, 44, 224, 56, 6, isExit ? COLOR_LINE : COLOR_ACCENT);

    if (isExit) {
        // Ítem de salida: en gris y sin muestra de color
        _canvas.setFont(&fonts::Font4);
        _canvas.setTextDatum(middle_center);
        _canvas.setTextColor(COLOR_DIM);
        _canvas.drawString("Volver a estado", 120, 72);
    } else {
        const uint8_t id = SELECTOR_ITEMS[index];
        const IRButton* b = findButtonById(id);
        const uint16_t color = colorFromHex(b != nullptr ? b->colorHex : 0x64748B);

        _canvas.fillRoundRect(18, 61, 34, 22, 5, color);
        _canvas.drawRoundRect(18, 61, 34, 22, 5, COLOR_LINE);

        _canvas.setFont(&fonts::Font4);
        _canvas.setTextDatum(middle_left);
        _canvas.setTextColor(COLOR_TEXT);
        _canvas.drawString(b != nullptr ? b->name : "?", 62, 72);
    }

    // Pistas de gesto
    _canvas.setFont(&fonts::Font0);
    _canvas.setTextDatum(middle_center);
    _canvas.setTextColor(COLOR_DIM);
    _canvas.drawString("A=OK   B=Siguiente   B(mant.)=Rapido", 120, 118);

    _canvas.pushSprite(0, 0);
}
