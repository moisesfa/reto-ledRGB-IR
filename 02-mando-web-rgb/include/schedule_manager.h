#pragma once

#include <Arduino.h>

#include "rtc_manager.h"

class IRManager;

class ScheduleManager {
public:
    struct Entry {
        bool used = false;
        bool enabled = false;
        uint8_t hour = 0;
        uint8_t minute = 0;
        uint8_t buttonId = 0;
        uint8_t daysMask = 0x7F; // Lunes..domingo en bits 0..6
    };

    void begin(RtcManager& rtc, IRManager& ir);
    void update();
    size_t count() const { return _count; }
    size_t activeCount() const { return _activeCount; }
    const Entry& entry(size_t index) const { return _entries[index]; }
    bool save(uint8_t slot, uint8_t hour, uint8_t minute, uint8_t buttonId,
              uint8_t daysMask, bool enabled);
    bool remove(uint8_t slot);
    bool toggle(uint8_t slot, bool enabled);
    bool clear();
    bool nextEvent(Entry& entry, uint8_t& slot, uint16_t& minutesUntil);

private:
    void load();
    void persist(uint8_t slot);
    void recount();

    RtcManager* _rtc = nullptr;
    IRManager* _ir = nullptr;
    Entry _entries[8]{};
    uint32_t _lastMinute[8]{};
    size_t _count = 0;
    size_t _activeCount = 0;
};
