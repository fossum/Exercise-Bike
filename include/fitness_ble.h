#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

#include "cadence_sensor.h"

class BleServerManager;

namespace FitnessProtocol {

constexpr int kMinResistance = 1;
constexpr int kMaxResistance = 32;
constexpr uint16_t kDefaultMaxPowerW = 1000;

// FTMS Control Point (0x2AD9) Request Op Codes
constexpr uint8_t kOpRequestControl = 0x00;
constexpr uint8_t kOpReset = 0x01;
constexpr uint8_t kOpSetTargetResistance = 0x04;
constexpr uint8_t kOpSetTargetPower = 0x05;
constexpr uint8_t kOpStartOrResume = 0x07;
constexpr uint8_t kOpStopOrPause = 0x08;
constexpr uint8_t kOpSetIndoorBikeSim = 0x11;
constexpr uint8_t kOpResponseCode = 0x80;

// FTMS Control Point Result Codes
constexpr uint8_t kResSuccess = 0x01;
constexpr uint8_t kResOpCodeNotSupported = 0x02;
constexpr uint8_t kResInvalidParameter = 0x03;
constexpr uint8_t kResOperationFailed = 0x04;
constexpr uint8_t kResControlNotPermitted = 0x05;

// FTMS Status (0x2ADA) Op Codes
constexpr uint8_t kStatusReset = 0x01;
constexpr uint8_t kStatusStoppedOrPaused = 0x02;
constexpr uint8_t kStatusStartedOrResumed = 0x04;
constexpr uint8_t kStatusTargetResistanceChanged = 0x07;
constexpr uint8_t kStatusTargetPowerChanged = 0x08;
constexpr uint8_t kStatusSimParamsChanged = 0x12;

// Sensor Location (0x2A5D)
constexpr uint8_t kSensorLocationLeftCrank = 0x05;

constexpr size_t kMaxControlFrameLen = 32;
constexpr size_t kControlQueueCapacity = 16;

int clampResistance(int level);
uint16_t msToCrankEventTime1024(uint32_t ms);

// FTMS (0x1826) encoders
size_t buildFtmsFeature(uint8_t out[8]);
size_t buildSupportedResistanceRange(uint8_t out[6]);
size_t buildSupportedPowerRange(uint16_t maxPowerW, uint8_t out[6]);
size_t buildIndoorBikeData(uint16_t speedCentiKmh,
                           uint16_t cadenceRpm,
                           int16_t resistanceLevel,
                           int16_t powerW,
                           uint8_t out[10]);
size_t buildControlPointResponse(uint8_t reqOpcode, uint8_t resultCode, uint8_t out[3]);
size_t buildFtmsStatusSimple(uint8_t statusCode, uint8_t out[1]);
size_t buildFtmsStatusTargetResistance(int16_t resistanceTenths, uint8_t out[3]);
size_t buildFtmsStatusTargetPower(int16_t targetPowerW, uint8_t out[3]);

// CPS (0x1818) encoders
size_t buildCpsFeature(uint8_t out[4]);
size_t buildCpsMeasurement(int16_t powerW,
                           uint32_t cumulativeCrankRevs,
                           uint32_t lastPulseMs,
                           uint8_t out[8]);

// CSC (0x1816) encoders
size_t buildCscFeature(uint8_t out[2]);
size_t buildCscMeasurement(uint32_t cumulativeCrankRevs,
                           uint32_t lastPulseMs,
                           uint8_t out[5]);

// Shared Sensor Location (0x2A5D) encoder
size_t buildSensorLocation(uint8_t out[1]);

} // namespace FitnessProtocol

struct PowerCurveConfig {
    float c0 = 0.45f;               // Base watts per RPM at resistance level 1
    float c1 = 1.80f;               // Linear resistance watts per RPM
    float c2 = 1.90f;               // Quadratic resistance watts per RPM
    float c3 = 0.012f;              // Eddy-current RPM^2 * normalized-resistance term
    uint16_t maxPowerW = FitnessProtocol::kDefaultMaxPowerW;
    float speedCoeff = 5.2f;        // Virtual speed (km/h) = speedCoeff * cbrt(powerW)
    float simMinGradePercent = -5.0f;
    float simMaxGradePercent = 15.0f;
    float simWindSensitivity = 0.15f; // Resistance levels per m/s headwind
    uint16_t ergHysteresisW = 8;      // Minimum wattage-error improvement to step motor in ERG
};

class FitnessEstimator {
public:
    explicit FitnessEstimator(const PowerCurveConfig& config = PowerCurveConfig{});

    const PowerCurveConfig& getConfig() const { return _config; }
    void setConfig(const PowerCurveConfig& config) { _config = config; }

    // Monotonic power estimate (W); returns 0 when cadenceRpm == 0
    uint16_t estimatePowerW(int resistanceLevel, uint16_t cadenceRpm) const;

    // Virtual speed in 0.01 km/h (FTMS unit); returns 0 when cadenceRpm == 0 or powerW == 0
    uint16_t estimateSpeedCentiKmh(uint16_t powerW, uint16_t cadenceRpm) const;

    // Exact 32-level ERG inverse solver with hysteresis; holds currentLevel when cadenceRpm == 0
    int solveErgLevel(uint16_t targetPowerW, uint16_t cadenceRpm, int currentLevel) const;

