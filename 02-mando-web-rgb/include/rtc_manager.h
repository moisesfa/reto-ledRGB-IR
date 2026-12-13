#pragma once

#include <Arduino.h>
#include <SPI.h>

class RtcManager {
public:
    struct DateTime {
        bool valid = false;
        uint16_t year = 0;
        uint8_t month = 0, day = 0, hour = 0, minute = 0, second = 0;
        uint32_t epoch = 0;
    };

    bool begin();
    bool ready() const { return _ready; }
    DateTime now();
    bool set(uint16_t year, uint8_t month, uint8_t day,
             uint8_t hour, uint8_t minute, uint8_t second);
    bool setFromEpoch(uint32_t epoch);

private:
    uint8_t readRegister(uint8_t address);
    void writeRegister(uint8_t address, uint8_t value);
    bool probeSram();
    bool readRegisters(uint8_t* data, size_t count);
    static uint8_t fromBcd(uint8_t value);
    static uint8_t toBcd(uint8_t value);

    bool _ready = false;
    bool _hasCache = false;
    uint32_t _lastReadMs = 0;
    DateTime _cached{};
    SPIClass& _spi = SPI;
};
