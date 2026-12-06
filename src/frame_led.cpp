#include "frame_led.h"

namespace {

void defaultAnalogWrite(uint8_t pin, int value) {
#ifdef ARDUINO
    analogWrite(pin, value);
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

FrameLed::FrameLed(const FrameLedConfig& config)
    : _config(config),
      _pwmResolutionBits(config.pwmResolutionBits == 0 ? 8 : (config.pwmResolutionBits > 16 ? 16 : config.pwmResolutionBits)),
      _analogWriter(defaultAnalogWrite),
      _pinModeFn(defaultPinMode) {}

void FrameLed::begin(uint32_t nowMs) {
    _mode = FrameLedMode::Off;
    _logicalBrightness = 0;
    _lastActivityMs = nowMs;
    _modeEnteredMs = nowMs;
    _resetPhasePending = false;
    _otaErrorActive = false;
    _otaErrorStartMs = 0;
    _blePairingActive = false;
    _blePairingStartMs = 0;
    _echelonOverrideActive = false;
    _echelonOverrideBrightness = 0;
    _hasWrittenPwm = false;

    if (hasPin() && _pinModeFn) {
        _pinModeFn(static_cast<uint8_t>(_config.pin), OUTPUT);
    }

    int offPwm = computeRawPwm(0);
    writeRawPwm(offPwm, true);
}

void FrameLed::setHardwareWriters(AnalogWriteFn analogWriter, PinModeFn pinModeFn) {
    _analogWriter = analogWriter ? analogWriter : defaultAnalogWrite;
    _pinModeFn = pinModeFn ? pinModeFn : defaultPinMode;
}

int FrameLed::getMaxRawPwm() const {
    return (1 << _pwmResolutionBits) - 1;
}

void FrameLed::notifyActivity(uint32_t nowMs) {
    _lastActivityMs = nowMs;
}

void FrameLed::triggerOtaError(uint32_t nowMs) {
    _lastActivityMs = nowMs;
    if (_config.otaErrorLatchMs > 0) {
        _otaErrorActive = true;
        _otaErrorStartMs = nowMs;
        if (_mode == FrameLedMode::OtaError) {
            _resetPhasePending = true;
        }
    }
}

void FrameLed::triggerBlePairing(uint32_t nowMs) {
    _lastActivityMs = nowMs;
    if (_config.blePairingLatchMs > 0) {
        _blePairingActive = true;
        _blePairingStartMs = nowMs;
        if (_mode == FrameLedMode::BlePairing) {
            _resetPhasePending = true;
        }
    }
}

bool FrameLed::mapEchelonPayload(const uint8_t* payload, size_t len, uint8_t& outBrightness) {
    if (payload == nullptr || len == 0) {
        return false;
    }

    bool anyNonZero = false;
    for (size_t i = 0; i < len; i++) {
        if (payload[i] != 0x00) {
            anyNonZero = true;
            break;
        }
    }
    if (!anyNonZero) {
        outBrightness = 0;
        return true;
    }

    if (len >= 3) {
        uint8_t peak = payload[0];
        if (payload[1] > peak) peak = payload[1];
        if (payload[2] > peak) peak = payload[2];
        outBrightness = (peak < kMinVisibleOverride) ? kMinVisibleOverride : peak;
        return true;
    }

    // 1-byte or 2-byte non-zero command payload -> full active brightness (scaled by maxBrightness)
    outBrightness = 255;
    return true;
}

void FrameLed::setEchelonOverride(const uint8_t* payload, size_t len, uint32_t nowMs) {
    uint8_t mapped = 0;
    if (!mapEchelonPayload(payload, len, mapped)) {
        return;
    }
    _echelonOverrideActive = true;
    _echelonOverrideBrightness = mapped;
    _lastActivityMs = nowMs;
}

void FrameLed::clearEchelonOverride() {
    _echelonOverrideActive = false;
    _echelonOverrideBrightness = 0;
}

void FrameLed::update(uint32_t nowMs, const FrameLedInputs& inputs) {
    if (inputs.activityDetected || inputs.otaState != FrameLedOtaState::Idle) {
        _lastActivityMs = nowMs;
    }

    if (_otaErrorActive && (nowMs - _otaErrorStartMs) >= _config.otaErrorLatchMs) {
        _otaErrorActive = false;
    }

    if (_blePairingActive && (nowMs - _blePairingStartMs) >= _config.blePairingLatchMs) {
        _blePairingActive = false;
    }

    FrameLedMode nextMode = FrameLedMode::BleAdvertising;
    if (_otaErrorActive) {
        nextMode = FrameLedMode::OtaError;
    } else if (inputs.otaState == FrameLedOtaState::Updating) {
        nextMode = FrameLedMode::OtaUpdating;
    } else if (inputs.otaState == FrameLedOtaState::Ready) {
        nextMode = FrameLedMode::OtaReady;
    } else if (inputs.otaState == FrameLedOtaState::ConnectingWifi) {
        nextMode = FrameLedMode::OtaConnecting;
    } else if (_blePairingActive) {
        nextMode = FrameLedMode::BlePairing;
    } else if (inputs.echelonConnected && _echelonOverrideActive) {
        nextMode = FrameLedMode::EchelonOverride;
    } else if (!inputs.activityDetected &&
               _config.standbyTimeoutMs > 0 &&
               (nowMs - _lastActivityMs) >= _config.standbyTimeoutMs) {
        nextMode = FrameLedMode::Standby;
    } else if (inputs.bleConnected) {
        nextMode = FrameLedMode::BleConnected;
    } else {
        nextMode = FrameLedMode::BleAdvertising;
    }

    if (nextMode != _mode || _resetPhasePending) {
        _mode = nextMode;
        _modeEnteredMs = nowMs;
        _resetPhasePending = false;
    }

    uint32_t elapsedMs = nowMs - _modeEnteredMs;
    _logicalBrightness = evaluatePatternBrightness(_mode, elapsedMs);
    int rawPwm = computeRawPwm(_logicalBrightness);
    writeRawPwm(rawPwm, false);
}

uint8_t FrameLed::evaluatePatternBrightness(FrameLedMode mode, uint32_t elapsedMs) const {
    switch (mode) {
        case FrameLedMode::OtaError: {
            // 1000 ms cycle: three 80 ms bright pulses (0..80, 160..240, 320..400), pause 400..1000
            uint32_t phase = elapsedMs % 1000U;
            bool on = (phase < 80U) ||
                      (phase >= 160U && phase < 240U) ||
                      (phase >= 320U && phase < 400U);
            return on ? 255 : 0;
        }
        case FrameLedMode::OtaUpdating: {
            // 4 Hz rapid blink: 125 ms on / 125 ms off
            uint32_t phase = elapsedMs % 250U;
            return (phase < 125U) ? 255 : 0;
        }
        case FrameLedMode::OtaReady: {
            // 1500 ms double-blink heartbeat: 0..120 on, 120..240 off, 240..360 on, 360..1500 off
            uint32_t phase = elapsedMs % 1500U;
            bool on = (phase < 120U) || (phase >= 240U && phase < 360U);
            return on ? 255 : 0;
        }
        case FrameLedMode::OtaConnecting: {
            // 2 Hz medium blink: 250 ms on / 250 ms off
            uint32_t phase = elapsedMs % 500U;
            return (phase < 250U) ? 255 : 0;
        }
        case FrameLedMode::BlePairing: {
            // 5 Hz quick confirmation burst: 100 ms on / 100 ms off
            uint32_t phase = elapsedMs % 200U;
            return (phase < 100U) ? 255 : 0;
        }
        case FrameLedMode::EchelonOverride:
            return _echelonOverrideBrightness;
        case FrameLedMode::BleConnected:
            return 255;
        case FrameLedMode::BleAdvertising: {
            // 2000 ms slow single blink: 500 ms on / 1500 ms off
            uint32_t phase = elapsedMs % 2000U;
            return (phase < 500U) ? 255 : 0;
        }
        case FrameLedMode::Standby: {
            if (_config.standbyPeakBrightness == 0) {
                return 0;
            }
            // 4000 ms smooth triangle breathing wave: 0 -> peak -> 0
            uint32_t phase = elapsedMs % 4000U;
            uint32_t ramp = (phase < 2000U) ? phase : (4000U - phase);
            uint32_t level = (ramp * static_cast<uint32_t>(_config.standbyPeakBrightness) + 1000U) / 2000U;
            if (level > _config.standbyPeakBrightness) {
                level = _config.standbyPeakBrightness;
            }
            return static_cast<uint8_t>(level);
        }
        case FrameLedMode::Off:
        default:
            return 0;
    }
}

int FrameLed::computeRawPwm(uint8_t logicalBrightness) const {
    uint32_t scaledLogical =
        (static_cast<uint32_t>(logicalBrightness) * static_cast<uint32_t>(_config.maxBrightness) + 127U) / 255U;
    uint32_t maxRaw = static_cast<uint32_t>(getMaxRawPwm());
    uint32_t scaledPwm = (scaledLogical * maxRaw + 127U) / 255U;
    if (scaledPwm > maxRaw) {
        scaledPwm = maxRaw;
    }
    return _config.activeHigh ? static_cast<int>(scaledPwm) : static_cast<int>(maxRaw - scaledPwm);
}

void FrameLed::writeRawPwm(int rawPwm, bool forceWrite) {
    if (!hasPin()) {
        _lastWrittenRawPwm = rawPwm;
        _hasWrittenPwm = true;
        return;
    }
    if (!forceWrite && _hasWrittenPwm && rawPwm == _lastWrittenRawPwm) {
        return;
    }
    _lastWrittenRawPwm = rawPwm;
    _hasWrittenPwm = true;
    if (_analogWriter) {
        _analogWriter(static_cast<uint8_t>(_config.pin), rawPwm);
    }
}