    // Maps FTMS Indoor Bike Simulation (0x11) parameters to resistance level 1..32
    int mapSimulationToLevel(int16_t windSpeedMmPerSec,
                             int16_t gradeCentiPercent,
                             uint8_t crrTenThousandth,
                             uint8_t cwCentiKgPerM) const;

private:
    PowerCurveConfig _config;
};

class FitnessControlQueue {
public:
    struct Command {
        uint8_t data[FitnessProtocol::kMaxControlFrameLen] = {};
        size_t len = 0;
        uint16_t connId = 0;
    };

    bool push(const uint8_t* data, size_t len, uint16_t connId);
    bool pop(Command& out);
    void clear();

    size_t size() const { return _count; }
    uint32_t takeDroppedCount();

private:
    Command _slots[FitnessProtocol::kControlQueueCapacity];
    size_t _head = 0;
    size_t _tail = 0;
    size_t _count = 0;
    uint32_t _droppedCount = 0;
};

class FitnessSession {
public:
    enum class ControlMode {
        ManualLevel,
        ErgPower,
        Simulation
    };

    struct Subscriptions {
        bool indoorBikeData = false;
        bool ftmsStatus = false;
        bool ftmsControlPoint = false;
        bool cpsMeasurement = false;
        bool cscMeasurement = false;
    };

    using SendFn = std::function<void(const uint8_t* data, size_t len)>;
    using ResistanceCallback = std::function<void(int newLevel)>;
    using LogFn = std::function<void(const char* message)>;

    struct Transports {
        SendFn indicateControlPoint = nullptr;
        SendFn notifyFtmsStatus = nullptr;
        SendFn notifyIndoorBikeData = nullptr;
        SendFn notifyCpsMeasurement = nullptr;
        SendFn notifyCscMeasurement = nullptr;
        LogFn logLine = nullptr;
    };

    explicit FitnessSession(const PowerCurveConfig& config = PowerCurveConfig{});

    void setTransports(const Transports& transports);
    void onTargetResistanceChanged(ResistanceCallback cb) { _resCallback = cb; }

    void reset();
    void onClientDisconnect(uint16_t connId, uint16_t remainingClients);

    // Exits ERG/Simulation mode when an external source (Echelon, manual serial, OTA) overrides resistance
    void onExternalResistanceOverride();

    // Updates virtual gear offset in Simulation mode; cancels ERG mode when in ERG
    void onPhysicalResistanceChanged(int newLevel);

    void handleControlPointWrite(const uint8_t* data,
                                 size_t len,
                                 uint16_t connId,
                                 uint32_t nowMs,
                                 int currentResistance,
                                 uint16_t currentCadenceRpm);

    void tick(uint32_t nowMs,
              const Subscriptions& subs,
              int currentResistance,
              uint16_t currentCadenceRpm,
              uint32_t totalRevolutions,
              uint32_t lastPulseMs);

    bool hasControl() const { return _hasControl; }
    int32_t getControlOwnerConnId() const { return _controlOwnerConnId; }
    ControlMode getControlMode() const { return _controlMode; }
    uint16_t getErgTargetPowerW() const { return _ergTargetPowerW; }
    int getSimLevelOffset() const { return _simLevelOffset; }
    const FitnessEstimator& getEstimator() const { return _estimator; }

private:
    FitnessEstimator _estimator;
    Transports _transports;
    ResistanceCallback _resCallback = nullptr;

    bool _hasControl = false;
    int32_t _controlOwnerConnId = -1;
    ControlMode _controlMode = ControlMode::ManualLevel;
    uint16_t _ergTargetPowerW = 0;
    int _lastSimLevel = -1;
    int _lastBaseSimLevel = -1;
    int _simLevelOffset = 0;

    bool _telemetrySeeded = false;
    uint32_t _lastTelemetryMs = 0;
    uint32_t _lastErgUpdateMs = 0;

    void sendControlResponse(uint8_t reqOpcode, uint8_t resultCode) const;
    void sendFtmsStatus(const uint8_t* data, size_t len) const;
    void emitLog(const char* line) const;
};

class FitnessBLE {
public:
    using ResistanceCallback = FitnessSession::ResistanceCallback;

    explicit FitnessBLE(const PowerCurveConfig& config = PowerCurveConfig{});
    ~FitnessBLE();

    FitnessBLE(const FitnessBLE&) = delete;
    FitnessBLE& operator=(const FitnessBLE&) = delete;

    // Registers FTMS (0x1826), CPS (0x1818), and CSC (0x1816) services on the shared BleServerManager
    void begin(BleServerManager& serverManager);

    // Drains queued FTMS Control Point commands and streams 1 Hz telemetry to subscribed clients
    void update(int currentResistance, const CadenceSensor::Snapshot& cadenceSnap);

    // Cancels active FTMS ERG/Simulation mode when manual/Echelon resistance override occurs
    void onExternalResistanceOverride();

    // Updates virtual gear offset in Simulation mode; cancels ERG mode when in ERG
    void onPhysicalResistanceChanged(int newLevel);

    void onTargetResistanceChanged(ResistanceCallback cb);

    bool isConnected() const;

private:
    FitnessSession _session;
    struct Impl;
    Impl* _impl = nullptr;
};
