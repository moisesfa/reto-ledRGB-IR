#include "schedule_manager.h"

#include <Preferences.h>

#include "config.h"
#include "ir_manager.h"

namespace {
constexpr char NVS_NAMESPACE[] = "sched";

uint8_t weekdayMondayZero(uint32_t epoch) {
    // 1970-01-01 fue jueves; el epoch del RTC representa hora local como UTC.
    return static_cast<uint8_t>(((epoch / 86400UL) + 3) % 7);
}
}

void ScheduleManager::begin(RtcManager& rtc, IRManager& ir) {
    _rtc = &rtc;
    _ir = &ir;
    load();
}

void ScheduleManager::load() {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, true)) {
        Serial.println("[SCHED] No se pudo abrir NVS; horarios vacíos");
        return;
    }
    for (uint8_t i = 0; i < Config::SCHEDULE_MAX; ++i) {
        char key[8];
        snprintf(key, sizeof(key), "e%u", static_cast<unsigned>(i + 1));
        if (prefs.isKey(key)) {
            Entry& e = _entries[i];
            e.used = true;
            e.enabled = prefs.getBool((String(key) + "n").c_str(), false);
            e.hour = prefs.getUChar((String(key) + "h").c_str(), 0);
            e.minute = prefs.getUChar((String(key) + "m").c_str(), 0);
            e.buttonId = prefs.getUChar((String(key) + "b").c_str(), 0);
            // Entradas antiguas no tenían máscara: mantenerlas como eventos diarios.
            e.daysMask = prefs.getUChar((String(key) + "d").c_str(), 0x7F);
            _lastMinute[i] = prefs.getUInt((String(key) + "l").c_str(), 0);
            if (e.hour > 23 || e.minute > 59 || e.daysMask == 0 || e.daysMask > 0x7F ||
                findButtonById(e.buttonId) == nullptr) {
                e = Entry{};
            }
        }
    }
    prefs.end();
    recount();
    Serial.printf("[SCHED] %u horario(s) cargado(s), %u activo(s)\n",
                  static_cast<unsigned>(_count), static_cast<unsigned>(_activeCount));
}

void ScheduleManager::persist(uint8_t slot) {
    if (slot < 1 || slot > Config::SCHEDULE_MAX) return;
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        Serial.println("[SCHED][ERROR] No se pudo guardar NVS");
        return;
    }
    const uint8_t i = slot - 1;
    char key[8];
    snprintf(key, sizeof(key), "e%u", static_cast<unsigned>(slot));
    if (!_entries[i].used) {
        prefs.remove(key);
        prefs.remove((String(key) + "n").c_str());
        prefs.remove((String(key) + "h").c_str());
        prefs.remove((String(key) + "m").c_str());
        prefs.remove((String(key) + "b").c_str());
        prefs.remove((String(key) + "d").c_str());
        prefs.remove((String(key) + "l").c_str());
    } else {
        prefs.putBool((String(key) + "n").c_str(), _entries[i].enabled);
        prefs.putUChar((String(key) + "h").c_str(), _entries[i].hour);
        prefs.putUChar((String(key) + "m").c_str(), _entries[i].minute);
        prefs.putUChar((String(key) + "b").c_str(), _entries[i].buttonId);
        prefs.putUChar((String(key) + "d").c_str(), _entries[i].daysMask);
        prefs.putUInt((String(key) + "l").c_str(), _lastMinute[i]);
        prefs.putBool(key, true);
    }
    prefs.end();
}

void ScheduleManager::recount() {
    _count = _activeCount = 0;
    for (const Entry& e : _entries) {
        if (!e.used) continue;
        ++_count;
        if (e.enabled) ++_activeCount;
    }
}

bool ScheduleManager::save(uint8_t slot, uint8_t hour, uint8_t minute,
                           uint8_t buttonId, uint8_t daysMask, bool enabled) {
    if (slot < 1 || slot > Config::SCHEDULE_MAX || hour > 23 || minute > 59 ||
        daysMask == 0 || daysMask > 0x7F || findButtonById(buttonId) == nullptr) return false;
    Entry& e = _entries[slot - 1];
    e.used = true;
    e.enabled = enabled;
    e.hour = hour;
    e.minute = minute;
    e.buttonId = buttonId;
    e.daysMask = daysMask;
    _lastMinute[slot - 1] = 0;
    persist(slot);
    recount();
    return true;
}

