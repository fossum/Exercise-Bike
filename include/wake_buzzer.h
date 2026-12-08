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
#endif

#include <cstdint>

struct WakeBuzzerConfig {
    int pin = -1;
    uint16_t note1FreqHz = 2000;
    uint16_t note1DurationMs = 70;
    uint16_t note2FreqHz = 2600;
    uint16_t note2DurationMs = 90;
};

class WakeBuzzer {
public:
    using ToneFn = void (*)(uint8_t pin, unsigned int freqHz);
    using NoToneFn = void (*)(uint8_t pin);
    using PinModeFn = void (*)(uint8_t pin, uint8_t mode);
    using DigitalWriteFn = void (*)(uint8_t pin, uint8_t value);

    static constexpr int kNoPin = -1;

    explicit WakeBuzzer(const WakeBuzzerConfig& config = WakeBuzzerConfig{});

    void begin(uint32_t nowMs = 0, bool playStartupChime = true);
    void triggerWake(uint32_t nowMs);
    void update(uint32_t nowMs);

    void setHardwareWriters(ToneFn toneFn,
                            NoToneFn noToneFn,
                            PinModeFn pinModeFn = nullptr,
                            DigitalWriteFn digitalWriter = nullptr);

    bool hasPin() const { return _config.pin >= 0; }
    int getPin() const { return _config.pin; }
    bool isPlaying() const { return _stage != Stage::Idle; }
    uint16_t getCurrentFreqHz() const { return _currentFreqHz; }

private:
    enum class Stage : uint8_t {
        Idle = 0,
        Note1,
        Note2,
    };

    void startChime(uint32_t nowMs);
    void emitTone(uint16_t freqHz);
    void stopTone();

    WakeBuzzerConfig _config;
    Stage _stage = Stage::Idle;
    uint32_t _stageStartMs = 0;
    uint16_t _currentFreqHz = 0;

    ToneFn _toneFn = nullptr;
    NoToneFn _noToneFn = nullptr;
    PinModeFn _pinModeFn = nullptr;
    DigitalWriteFn _digitalWriter = nullptr;
};
