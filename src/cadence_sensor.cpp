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

void CadenceSensor::setMillisReader(MillisReader reader) {
    _millisReader = reader;
}

void IRAM_ATTR CadenceSensor::isrRouter(void* arg) {
#ifdef ARDUINO
    auto* self = static_cast<CadenceSensor*>(arg);
    uint32_t nowMs = millis();
    portENTER_CRITICAL_ISR(&self->_mux);
    self->recordPulseUnlocked(nowMs);
    portEXIT_CRITICAL_ISR(&self->_mux);
#else
    (void)arg;
#endif
}

void IRAM_ATTR CadenceSensor::recordPulseUnlocked(uint32_t nowMs) {
    if (!_hasPulse) {
        _hasPulse = true;
        _lastPulseMs = nowMs;
        _instantRpm = 0;
        _revolutions = _revolutions + 1;
        return;
    }

    uint32_t dtMs = nowMs - _lastPulseMs;
    if (dtMs == 0 || dtMs < _debounceMs) {
        return; // Ignore zero-delta / reed-switch contact & release bounce
    }

    _lastPulseMs = nowMs;
    _revolutions = _revolutions + 1;

    if (dtMs <= _stopTimeoutMs) {
        uint32_t rpm = (60000U + (dtMs / 2U)) / dtMs;
        if (rpm > kMaxRpm) {
            rpm = kMaxRpm;
        }
        _instantRpm = static_cast<uint16_t>(rpm);
    } else {
        _instantRpm = 0;
    }
}

void CadenceSensor::recordPulseMs(uint32_t nowMs) {
#ifdef ARDUINO
    portENTER_CRITICAL(&_mux);
    recordPulseUnlocked(nowMs);
    portEXIT_CRITICAL(&_mux);
#else
    recordPulseUnlocked(nowMs);
#endif
}

CadenceSensor::Snapshot CadenceSensor::snapshotUnlocked(uint32_t nowMs) const {
    uint32_t revs = _revolutions;
    uint32_t lastMs = _lastPulseMs;
    if (!_hasPulse) {
        return {0, revs, lastMs, false};
    }

    // Guard against small backward skew if an ISR recorded a pulse across a 1ms tick
    // just after a caller sampled an explicit nowMs outside the spinlock.
    uint32_t backwardSkew = lastMs - nowMs;
    if (backwardSkew > 0 && backwardSkew < 1000U) {
        return {_instantRpm, revs, lastMs, true};
    }

    uint32_t elapsedMs = nowMs - lastMs;
    if (elapsedMs > _stopTimeoutMs) {
        // Latch stopped state so 32-bit millis() wraparound (~49.7 days later)
        // never replays stale RPM or treats a lone pulse as a two-pulse interval.
        // Preserve _lastPulseMs so downstream BLE CSC/CPS clients observe a stable
        // Last Crank Event Time while stationary.
        _hasPulse = false;
        _instantRpm = 0;
        return {0, revs, lastMs, false};
    }

    return {_instantRpm, revs, lastMs, true};
}

CadenceSensor::Snapshot CadenceSensor::getSnapshot(uint32_t nowMs) const {
#ifdef ARDUINO
    portENTER_CRITICAL(&_mux);
    Snapshot snap = snapshotUnlocked(nowMs);
    portEXIT_CRITICAL(&_mux);
    return snap;
#else
    return snapshotUnlocked(nowMs);
#endif
}

CadenceSensor::Snapshot CadenceSensor::getSnapshot() const {
    if (_millisReader != nullptr) {
        return getSnapshot(_millisReader());
    }
#ifdef ARDUINO
    // Sample millis() inside the critical section so ISR preemption cannot advance
    // _lastPulseMs ahead of nowMs.
    portENTER_CRITICAL(&_mux);
    uint32_t nowMs = millis();
    Snapshot snap = snapshotUnlocked(nowMs);
    portEXIT_CRITICAL(&_mux);
    return snap;
#else
    return snapshotUnlocked(_lastPulseMs);
#endif
}

uint16_t CadenceSensor::getRpm(uint32_t nowMs) const {
    return getSnapshot(nowMs).rpm;
}

uint16_t CadenceSensor::getRpm() const {
    return getSnapshot().rpm;
}

uint32_t CadenceSensor::getRevolutions() const {
#ifdef ARDUINO
    portENTER_CRITICAL(&_mux);
    uint32_t revs = _revolutions;
    portEXIT_CRITICAL(&_mux);
    return revs;
#else
    return _revolutions;
#endif
}

void CadenceSensor::resetRevolutions() {
#ifdef ARDUINO
    portENTER_CRITICAL(&_mux);
    _revolutions = 0;
    portEXIT_CRITICAL(&_mux);
#else
    _revolutions = 0;
#endif
}
