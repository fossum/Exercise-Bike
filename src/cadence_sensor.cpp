#include "cadence_sensor.h"

CadenceSensor::CadenceSensor(uint8_t pin, uint32_t debounceMs, uint32_t stopTimeoutMs)
    : _pin(pin),
      _debounceMs(debounceMs),
      _stopTimeoutMs(stopTimeoutMs) {}

void CadenceSensor::begin() {
#ifdef ARDUINO
    pinMode(_pin, INPUT_PULLUP);
    attachInterruptArg(digitalPinToInterrupt(_pin), isrRouter, this, FALLING);
#endif
}

void IRAM_ATTR CadenceSensor::isrRouter(void* arg) {
#ifdef ARDUINO
    static_cast<CadenceSensor*>(arg)->recordPulseMs(millis());
#else
    (void)arg;
#endif
}

void IRAM_ATTR CadenceSensor::recordPulseMs(uint32_t nowMs) {
    if (!_hasPulse) {
        _hasPulse = true;
        _lastPulseMs = nowMs;
        _revolutions = _revolutions + 1;
        return;
    }

    uint32_t dtMs = nowMs - _lastPulseMs;
    if (dtMs < _debounceMs) {
        return; // Ignore reed-switch contact bounce
    }

    _lastPulseMs = nowMs;
    _revolutions = _revolutions + 1;

    if (dtMs <= _stopTimeoutMs && dtMs > 0) {
        uint32_t rpm = (60000U + (dtMs / 2U)) / dtMs;
        if (rpm > 250U) {
            rpm = 250U;
        }
        _instantRpm = static_cast<uint16_t>(rpm);
    } else {
        _instantRpm = 0;
    }
}

uint16_t CadenceSensor::getRpm(uint32_t nowMs) const {
#ifdef ARDUINO
    noInterrupts();
#endif
    bool hasPulse = _hasPulse;
    uint32_t lastMs = _lastPulseMs;
    uint16_t rpm = _instantRpm;
#ifdef ARDUINO
    interrupts();
#endif

    if (!hasPulse || (nowMs - lastMs) > _stopTimeoutMs) {
        return 0;
    }
    return rpm;
}

uint16_t CadenceSensor::getRpm() const {
#ifdef ARDUINO
    return getRpm(millis());
#else
    return getRpm(_lastPulseMs);
#endif
}

uint32_t CadenceSensor::getRevolutions() const {
#ifdef ARDUINO
    noInterrupts();
#endif
    uint32_t revs = _revolutions;
#ifdef ARDUINO
    interrupts();
#endif
    return revs;
}

void CadenceSensor::resetRevolutions() {
#ifdef ARDUINO
    noInterrupts();
#endif
    _revolutions = 0;
#ifdef ARDUINO
    interrupts();
#endif
}
