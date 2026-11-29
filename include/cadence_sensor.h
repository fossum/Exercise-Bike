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
    /**
     * @param pin             GPIO pin for active-low reed switch input (INPUT_PULLUP)
     * @param debounceMs      Minimum ms between valid crank pulses (150ms => max 400 RPM)
     * @param stopTimeoutMs   Time without a pulse before RPM resets to 0 (default 3000ms)
     */
    CadenceSensor(uint8_t pin, uint32_t debounceMs = 150, uint32_t stopTimeoutMs = 3000);

    void begin();

    // Record a reed-switch pulse at a given timestamp in milliseconds (used by ISR and unit tests)
    void recordPulseMs(uint32_t nowMs);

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

    volatile uint32_t _revolutions = 0;
    volatile uint32_t _lastPulseMs = 0;
    volatile uint16_t _instantRpm = 0;
    volatile bool _hasPulse = false;

    static void isrRouter(void* arg);
};
