#include "wake_buzzer.h"

namespace {
void defaultTone(uint8_t pin, unsigned int freqHz) {
#ifdef ARDUINO
    tone(pin, freqHz);
#else
    (void)pin;
    (void)freqHz;
#endif
}

void defaultNoTone(uint8_t pin) {
#ifdef ARDUINO
    noTone(pin);
#else
    (void)pin;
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

void defaultDigitalWrite(uint8_t pin, uint8_t value) {
#ifdef ARDUINO
    digitalWrite(pin, value);
#else
    (void)pin;
    (void)value;
#endif
}
} // namespace

WakeBuzzer::WakeBuzzer(const WakeBuzzerConfig& config)
    : _config(config),
      _toneFn(defaultTone),
      _noToneFn(defaultNoTone),
      _pinModeFn(defaultPinMode),
      _digitalWriter(defaultDigitalWrite) {}

void WakeBuzzer::setHardwareWriters(ToneFn toneFn,
                                    NoToneFn noToneFn,
                                    PinModeFn pinModeFn,
                                    DigitalWriteFn digitalWriter) {
    _toneFn = toneFn ? toneFn : defaultTone;
    _noToneFn = noToneFn ? noToneFn : defaultNoTone;
    _pinModeFn = pinModeFn ? pinModeFn : defaultPinMode;
    _digitalWriter = digitalWriter ? digitalWriter : defaultDigitalWrite;
}

void WakeBuzzer::begin(uint32_t nowMs, bool playStartupChime) {
    _stage = Stage::Idle;
    _currentFreqHz = 0;
    if (!hasPin()) {
        return;
    }

    _pinModeFn(static_cast<uint8_t>(_config.pin), OUTPUT);
    _digitalWriter(static_cast<uint8_t>(_config.pin), LOW);

    if (playStartupChime) {
        startChime(nowMs);
    }
}

void WakeBuzzer::triggerWake(uint32_t nowMs) {
    if (!hasPin()) {
        return;
    }
    startChime(nowMs);
}

void WakeBuzzer::startChime(uint32_t nowMs) {
    if (_config.note1FreqHz > 0 && _config.note1DurationMs > 0) {
        _stage = Stage::Note1;
        _stageStartMs = nowMs;
        emitTone(_config.note1FreqHz);
    } else if (_config.note2FreqHz > 0 && _config.note2DurationMs > 0) {
        _stage = Stage::Note2;
        _stageStartMs = nowMs;
        emitTone(_config.note2FreqHz);
    } else {
        stopTone();
    }
}

void WakeBuzzer::update(uint32_t nowMs) {
    if (!hasPin() || _stage == Stage::Idle) {
        return;
    }

    uint32_t elapsed = nowMs - _stageStartMs; // wraparound-safe unsigned subtraction
    if (_stage == Stage::Note1) {
        if (elapsed >= _config.note1DurationMs) {
            if (_config.note2FreqHz > 0 && _config.note2DurationMs > 0) {
                _stage = Stage::Note2;
                _stageStartMs = nowMs;
                emitTone(_config.note2FreqHz);
            } else {
                stopTone();
            }
        }
    } else if (_stage == Stage::Note2) {
        if (elapsed >= _config.note2DurationMs) {
            stopTone();
        }
    }
}

void WakeBuzzer::emitTone(uint16_t freqHz) {
    _currentFreqHz = freqHz;
    _toneFn(static_cast<uint8_t>(_config.pin), freqHz);
}

void WakeBuzzer::stopTone() {
    _stage = Stage::Idle;
    _currentFreqHz = 0;
    _noToneFn(static_cast<uint8_t>(_config.pin));
    _digitalWriter(static_cast<uint8_t>(_config.pin), LOW);
}
