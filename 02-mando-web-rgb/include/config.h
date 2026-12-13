#pragma once

#include <Arduino.h>

// Configuración global del mando web IR para M5StickS3 (SKU: K150).
// Fase 2 (v1): emisión de los 21 códigos NEC verificados, sin clonación.
namespace Config {

// --- Pines IR del M5StickS3 ---
constexpr int IR_TX_PIN = 46; // Emisor IR interno (requiere M5.Power.setExtOutput(true))
constexpr int IR_RX_PIN = 42; // Reservado para diagnóstico (loopback/listen) e inspector IR (Fase 3)

// LED IR externo por el Grove PORT.A (amarillo = G9, rojo = 5V EXT_5V).
// Con `txpin grove` el LED se enciende cuando G9 va BAJO (LED a masa);
// con `txpin groveh` se enciende con nivel ALTO (módulo con disparo alto).
constexpr int IR_TX_PIN_GROVE = 9;

// --- Punto de acceso WiFi (SoftAP) ---
constexpr char    AP_SSID[]     = "StickS3-RGB";
constexpr char    AP_PASSWORD[] = ""; // Vacío = red abierta (más cómoda en la v1)
constexpr uint8_t AP_CHANNEL    = 6;
constexpr uint8_t AP_MAX_CLIENTS = 4;
constexpr char    AP_IP[]       = "192.168.4.1";

// --- Servidores ---
constexpr uint16_t HTTP_PORT = 80;
constexpr uint16_t DNS_PORT  = 53; // Portal cautivo: redirige todo a 192.168.4.1

// --- Parámetros NEC / RMT TX ---
constexpr uint32_t RMT_RESOLUTION_HZ = 1000000; // 1 us por tick
constexpr uint32_t NEC_CARRIER_HZ    = 38000;   // Portadora estándar de 38 kHz
// OJO: aunque el header de IDF 5.5 documenta 0..100, rmt_tx_modulate_carrier()
// calcula high_ticks = total_ticks * duty_cycle, así que debe ser una fracción 0..1.
// 0.50 = más potencia media que el 0.33 típico -> más alcance (ajustable con "duty").
constexpr float    NEC_DUTY_CYCLE    = 0.50f;   // 50 % del periodo de 38 kHz
constexpr uint32_t NEC_TX_TIMEOUT_MS = 200;     // Espera máxima a que termine una trama

// Repeticiones NEC tras la trama de datos (como el mando físico al mantener pulsado).
// Algunos receptores de bombilla necesitan más de una trama para validar la tecla.
constexpr uint8_t  NEC_REPEAT_COUNT  = 3;
constexpr uint32_t NEC_REPEAT_GAP_MS = 20;      // Hueco adicional entre trama y repeat

// --- Tiempos de la aplicación ---
constexpr uint32_t UI_REFRESH_MS   = 250;  // Refresco de la pantalla LCD
constexpr uint32_t STATUS_POLL_MS  = 2000; // Sondeo de estado desde la web
constexpr uint32_t SERIAL_BAUD     = 115200;
constexpr uint16_t HTTP_TIMEOUT_MS = 3000;

// --- Control local (Fase 3) ---
// M5Unified 0.2.x no genera eventos de repetición: el auto-avance del selector
// se mide con millis() tras mantener BtnB.
constexpr uint32_t SELECTOR_HOLD_ADVANCE_MS  = 600; // Retención inicial antes del auto-avance
constexpr uint32_t SELECTOR_ADVANCE_EVERY_MS = 300; // Intervalo del auto-avance

// --- RTC DS3234 en el HAT2 (SPI remapeado) ---
constexpr int RTC_SPI_SCK  = 5; // G5
constexpr int RTC_SPI_MISO = 4; // G4
constexpr int RTC_SPI_MOSI = 6; // G6
constexpr int RTC_SPI_CS   = 7; // G7
constexpr uint32_t RTC_SPI_HZ = 1000000; // Muy por debajo del máximo del DS3234
constexpr uint8_t SCHEDULE_MAX = 8;

} // namespace Config