bool ScheduleManager::remove(uint8_t slot) {
    if (slot < 1 || slot > Config::SCHEDULE_MAX || !_entries[slot - 1].used) return false;
    _entries[slot - 1] = Entry{};
    _lastMinute[slot - 1] = 0;
    persist(slot);
    recount();
    return true;
}

bool ScheduleManager::toggle(uint8_t slot, bool enabled) {
    if (slot < 1 || slot > Config::SCHEDULE_MAX || !_entries[slot - 1].used) return false;
    _entries[slot - 1].enabled = enabled;
    persist(slot);
    recount();
    return true;
}

bool ScheduleManager::clear() {
    bool changed = false;
    for (uint8_t i = 0; i < Config::SCHEDULE_MAX; ++i) {
        if (_entries[i].used) {
            _entries[i] = Entry{};
            _lastMinute[i] = 0;
            persist(i + 1);
            changed = true;
        }
    }
    recount();
    return changed;
}

bool ScheduleManager::nextEvent(Entry& next, uint8_t& slot, uint16_t& minutesUntil) {
    if (_rtc == nullptr) return false;
    const RtcManager::DateTime now = _rtc->now();
    if (!now.valid) return false;
    bool found = false;
    uint16_t best = 0xFFFF;
    const uint16_t nowMinute = static_cast<uint16_t>(now.hour * 60 + now.minute);
    const uint8_t today = weekdayMondayZero(now.epoch);
    for (uint8_t i = 0; i < Config::SCHEDULE_MAX; ++i) {
        const Entry& e = _entries[i];
        if (!e.used || !e.enabled) continue;
        const uint16_t eventMinute = static_cast<uint16_t>(e.hour * 60 + e.minute);
        for (uint8_t dayOffset = 0; dayOffset <= 7; ++dayOffset) {
            const uint8_t weekday = static_cast<uint8_t>((today + dayOffset) % 7);
            if ((e.daysMask & (1U << weekday)) == 0) continue;
            const int16_t timeDelta = static_cast<int16_t>(eventMinute) - nowMinute;
            if (dayOffset == 0 && timeDelta < 0) continue;
            if (dayOffset == 0 && timeDelta == 0 && _lastMinute[i] == now.epoch / 60) continue;
            const uint16_t delta = static_cast<uint16_t>(
                static_cast<uint16_t>(dayOffset) * 1440 + (timeDelta > 0 ? timeDelta : 0));
            if (!found || delta < best) {
                found = true;
                best = delta;
                next = e;
                slot = i + 1;
            }
            break;
        }
    }
    if (found) minutesUntil = best;
    return found;
}

void ScheduleManager::update() {
    if (_rtc == nullptr || _ir == nullptr) return;
    const RtcManager::DateTime now = _rtc->now();
    if (!now.valid) return;
    const uint32_t epochMinute = now.epoch / 60;
    const uint8_t weekday = weekdayMondayZero(now.epoch);
    for (uint8_t i = 0; i < Config::SCHEDULE_MAX; ++i) {
        const Entry& e = _entries[i];
        if (!e.used || !e.enabled || e.hour != now.hour || e.minute != now.minute ||
            (e.daysMask & (1U << weekday)) == 0 || _lastMinute[i] == epochMinute) continue;
        // Persist the minute before sending: no duplicate IR transmission after a reboot.
        _lastMinute[i] = epochMinute;
        persist(i + 1);
        const bool ok = _ir->sendButton(e.buttonId);
        const IRButton* button = findButtonById(e.buttonId);
        Serial.printf("[SCHED] %02u:%02u slot=%u dias=0x%02X tecla=%u (%s) -> %s\n",
                      static_cast<unsigned>(e.hour), static_cast<unsigned>(e.minute),
                      static_cast<unsigned>(i + 1), static_cast<unsigned>(e.daysMask),
                      static_cast<unsigned>(e.buttonId),
                      button ? button->name : "?",
                      ok ? "OK" : "ERROR");
    }
}
