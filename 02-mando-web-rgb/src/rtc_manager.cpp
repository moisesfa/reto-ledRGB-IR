#include "rtc_manager.h"

#include <time.h>

#include "config.h"

namespace {
constexpr uint8_t REG_SECONDS = 0x00;
constexpr uint8_t REG_CONTROL = 0x0E;
constexpr uint8_t REG_STATUS = 0x0F;
constexpr uint8_t REG_SRAM_ADDRESS = 0x18;
constexpr uint8_t REG_SRAM_DATA = 0x19;
constexpr uint8_t SRAM_TEST_ADDRESS = 0xA5;
constexpr uint8_t STATUS_OSF = 0x80;

bool validDate(uint16_t year, uint8_t month, uint8_t day) {
    if (year < 2000 || year > 2099 || month < 1 || month > 12 || day < 1) return false;
    static const uint8_t days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    uint8_t maxDay = days[month - 1];
    if (month == 2 && ((year % 4) == 0)) maxDay = 29;
    return day <= maxDay;
}

uint32_t toEpoch(uint16_t year, uint8_t month, uint8_t day,
                 uint8_t hour, uint8_t minute, uint8_t second) {
    uint32_t days = 0;
    for (uint16_t y = 1970; y < year; ++y) {
        days += ((y % 4) == 0 && ((y % 100) != 0 || (y % 400) == 0)) ? 366 : 365;
    }
    for (uint8_t m = 1; m < month; ++m) {
        static const uint8_t monthDays[] = {31,28,31,30,31,30,31,31,30,31,30,31};
        days += monthDays[m - 1];
        if (m == 2 && ((year % 4) == 0 && ((year % 100) != 0 || (year % 400) == 0))) ++days;
    }
    days += day - 1;
    return days * 86400UL + hour * 3600UL + minute * 60UL + second;
}
}

uint8_t RtcManager::fromBcd(uint8_t value) {
    return static_cast<uint8_t>((value >> 4) * 10 + (value & 0x0F));
}

uint8_t RtcManager::toBcd(uint8_t value) {
    return static_cast<uint8_t>(((value / 10) << 4) | (value % 10));
}

uint8_t RtcManager::readRegister(uint8_t address) {
    _spi.beginTransaction(SPISettings(Config::RTC_SPI_HZ, MSBFIRST, SPI_MODE3));
    digitalWrite(Config::RTC_SPI_CS, LOW);
    // DS3234: bit 7 clear = read (unlike many other SPI peripherals).
    _spi.transfer(address & 0x7F);
    const uint8_t value = _spi.transfer(0x00);
    digitalWrite(Config::RTC_SPI_CS, HIGH);
    _spi.endTransaction();
    return value;
}

void RtcManager::writeRegister(uint8_t address, uint8_t value) {
    _spi.beginTransaction(SPISettings(Config::RTC_SPI_HZ, MSBFIRST, SPI_MODE3));
    digitalWrite(Config::RTC_SPI_CS, LOW);
    // DS3234: bit 7 set = write.
    _spi.transfer(address | 0x80);
    _spi.transfer(value);
    digitalWrite(Config::RTC_SPI_CS, HIGH);
    _spi.endTransaction();
}

bool RtcManager::probeSram() {
    const uint8_t originalAddress = readRegister(REG_SRAM_ADDRESS);
    writeRegister(REG_SRAM_ADDRESS, SRAM_TEST_ADDRESS);
    const uint8_t originalData = readRegister(REG_SRAM_DATA);

    writeRegister(REG_SRAM_ADDRESS, SRAM_TEST_ADDRESS);
    writeRegister(REG_SRAM_DATA, 0x5A);
    writeRegister(REG_SRAM_ADDRESS, SRAM_TEST_ADDRESS);
    const uint8_t first = readRegister(REG_SRAM_DATA);
    writeRegister(REG_SRAM_ADDRESS, SRAM_TEST_ADDRESS);
    writeRegister(REG_SRAM_DATA, 0xA5);
    writeRegister(REG_SRAM_ADDRESS, SRAM_TEST_ADDRESS);
    const uint8_t second = readRegister(REG_SRAM_DATA);

    // Restore both the test cell and SRAM address pointer.
    writeRegister(REG_SRAM_ADDRESS, SRAM_TEST_ADDRESS);
    writeRegister(REG_SRAM_DATA, originalData);
    writeRegister(REG_SRAM_ADDRESS, originalAddress);
    Serial.printf("[RTC] Prueba SRAM: leido 0x%02X / 0x%02X\n", first, second);
    return first == 0x5A && second == 0xA5;
}

