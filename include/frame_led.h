#pragma once

#ifdef ARDUINO
#include <Arduino.h>
#else
#include <cstddef>
#include <cstdint>
#ifndef OUTPUT
#define OUTPUT 0x02
#endif
#endif

#include <cstddef>
#include <cstdint>

enum class FrameLedOtaState {
    Idle = 0,
    ConnectingWifi,
    Ready,
    Updating
};

enum class FrameLedMode {
    Off = 0,
    OtaError,
    OtaUpdating,
    OtaReady,
    OtaConnecting,
    BlePairing,
    EchelonOverride,
    BleConnected,
    BleAdvertising,
    Standby
};

struct FrameLedConfig {
    int pin = -1;
    bool activeHigh = true;
    uint8_t pwmResolutionBits = 8;
    uint8_t maxBrightness = 200;
    uint8_t standbyPeakBrightness = 32;
    uint32_t standbyTimeoutMs = 60000;
    uint32_t otaErrorLatchMs = 5000;
    uint32_t blePairingLatchMs = 1200;
};

struct FrameLedInputs {
    FrameLedOtaState otaState = FrameLedOtaState::Idle;
    bool bleConnected = false;
    bool echelonConnected = false;
    bool activityDetected = false;
};

class FrameLed {
public:
    using AnalogWriteFn = void (*)(uint8_t pin, int value);
    using PinModeFn = void (*)(uint8_t pin, uint8_t mode);

    static constexpr int kNoPin = -1;
    static constexpr uint8_t kMinVisibleOverride = 32;

    explicit FrameLed(const FrameLedConfig& config = FrameLedConfig{});

    void begin(uint32_t nowMs = 0);
    void update(uint32_t nowMs, const FrameLedInputs& inputs);

    void notifyActivity(uint32_t nowMs);
    void triggerOtaError(uint32_t nowMs);
    void triggerBlePairing(uint32_t nowMs);
    void setEchelonOverride(const uint8_t* payload, size_t len, uint32_t nowMs);
    void clearEchelonOverride();

    // Maps an Echelon 0x71 payload to logical brightness (0..255). Returns false if empty/null.
    static bool mapEchelonPayload(const uint8_t* payload, size_t len, uint8_t& outBrightness);

    void setHardwareWriters(AnalogWriteFn analogWriter, PinModeFn pinModeFn = nullptr);

    const FrameLedConfig& getConfig() const { return _config; }
    bool hasPin() const { return _config.pin >= 0; }
    int getPin() const { return _config.pin; }
    int getMaxRawPwm() const;

    FrameLedMode getMode() const { return _mode; }
    uint8_t getLogicalBrightness() const { return _logicalBrightness; }
    int getLastRawPwm() const { return _lastWrittenRawPwm; }
    bool isEchelonOverrideActive() const { return _echelonOverrideActive; }
    bool isOtaErrorActive() const { return _otaErrorActive; }
    bool isBlePairingActive() const { return _blePairingActive; }

private:
    uint8_t evaluatePatternBrightness(FrameLedMode mode, uint32_t elapsedMs) const;
    int computeRawPwm(uint8_t logicalBrightness) const;
    void writeRawPwm(int rawPwm, bool forceWrite);

    FrameLedConfig _config;
    uint8_t _pwmResolutionBits = 8;
    FrameLedMode _mode = FrameLedMode::Off;
    uint8_t _logicalBrightness = 0;

    uint32_t _lastActivityMs = 0;
    uint32_t _modeEnteredMs = 0;
    bool _resetPhasePending = false;

    bool _otaErrorActive = false;
    uint32_t _otaErrorStartMs = 0;

    bool _blePairingActive = false;
    uint32_t _blePairingStartMs = 0;

    bool _echelonOverrideActive = false;
    uint8_t _echelonOverrideBrightness = 0;

    bool _hasWrittenPwm = false;
    int _lastWrittenRawPwm = 0;

    AnalogWriteFn _analogWriter = nullptr;
    PinModeFn _pinModeFn = nullptr;
};
