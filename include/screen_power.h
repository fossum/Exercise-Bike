#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#else
#include <cstdint>
#ifndef OUTPUT
#define OUTPUT 0x02
#endif
#ifndef LOW
#define LOW 0x0
#endif
#ifndef HIGH
#define HIGH 0x1
#endif
#endif

#include <cstdint>

struct ScreenPowerConfig {
    int pin = -1;
    bool activeHigh = true;
    uint32_t standbyTimeoutMs = 600000; // 10 minutes default (0 = always on)
};

struct ScreenPowerInputs {
    bool activityDetected = false;
    bool otaActive = false;
};

class ScreenPower {
public:
    using DigitalWriteFn = void (*)(uint8_t pin, uint8_t value);
    using PinModeFn = void (*)(uint8_t pin, uint8_t mode);

    static constexpr int kNoPin = -1;

    explicit ScreenPower(const ScreenPowerConfig& config = ScreenPowerConfig{});

    void begin(uint32_t nowMs = 0);
    void update(uint32_t nowMs, const ScreenPowerInputs& inputs);
    void notifyActivity(uint32_t nowMs);

    void setHardwareWriters(DigitalWriteFn digitalWriter, PinModeFn pinModeFn = nullptr);

    const ScreenPowerConfig& getConfig() const { return _config; }
    bool hasPin() const { return _config.pin >= 0; }
    int getPin() const { return _config.pin; }
    bool isPoweredOn() const { return _poweredOn; }
    bool isStandby() const { return !_poweredOn; }
    uint8_t getLastWrittenLevel() const { return _lastWrittenLevel; }

private:
    uint8_t computeLevel(bool poweredOn) const;
    void writeLevel(uint8_t level, bool forceWrite);

    ScreenPowerConfig _config;
    bool _poweredOn = true;
    uint32_t _lastActivityMs = 0;

    bool _hasWrittenLevel = false;
    uint8_t _lastWrittenLevel = LOW;

    DigitalWriteFn _digitalWriter = nullptr;
    PinModeFn _pinModeFn = nullptr;
};
