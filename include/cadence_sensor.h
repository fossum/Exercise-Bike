#pragma once
#ifdef ARDUINO
#include <Arduino.h>
#else
#include <stdint.h>
#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif
#endif

class CadenceSensor {
public:
    static constexpr uint16_t kMaxRpm = 250;
    static constexpr uint32_t kDefaultDebounceMs = 240; // 60000 / 250 RPM = 240 ms minimum period
    static constexpr uint32_t kDefaultStopTimeoutMs = 3000;

    struct Snapshot {
        uint16_t rpm = 0;
        uint32_t revolutions = 0;
        uint32_t lastPulseMs = 0;
        bool hasPulse = false;
    };

    using MillisReader = uint32_t (*)();

    /**
     * @param pin             GPIO pin for active-low reed switch input (INPUT_PULLUP)
     * @param debounceMs      Minimum ms between valid crank pulses (default 240ms => max 250 RPM)
     * @param stopTimeoutMs   Time without a pulse before RPM resets to 0 (default 3000ms)
     */
    explicit CadenceSensor(uint8_t pin,
                           uint32_t debounceMs = kDefaultDebounceMs,
                           uint32_t stopTimeoutMs = kDefaultStopTimeoutMs);

    void begin();

    // Optional clock hook for deterministic unit testing of no-arg getRpm() / getSnapshot()
    void setMillisReader(MillisReader reader);

    // Record a reed-switch pulse at a given timestamp in milliseconds (used by unit tests and task code)
    void recordPulseMs(uint32_t nowMs);

    // Atomic snapshot of both RPM and cumulative revolutions
    Snapshot getSnapshot(uint32_t nowMs) const;
    Snapshot getSnapshot() const;

    // Current crank cadence in RPM (returns 0 once stopTimeoutMs elapses without a pulse)
    uint16_t getRpm(uint32_t nowMs) const;
    uint16_t getRpm() const;

    // Cumulative crank revolutions since boot (or last reset)
    uint32_t getRevolutions() const;
    void resetRevolutions();

private:
    uint8_t _pin;
    uint32_t _debounceMs;
    uint32_t _stopTimeoutMs;
    MillisReader _millisReader = nullptr;

    volatile uint32_t _revolutions = 0;
    volatile uint32_t _lastPulseMs = 0;
    mutable volatile uint16_t _instantRpm = 0;
    mutable volatile bool _hasPulse = false;

#ifdef ARDUINO
    mutable portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
#endif

    void recordPulseUnlocked(uint32_t nowMs);
    Snapshot snapshotUnlocked(uint32_t nowMs) const;
    static void isrRouter(void* arg);
};
