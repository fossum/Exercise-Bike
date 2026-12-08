#include "screen_power.h"

namespace {

void defaultDigitalWrite(uint8_t pin, uint8_t value) {
#ifdef ARDUINO
    digitalWrite(pin, value);
#else
    (void)pin;
    (void)value;
#endif
}

void defaultPinMode(uint8_t pin, uint8_t mode) {
#ifdef ARDUINO
    pinMode(pin, mode);
#else
    (void)pin;
    (void)mode;
#endif
}

} // namespace

ScreenPower::ScreenPower(const ScreenPowerConfig& config)
    : _config(config),
      _digitalWriter(defaultDigitalWrite),
      _pinModeFn(defaultPinMode) {}

void ScreenPower::begin(uint32_t nowMs) {
    _poweredOn = true;
    _lastActivityMs = nowMs;
    _hasWrittenLevel = false;

    if (hasPin() && _pinModeFn) {
        _pinModeFn(static_cast<uint8_t>(_config.pin), OUTPUT);
    }

    writeLevel(computeLevel(_poweredOn), true);
}

void ScreenPower::setHardwareWriters(DigitalWriteFn digitalWriter, PinModeFn pinModeFn) {
    _digitalWriter = digitalWriter ? digitalWriter : defaultDigitalWrite;
    _pinModeFn = pinModeFn ? pinModeFn : defaultPinMode;
}

void ScreenPower::notifyActivity(uint32_t nowMs) {
    _lastActivityMs = nowMs;
    if (!_poweredOn) {
        _poweredOn = true;
        writeLevel(computeLevel(_poweredOn), false);
    }
}

void ScreenPower::update(uint32_t nowMs, const ScreenPowerInputs& inputs) {
    if (inputs.activityDetected || inputs.otaActive) {
        _lastActivityMs = nowMs;
        _poweredOn = true;
    } else if (_config.standbyTimeoutMs > 0 &&
               (nowMs - _lastActivityMs) >= _config.standbyTimeoutMs) {
        _poweredOn = false;
    }

    writeLevel(computeLevel(_poweredOn), false);
}

uint8_t ScreenPower::computeLevel(bool poweredOn) const {
    if (_config.activeHigh) {
        return poweredOn ? HIGH : LOW;
    }
    return poweredOn ? LOW : HIGH;
}

void ScreenPower::writeLevel(uint8_t level, bool forceWrite) {
    if (!hasPin()) {
        _lastWrittenLevel = level;
        _hasWrittenLevel = true;
        return;
    }
    if (!forceWrite && _hasWrittenLevel && level == _lastWrittenLevel) {
        return;
    }
    _lastWrittenLevel = level;
    _hasWrittenLevel = true;
    if (_digitalWriter) {
        _digitalWriter(static_cast<uint8_t>(_config.pin), level);
    }
}