bool RtcManager::readRegisters(uint8_t* data, size_t count) {
    if (!_ready || data == nullptr || count == 0) return false;
    _spi.beginTransaction(SPISettings(Config::RTC_SPI_HZ, MSBFIRST, SPI_MODE3));
    digitalWrite(Config::RTC_SPI_CS, LOW);
    _spi.transfer(REG_SECONDS & 0x7F);
    for (size_t i = 0; i < count; ++i) data[i] = _spi.transfer(0x00);
    digitalWrite(Config::RTC_SPI_CS, HIGH);
    _spi.endTransaction();
    return true;
}

bool RtcManager::begin() {
    pinMode(Config::RTC_SPI_CS, OUTPUT);
    digitalWrite(Config::RTC_SPI_CS, HIGH);
    _spi.begin(Config::RTC_SPI_SCK, Config::RTC_SPI_MISO,
               Config::RTC_SPI_MOSI, Config::RTC_SPI_CS);
    _ready = probeSram();
    if (_ready) {
        // BBSQW/INTCN: no usamos SQW ni alarmas, se dejan desactivadas.
        writeRegister(REG_CONTROL, 0x04);
        Serial.println("[RTC] DS3234 listo en HAT2 (SPI)");
        if (readRegister(REG_STATUS) & STATUS_OSF) {
            Serial.println("[RTC] OSF=1: hora no válida; sincroniza desde la web o Serial");
        }
    } else {
        Serial.println("[RTC] DS3234 no detectado (SRAM SPI sin respuesta); funciones horarias desactivadas");
    }
    return _ready;
}

RtcManager::DateTime RtcManager::now() {
    const uint32_t nowMs = millis();
    if (_hasCache && nowMs - _lastReadMs < 1000) return _cached;
    _lastReadMs = nowMs;
    _hasCache = true;
    _cached = DateTime{};
    DateTime result;
    if (!_ready) return result;

    uint8_t r[7];
    if (!readRegisters(r, sizeof(r))) return result;
    if (readRegister(REG_STATUS) & STATUS_OSF) return _cached;
    if (r[0] & 0x80) return _cached; // Oscillator stopped flag in seconds register

    result.second = fromBcd(r[0] & 0x7F);
    result.minute = fromBcd(r[1] & 0x7F);
    result.hour = (r[2] & 0x40)
        ? static_cast<uint8_t>((fromBcd(r[2] & 0x1F) % 12) + ((r[2] & 0x20) ? 12 : 0))
        : fromBcd(r[2] & 0x3F);
    result.day = fromBcd(r[4] & 0x3F);
    result.month = fromBcd(r[5] & 0x1F);
    result.year = static_cast<uint16_t>(2000 + fromBcd(r[6]));
    if (r[5] & 0x80) result.year += 100;

    if (result.second > 59 || result.minute > 59 || result.hour > 23 ||
        !validDate(result.year, result.month, result.day)) return _cached;

    result.epoch = toEpoch(result.year, result.month, result.day,
                           result.hour, result.minute, result.second);
    result.valid = true;
    _cached = result;
    return _cached;
}

bool RtcManager::set(uint16_t year, uint8_t month, uint8_t day,
                     uint8_t hour, uint8_t minute, uint8_t second) {
    if (!_ready || !validDate(year, month, day) || hour > 23 || minute > 59 || second > 59) {
        return false;
    }
    // DS3234: segundos, minutos, horas (24 h), día semana, fecha, mes/centuria, año.
    const uint8_t regs[] = {
        toBcd(second), toBcd(minute), toBcd(hour), 1,
        toBcd(day), static_cast<uint8_t>(toBcd(month) | (year >= 2100 ? 0x80 : 0)),
        toBcd(static_cast<uint8_t>(year % 100))
    };
    for (uint8_t i = 0; i < sizeof(regs); ++i) writeRegister(i, regs[i]);
    writeRegister(REG_STATUS, static_cast<uint8_t>(readRegister(REG_STATUS) & ~STATUS_OSF));
    _hasCache = false;
    const DateTime check = now();
    return check.valid;
}

bool RtcManager::setFromEpoch(uint32_t epoch) {
    time_t raw = static_cast<time_t>(epoch);
    struct tm tmValue{};
    if (gmtime_r(&raw, &tmValue) == nullptr) return false;
    const uint16_t year = static_cast<uint16_t>(tmValue.tm_year + 1900);
    if (year < 2020 || year > 2099) return false;
    return set(year, static_cast<uint8_t>(tmValue.tm_mon + 1),
               static_cast<uint8_t>(tmValue.tm_mday),
               static_cast<uint8_t>(tmValue.tm_hour),
               static_cast<uint8_t>(tmValue.tm_min),
               static_cast<uint8_t>(tmValue.tm_sec));
}
