#include "fitness_ble.h"
#include "ble_server_manager.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef ARDUINO
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#if defined(CONFIG_NIMBLE_ENABLED)
#include <host/ble_hs.h>
#else
#include <BLE2902.h>
#endif
#include "serial_log_menu.h"
#endif

namespace FitnessProtocol {

namespace {
inline void writeLE16(uint8_t* out, uint16_t v) {
    out[0] = static_cast<uint8_t>(v & 0xFFU);
    out[1] = static_cast<uint8_t>((v >> 8) & 0xFFU);
}

inline void writeLE32(uint8_t* out, uint32_t v) {
    out[0] = static_cast<uint8_t>(v & 0xFFU);
    out[1] = static_cast<uint8_t>((v >> 8) & 0xFFU);
    out[2] = static_cast<uint8_t>((v >> 16) & 0xFFU);
    out[3] = static_cast<uint8_t>((v >> 24) & 0xFFU);
}

inline int16_t readLE16Signed(const uint8_t* in) {
    uint16_t u = static_cast<uint16_t>(in[0]) | (static_cast<uint16_t>(in[1]) << 8);
    return static_cast<int16_t>(u);
}
} // namespace

int clampResistance(int level) {
    if (level < kMinResistance) return kMinResistance;
    if (level > kMaxResistance) return kMaxResistance;
    return level;
}

uint16_t msToCrankEventTime1024(uint32_t ms) {
    return static_cast<uint16_t>(((static_cast<uint64_t>(ms) * 1024ULL) / 1000ULL) & 0xFFFFULL);
}

size_t buildFtmsFeature(uint8_t out[8]) {
    // Machine Features: Cadence (bit 1) | Resistance Level (bit 7) | Power Measurement (bit 14)
    constexpr uint32_t kMachineFeatures = (1UL << 1) | (1UL << 7) | (1UL << 14); // 0x00004082
    // Target Setting Features: Resistance Target (bit 2) | Power Target (bit 3) | Indoor Bike Sim (bit 13)
    constexpr uint32_t kTargetFeatures = (1UL << 2) | (1UL << 3) | (1UL << 13); // 0x0000200C
    writeLE32(&out[0], kMachineFeatures);
    writeLE32(&out[4], kTargetFeatures);
    return 8;
}

size_t buildSupportedResistanceRange(uint8_t out[6]) {
    // FTMS 0x2AD6: sint16 Min (0.1), sint16 Max (0.1), uint16 Min Increment (0.1)
    writeLE16(&out[0], static_cast<uint16_t>(kMinResistance * 10)); // 10 => 1.0
    writeLE16(&out[2], static_cast<uint16_t>(kMaxResistance * 10)); // 320 => 32.0
    writeLE16(&out[4], 10U);                                        // 10 => 1.0 step
    return 6;
}

size_t buildSupportedPowerRange(uint16_t maxPowerW, uint8_t out[6]) {
    // FTMS 0x2AD8: sint16 Min (W), sint16 Max (W), uint16 Min Increment (W)
    int16_t clampedMax = (maxPowerW > 32767U) ? 32767 : static_cast<int16_t>(maxPowerW);
    writeLE16(&out[0], 0U);
    writeLE16(&out[2], static_cast<uint16_t>(clampedMax));
    writeLE16(&out[4], 1U);
    return 6;
}

size_t buildIndoorBikeData(uint16_t speedCentiKmh,
                           uint16_t cadenceRpm,
                           int16_t resistanceLevel,
                           int16_t powerW,
                           uint8_t out[10]) {
    // Flags: bit 0 = 0 (Instantaneous Speed present), bit 2 = Instantaneous Cadence,
    //        bit 5 = Resistance Level, bit 6 = Instantaneous Power => 0x0064
    constexpr uint16_t kFlags = (1U << 2) | (1U << 5) | (1U << 6);
    uint16_t cadenceHalfRpm = (cadenceRpm > 32767U) ? 65534U : static_cast<uint16_t>(cadenceRpm * 2U);
    int16_t clampedLevel = static_cast<int16_t>(clampResistance(resistanceLevel));

    writeLE16(&out[0], kFlags);
    writeLE16(&out[2], speedCentiKmh);
    writeLE16(&out[4], cadenceHalfRpm);
    writeLE16(&out[6], static_cast<uint16_t>(clampedLevel));
    writeLE16(&out[8], static_cast<uint16_t>(powerW));
    return 10;
}

size_t buildControlPointResponse(uint8_t reqOpcode, uint8_t resultCode, uint8_t out[3]) {
    out[0] = kOpResponseCode;
    out[1] = reqOpcode;
    out[2] = resultCode;
    return 3;
}

size_t buildFtmsStatusSimple(uint8_t statusCode, uint8_t out[1]) {
    out[0] = statusCode;
    return 1;
}

size_t buildFtmsStatusTargetResistance(int16_t resistanceTenths, uint8_t out[3]) {
    out[0] = kStatusTargetResistanceChanged;
    writeLE16(&out[1], static_cast<uint16_t>(resistanceTenths));
    return 3;
}

size_t buildFtmsStatusTargetPower(int16_t targetPowerW, uint8_t out[3]) {
    out[0] = kStatusTargetPowerChanged;
    writeLE16(&out[1], static_cast<uint16_t>(targetPowerW));
    return 3;
}

size_t buildCpsFeature(uint8_t out[4]) {
    // Bit 3: Crank Revolution Data Supported
    constexpr uint32_t kFeature = (1UL << 3); // 0x00000008
    writeLE32(&out[0], kFeature);
    return 4;
}

size_t buildCpsMeasurement(int16_t powerW,
                           uint32_t cumulativeCrankRevs,
                           uint32_t lastPulseMs,
                           uint8_t out[8]) {
    // Bit 5: Crank Revolution Data Present => 0x0020
    constexpr uint16_t kFlags = (1U << 5);
    writeLE16(&out[0], kFlags);
    writeLE16(&out[2], static_cast<uint16_t>(powerW));
    writeLE16(&out[4], static_cast<uint16_t>(cumulativeCrankRevs & 0xFFFFU));
    writeLE16(&out[6], msToCrankEventTime1024(lastPulseMs));
    return 8;
}

size_t buildCscFeature(uint8_t out[2]) {
    // Bit 1: Crank Revolution Data Supported => 0x0002
    constexpr uint16_t kFeature = (1U << 1);
    writeLE16(&out[0], kFeature);
    return 2;
}

size_t buildCscMeasurement(uint32_t cumulativeCrankRevs,
                           uint32_t lastPulseMs,
                           uint8_t out[5]) {
    // Bit 1: Crank Revolution Data Present => 0x02
    out[0] = 0x02;
    writeLE16(&out[1], static_cast<uint16_t>(cumulativeCrankRevs & 0xFFFFU));
    writeLE16(&out[3], msToCrankEventTime1024(lastPulseMs));
    return 5;
}

size_t buildSensorLocation(uint8_t out[1]) {
    out[0] = kSensorLocationLeftCrank;
    return 1;
}

} // namespace FitnessProtocol

// ============================================================================
// FitnessEstimator
// ============================================================================

FitnessEstimator::FitnessEstimator(const PowerCurveConfig& config)
    : _config(config) {}

uint16_t FitnessEstimator::estimatePowerW(int resistanceLevel, uint16_t cadenceRpm) const {
    if (cadenceRpm == 0U) {
        return 0U;
    }

    int level = FitnessProtocol::clampResistance(resistanceLevel);
    float r = static_cast<float>(level - FitnessProtocol::kMinResistance) /
              static_cast<float>(FitnessProtocol::kMaxResistance - FitnessProtocol::kMinResistance);
    float rpm = static_cast<float>(cadenceRpm);

    float watts = rpm * (_config.c0 + (_config.c1 * r) + (_config.c2 * r * r)) +
                  (_config.c3 * rpm * rpm * r);
    if (watts < 0.0f) {
        return 0U;
    }

    uint32_t rounded = static_cast<uint32_t>(std::lround(watts));
    if (rounded > _config.maxPowerW) {
        rounded = _config.maxPowerW;
    }
    return static_cast<uint16_t>(rounded);
}

uint16_t FitnessEstimator::estimateSpeedCentiKmh(uint16_t powerW, uint16_t cadenceRpm) const {
    if (cadenceRpm == 0U || powerW == 0U) {
        return 0U;
    }

    float speedKmh = _config.speedCoeff * std::cbrt(static_cast<float>(powerW));
    if (speedKmh < 0.0f) {
        speedKmh = 0.0f;
    } else if (speedKmh > 99.99f) {
        speedKmh = 99.99f;
    }
    return static_cast<uint16_t>(std::lround(speedKmh * 100.0f));
}

int FitnessEstimator::solveErgLevel(uint16_t targetPowerW, uint16_t cadenceRpm, int currentLevel) const {
    int clampedCurrent = FitnessProtocol::clampResistance(currentLevel);
    if (cadenceRpm == 0U) {
        return clampedCurrent;
    }

    uint16_t clampedTarget = (targetPowerW > _config.maxPowerW) ? _config.maxPowerW : targetPowerW;
    int bestLevel = clampedCurrent;
    uint16_t currentPower = estimatePowerW(clampedCurrent, cadenceRpm);
    int currentErr = std::abs(static_cast<int>(currentPower) - static_cast<int>(clampedTarget));
    int bestErr = currentErr;

    for (int lvl = FitnessProtocol::kMinResistance; lvl <= FitnessProtocol::kMaxResistance; lvl++) {
        uint16_t p = estimatePowerW(lvl, cadenceRpm);
        int err = std::abs(static_cast<int>(p) - static_cast<int>(clampedTarget));
        if (err < bestErr) {
            bestErr = err;
            bestLevel = lvl;
        }
    }

    if (bestLevel != clampedCurrent) {
        int improvement = currentErr - bestErr;
        if (improvement < static_cast<int>(_config.ergHysteresisW)) {
            return clampedCurrent;
        }
    }
    return bestLevel;
}

int FitnessEstimator::mapSimulationToLevel(int16_t windSpeedMmPerSec,
                                           int16_t gradeCentiPercent,
                                           uint8_t crrTenThousandth,
                                           uint8_t cwCentiKgPerM) const {
    (void)crrTenThousandth;
    (void)cwCentiKgPerM;

    float gradePct = static_cast<float>(gradeCentiPercent) * 0.01f;
    float span = _config.simMaxGradePercent - _config.simMinGradePercent;
    float t = 0.0f;
    if (span > 0.001f) {
        t = (gradePct - _config.simMinGradePercent) / span;
    }
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    float baseLevel = static_cast<float>(FitnessProtocol::kMinResistance) +
                      t * static_cast<float>(FitnessProtocol::kMaxResistance - FitnessProtocol::kMinResistance);

    float windMps = static_cast<float>(windSpeedMmPerSec) * 0.001f;
    float windOffset = windMps * _config.simWindSensitivity;
    if (windOffset < -3.0f) windOffset = -3.0f;
    if (windOffset > 3.0f) windOffset = 3.0f;

    int mapped = static_cast<int>(std::lround(baseLevel + windOffset));
    return FitnessProtocol::clampResistance(mapped);
}

// ============================================================================
// FitnessControlQueue
// ============================================================================

bool FitnessControlQueue::push(const uint8_t* data, size_t len, uint16_t connId) {
    if (data == nullptr || len == 0 || len > FitnessProtocol::kMaxControlFrameLen) {
        _droppedCount++;
        return false;
    }
    if (_count >= FitnessProtocol::kControlQueueCapacity) {
        _droppedCount++;
        return false;
    }

    Command& slot = _slots[_tail];
    std::memcpy(slot.data, data, len);
    slot.len = len;
    slot.connId = connId;
    _tail = (_tail + 1U) % FitnessProtocol::kControlQueueCapacity;
    _count++;
    return true;
}

bool FitnessControlQueue::pop(Command& out) {
    if (_count == 0) {
        return false;
    }
    out = _slots[_head];
    _head = (_head + 1U) % FitnessProtocol::kControlQueueCapacity;
    _count--;
    return true;
}

void FitnessControlQueue::clear() {
    _head = 0;
    _tail = 0;
    _count = 0;
}

uint32_t FitnessControlQueue::takeDroppedCount() {
    uint32_t dropped = _droppedCount;
    _droppedCount = 0;
    return dropped;
}

// ============================================================================
// FitnessSession
// ============================================================================

FitnessSession::FitnessSession(const PowerCurveConfig& config)
    : _estimator(config) {}

void FitnessSession::setTransports(const Transports& transports) {
    _transports = transports;
}

void FitnessSession::reset() {
    _hasControl = false;
    _controlOwnerConnId = -1;
    _controlMode = ControlMode::ManualLevel;
    _ergTargetPowerW = 0;
    _lastSimLevel = -1;
    _lastBaseSimLevel = -1;
    _simLevelOffset = 0;
    _telemetrySeeded = false;
    _lastTelemetryMs = 0;
    _lastErgUpdateMs = 0;
}

void FitnessSession::onClientDisconnect(uint16_t connId, uint16_t remainingClients) {
    bool isOwner = (_controlOwnerConnId >= 0 && static_cast<uint16_t>(_controlOwnerConnId) == connId);
    if (remainingClients == 0 || isOwner) {
        _hasControl = false;
        _controlOwnerConnId = -1;
        _controlMode = ControlMode::ManualLevel;
        _ergTargetPowerW = 0;
        _lastSimLevel = -1;
        _lastBaseSimLevel = -1;
        _simLevelOffset = 0;
    }
    if (remainingClients == 0) {
        _telemetrySeeded = false;
    }
}

void FitnessSession::onExternalResistanceOverride() {
    if (_controlMode != ControlMode::ManualLevel) {
        _controlMode = ControlMode::ManualLevel;
        _ergTargetPowerW = 0;
    }
    _lastSimLevel = -1;
    _lastBaseSimLevel = -1;
    _simLevelOffset = 0;
}

void FitnessSession::onPhysicalResistanceChanged(int newLevel) {
    if (_controlMode == ControlMode::Simulation &&
        _lastBaseSimLevel >= FitnessProtocol::kMinResistance) {
        int clamped = FitnessProtocol::clampResistance(newLevel);
        _simLevelOffset = clamped - _lastBaseSimLevel;
        _lastSimLevel = clamped;

        uint8_t status[3];
        size_t sLen = FitnessProtocol::buildFtmsStatusTargetResistance(
            static_cast<int16_t>(clamped * 10), status);
        sendFtmsStatus(status, sLen);

        char msg[96];
        std::snprintf(msg, sizeof(msg), "[FTMS] Virtual Shift (base=%d, gear=%+d) -> Level %d",
                      _lastBaseSimLevel, _simLevelOffset, clamped);
        emitLog(msg);
        return;
    }
    onExternalResistanceOverride();
}

void FitnessSession::sendControlResponse(uint8_t reqOpcode, uint8_t resultCode) const {
    if (!_transports.indicateControlPoint) {
        return;
    }
    uint8_t resp[3];
    size_t len = FitnessProtocol::buildControlPointResponse(reqOpcode, resultCode, resp);
    _transports.indicateControlPoint(resp, len);
}

void FitnessSession::sendFtmsStatus(const uint8_t* data, size_t len) const {
    if (_transports.notifyFtmsStatus) {
        _transports.notifyFtmsStatus(data, len);
    }
}

void FitnessSession::emitLog(const char* line) const {
    if (_transports.logLine && line != nullptr) {
        _transports.logLine(line);
    }
}

void FitnessSession::handleControlPointWrite(const uint8_t* data,
                                             size_t len,
                                             uint16_t connId,
                                             uint32_t nowMs,
                                             int currentResistance,
                                             uint16_t currentCadenceRpm) {
    if (data == nullptr || len == 0) {
        return;
    }

    uint8_t opcode = data[0];

    if (opcode == FitnessProtocol::kOpRequestControl) {
        if (len != 1U) {
            sendControlResponse(opcode, FitnessProtocol::kResInvalidParameter);
            return;
        }
        _hasControl = true;
        _controlOwnerConnId = static_cast<int32_t>(connId);
        sendControlResponse(opcode, FitnessProtocol::kResSuccess);
        emitLog("[FTMS] Control granted");
        return;
    }

    // All mutating opcodes require Request Control (0x00) first
    auto requireControl = [&]() -> bool {
        if (!_hasControl) {
            sendControlResponse(opcode, FitnessProtocol::kResControlNotPermitted);
            return false;
        }
        return true;
    };

    switch (opcode) {
        case FitnessProtocol::kOpReset: {
            if (!requireControl()) return;
            if (len != 1U) {
                sendControlResponse(opcode, FitnessProtocol::kResInvalidParameter);
                return;
            }
            _hasControl = false;
            _controlOwnerConnId = -1;
            _controlMode = ControlMode::ManualLevel;
            _ergTargetPowerW = 0;
            _lastSimLevel = -1;
            _lastBaseSimLevel = -1;
            _simLevelOffset = 0;
            sendControlResponse(opcode, FitnessProtocol::kResSuccess);
            uint8_t status[1];
            sendFtmsStatus(status, FitnessProtocol::buildFtmsStatusSimple(FitnessProtocol::kStatusReset, status));
            emitLog("[FTMS] Reset");
            break;
        }

        case FitnessProtocol::kOpSetTargetResistance: {
            if (!requireControl()) return;
            int requestedLevel = 0;
            if (len == 3U) {
                int16_t rawTenths = static_cast<int16_t>(
                    static_cast<uint16_t>(data[1]) | (static_cast<uint16_t>(data[2]) << 8));
                requestedLevel = (rawTenths >= 0) ? ((rawTenths + 5) / 10) : ((rawTenths - 5) / 10);
            } else if (len == 2U) {
                // Interop fallback for apps sending 1-byte uint8 level
                requestedLevel = static_cast<int>(data[1]);
            } else {
                sendControlResponse(opcode, FitnessProtocol::kResInvalidParameter);
                return;
            }

            int clamped = FitnessProtocol::clampResistance(requestedLevel);
            _controlMode = ControlMode::ManualLevel;
            _ergTargetPowerW = 0;
            _lastSimLevel = -1;
            _lastBaseSimLevel = -1;
            _simLevelOffset = 0;
            if (_resCallback) {
                _resCallback(clamped);
            }
            sendControlResponse(opcode, FitnessProtocol::kResSuccess);

            uint8_t status[3];
            size_t sLen = FitnessProtocol::buildFtmsStatusTargetResistance(
                static_cast<int16_t>(clamped * 10), status);
            sendFtmsStatus(status, sLen);

            char msg[96];
            std::snprintf(msg, sizeof(msg), "[FTMS] Set Target Resistance -> Level %d", clamped);
            emitLog(msg);
            break;
        }

        case FitnessProtocol::kOpSetTargetPower: {
            if (!requireControl()) return;
            if (len != 3U) {
                sendControlResponse(opcode, FitnessProtocol::kResInvalidParameter);
                return;
            }
            int16_t rawWatts = static_cast<int16_t>(
                static_cast<uint16_t>(data[1]) | (static_cast<uint16_t>(data[2]) << 8));
            if (rawWatts < 0) {
                sendControlResponse(opcode, FitnessProtocol::kResInvalidParameter);
                return;
            }

            uint16_t clampedWatts = static_cast<uint16_t>(rawWatts);
            uint16_t maxW = _estimator.getConfig().maxPowerW;
            if (clampedWatts > maxW) {
                clampedWatts = maxW;
            }

            _controlMode = ControlMode::ErgPower;
            _ergTargetPowerW = clampedWatts;
            _lastSimLevel = -1;
            _lastBaseSimLevel = -1;
            _simLevelOffset = 0;
            _lastErgUpdateMs = nowMs;

            int solvedLevel = _estimator.solveErgLevel(clampedWatts, currentCadenceRpm, currentResistance);
            if (currentCadenceRpm > 0U && solvedLevel != FitnessProtocol::clampResistance(currentResistance)) {
                if (_resCallback) {
                    _resCallback(solvedLevel);
                }
            }

            sendControlResponse(opcode, FitnessProtocol::kResSuccess);

            uint8_t status[3];
            size_t sLen = FitnessProtocol::buildFtmsStatusTargetPower(
                static_cast<int16_t>(clampedWatts), status);
            sendFtmsStatus(status, sLen);

            char msg[96];
            std::snprintf(msg, sizeof(msg), "[FTMS] Set Target Power (ERG) -> %u W (Level %d)",
                          static_cast<unsigned>(clampedWatts), solvedLevel);
            emitLog(msg);
            break;
        }

        case FitnessProtocol::kOpStartOrResume: {
            if (!requireControl()) return;
            if (len != 1U) {
                sendControlResponse(opcode, FitnessProtocol::kResInvalidParameter);
                return;
            }
            sendControlResponse(opcode, FitnessProtocol::kResSuccess);
            uint8_t status[1];
            sendFtmsStatus(status, FitnessProtocol::buildFtmsStatusSimple(
                FitnessProtocol::kStatusStartedOrResumed, status));
            emitLog("[FTMS] Start/Resume");
            break;
        }

        case FitnessProtocol::kOpStopOrPause: {
            if (!requireControl()) return;
            if (len != 1U && len != 2U) {
                sendControlResponse(opcode, FitnessProtocol::kResInvalidParameter);
                return;
            }
            _controlMode = ControlMode::ManualLevel;
            _ergTargetPowerW = 0;
            _lastSimLevel = -1;
            _lastBaseSimLevel = -1;
            _simLevelOffset = 0;
            sendControlResponse(opcode, FitnessProtocol::kResSuccess);
            uint8_t status[1];
            sendFtmsStatus(status, FitnessProtocol::buildFtmsStatusSimple(
                FitnessProtocol::kStatusStoppedOrPaused, status));
            emitLog("[FTMS] Stop/Pause");
            break;
        }

        case FitnessProtocol::kOpSetIndoorBikeSim: {
            if (!requireControl()) return;
            if (len != 7U) {
                sendControlResponse(opcode, FitnessProtocol::kResInvalidParameter);
                return;
            }
            int16_t windSpeed = static_cast<int16_t>(
                static_cast<uint16_t>(data[1]) | (static_cast<uint16_t>(data[2]) << 8));
            int16_t grade = static_cast<int16_t>(
                static_cast<uint16_t>(data[3]) | (static_cast<uint16_t>(data[4]) << 8));
            uint8_t crr = data[5];
            uint8_t cw = data[6];

            int baseLevel = _estimator.mapSimulationToLevel(windSpeed, grade, crr, cw);
            int effectiveLevel = FitnessProtocol::clampResistance(baseLevel + _simLevelOffset);
            bool shouldNotifyLevel = (_controlMode != ControlMode::Simulation) || (effectiveLevel != _lastSimLevel);
            _controlMode = ControlMode::Simulation;
            _ergTargetPowerW = 0;
            _lastBaseSimLevel = baseLevel;
            _lastSimLevel = effectiveLevel;
            if (shouldNotifyLevel && _resCallback) {
                _resCallback(effectiveLevel);
            }

            sendControlResponse(opcode, FitnessProtocol::kResSuccess);
            uint8_t status[1];
            sendFtmsStatus(status, FitnessProtocol::buildFtmsStatusSimple(
                FitnessProtocol::kStatusSimParamsChanged, status));

            if (shouldNotifyLevel) {
                char msg[128];
                if (_simLevelOffset != 0) {
                    std::snprintf(msg, sizeof(msg),
                                  "[FTMS] Indoor Bike Sim (grade=%.2f%%, base=%d, gear=%+d) -> Level %d",
                                  static_cast<double>(grade) * 0.01, baseLevel, _simLevelOffset, effectiveLevel);
                } else {
                    std::snprintf(msg, sizeof(msg), "[FTMS] Indoor Bike Sim (grade=%.2f%%) -> Level %d",
                                  static_cast<double>(grade) * 0.01, effectiveLevel);
                }
                emitLog(msg);
            }
            break;
        }

        default: {
            sendControlResponse(opcode, FitnessProtocol::kResOpCodeNotSupported);
            break;
        }
    }
}

void FitnessSession::tick(uint32_t nowMs,
                          const Subscriptions& subs,
                          int currentResistance,
                          uint16_t currentCadenceRpm,
                          uint32_t totalRevolutions,
                          uint32_t lastPulseMs) {
    int clampedLevel = FitnessProtocol::clampResistance(currentResistance);

    // Rate-limited ERG dynamic adjustment (once per 1000ms) when pedaling
    if (_controlMode == ControlMode::ErgPower && currentCadenceRpm > 0U) {
        if (nowMs - _lastErgUpdateMs >= 1000U) {
            _lastErgUpdateMs = nowMs;
            int solvedLevel = _estimator.solveErgLevel(_ergTargetPowerW, currentCadenceRpm, clampedLevel);
            if (solvedLevel != clampedLevel) {
                clampedLevel = solvedLevel;
                if (_resCallback) {
                    _resCallback(solvedLevel);
                }
            }
        }
    }

    bool anyTelemetrySub = subs.indoorBikeData || subs.cpsMeasurement || subs.cscMeasurement;
    if (!anyTelemetrySub) {
        _telemetrySeeded = false;
        return;
    }

    if (!_telemetrySeeded) {
        _telemetrySeeded = true;
        _lastTelemetryMs = nowMs;
        // Emit an immediate sample upon subscription, then every 1000 ms drift-free
    } else if (nowMs - _lastTelemetryMs < 1000U) {
        return;
    } else {
        _lastTelemetryMs += 1000U;
        if (nowMs - _lastTelemetryMs >= 1000U) {
            _lastTelemetryMs = nowMs;
        }
    }

    uint16_t powerW = _estimator.estimatePowerW(clampedLevel, currentCadenceRpm);
    uint16_t speedCentiKmh = _estimator.estimateSpeedCentiKmh(powerW, currentCadenceRpm);

    if (subs.indoorBikeData && _transports.notifyIndoorBikeData) {
        uint8_t buf[10];
        size_t len = FitnessProtocol::buildIndoorBikeData(
            speedCentiKmh,
            currentCadenceRpm,
            static_cast<int16_t>(clampedLevel),
            static_cast<int16_t>(powerW),
            buf);
        _transports.notifyIndoorBikeData(buf, len);
    }

    if (subs.cpsMeasurement && _transports.notifyCpsMeasurement) {
        uint8_t buf[8];
        size_t len = FitnessProtocol::buildCpsMeasurement(
            static_cast<int16_t>(powerW),
            totalRevolutions,
            lastPulseMs,
            buf);
        _transports.notifyCpsMeasurement(buf, len);
    }

    if (subs.cscMeasurement && _transports.notifyCscMeasurement) {
        uint8_t buf[5];
        size_t len = FitnessProtocol::buildCscMeasurement(
            totalRevolutions,
            lastPulseMs,
            buf);
        _transports.notifyCscMeasurement(buf, len);
    }
}

// ============================================================================
// FitnessBLE (ESP32 NimBLE / Bluedroid GATT Adapter)
// ============================================================================

#ifdef ARDUINO

namespace {
// Standard 16-bit Bluetooth SIG Service UUIDs
constexpr uint16_t kFtmsServiceUuid = 0x1826;
constexpr uint16_t kCpsServiceUuid  = 0x1818;
constexpr uint16_t kCscServiceUuid  = 0x1816;

// FTMS Characteristics
constexpr uint16_t kFtmsFeatureUuid         = 0x2ACC;
constexpr uint16_t kFtmsIndoorBikeDataUuid  = 0x2AD2;
constexpr uint16_t kFtmsResRangeUuid        = 0x2AD6;
constexpr uint16_t kFtmsPowerRangeUuid      = 0x2AD8;
constexpr uint16_t kFtmsControlPointUuid    = 0x2AD9;
constexpr uint16_t kFtmsStatusUuid          = 0x2ADA;

// CPS Characteristics
constexpr uint16_t kCpsMeasurementUuid      = 0x2A63;
constexpr uint16_t kCpsFeatureUuid          = 0x2A65;

// CSC Characteristics
constexpr uint16_t kCscMeasurementUuid      = 0x2A5B;
constexpr uint16_t kCscFeatureUuid          = 0x2A5C;

// Shared Sensor Location Characteristic
constexpr uint16_t kSensorLocationUuid      = 0x2A5D;
} // namespace

struct FitnessBLE::Impl : public BLECharacteristicCallbacks,
                          public BleConnectionListener {
    BLECharacteristic* pIndoorBikeData = nullptr;
    BLECharacteristic* pFtmsControlPoint = nullptr;
    BLECharacteristic* pFtmsStatus = nullptr;
    BLECharacteristic* pCpsMeasurement = nullptr;
    BLECharacteristic* pCscMeasurement = nullptr;

    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    uint16_t activeClients = 0;

    // Subscription counts (supports multiple concurrent subscribers)
    uint16_t indoorBikeSubCount = 0;
    uint16_t ftmsStatusSubCount = 0;
    uint16_t ftmsControlSubCount = 0;
    uint16_t cpsSubCount = 0;
    uint16_t cscSubCount = 0;

    // Pending disconnects to process on loopTask
    static constexpr size_t kDisconnectQueueCap = 8;
    uint16_t disconnectQueue[kDisconnectQueueCap] = {};
    size_t disconnectCount = 0;

#if defined(CONFIG_NIMBLE_ENABLED)
    struct ControlSub {
        uint16_t connId = 0;
        uint16_t subVal = 0; // bit 0 = notify (0x01), bit 1 = indicate (0x02)
    };
    static constexpr size_t kMaxControlSubs = 8;
    ControlSub ftmsControlSubs[kMaxControlSubs] = {};
    size_t ftmsControlSubEntryCount = 0;

    void removeControlSubLocked(uint16_t connId) {
        for (size_t i = 0; i < ftmsControlSubEntryCount; i++) {
            if (ftmsControlSubs[i].connId == connId) {
                ftmsControlSubs[i] = ftmsControlSubs[ftmsControlSubEntryCount - 1U];
                ftmsControlSubEntryCount--;
                ftmsControlSubCount = static_cast<uint16_t>(ftmsControlSubEntryCount);
                return;
            }
        }
    }
#endif

    FitnessControlQueue controlQueue;

    void onBleConnect(uint16_t connId) override {
        (void)connId;
        portENTER_CRITICAL(&mux);
        activeClients++;
#if !defined(CONFIG_NIMBLE_ENABLED)
        indoorBikeSubCount = 1;
        ftmsStatusSubCount = 1;
        ftmsControlSubCount = 1;
        cpsSubCount = 1;
        cscSubCount = 1;
#endif
        portEXIT_CRITICAL(&mux);
    }

    void onBleDisconnect(uint16_t connId) override {
        portENTER_CRITICAL(&mux);
        if (activeClients > 0) {
            activeClients--;
        }
#if defined(CONFIG_NIMBLE_ENABLED)
        removeControlSubLocked(connId);
#endif
        if (activeClients == 0) {
            indoorBikeSubCount = 0;
            ftmsStatusSubCount = 0;
            ftmsControlSubCount = 0;
#if defined(CONFIG_NIMBLE_ENABLED)
            ftmsControlSubEntryCount = 0;
#endif
            cpsSubCount = 0;
            cscSubCount = 0;
            controlQueue.clear();
        }
        if (disconnectCount < kDisconnectQueueCap) {
            disconnectQueue[disconnectCount++] = connId;
        }
        portEXIT_CRITICAL(&mux);
    }

#if defined(CONFIG_NIMBLE_ENABLED)
    void onSubscribe(BLECharacteristic* pCharacteristic, ble_gap_conn_desc* desc, uint16_t subValue) override {
        bool active = (subValue & 0x03U) != 0;
        portENTER_CRITICAL(&mux);
        auto adjust = [&](uint16_t& counter) {
            if (active) {
                counter++;
            } else if (counter > 0) {
                counter--;
            }
        };
        if (pCharacteristic == pIndoorBikeData) {
            adjust(indoorBikeSubCount);
        } else if (pCharacteristic == pFtmsStatus) {
            adjust(ftmsStatusSubCount);
        } else if (pCharacteristic == pFtmsControlPoint) {
            if (desc != nullptr) {
                uint16_t connId = desc->conn_handle;
                if (active) {
                    bool found = false;
                    for (size_t i = 0; i < ftmsControlSubEntryCount; i++) {
                        if (ftmsControlSubs[i].connId == connId) {
                            ftmsControlSubs[i].subVal = subValue;
                            found = true;
                            break;
                        }
                    }
                    if (!found && ftmsControlSubEntryCount < kMaxControlSubs) {
                        ftmsControlSubs[ftmsControlSubEntryCount++] = {connId, subValue};
                    }
                    ftmsControlSubCount = static_cast<uint16_t>(ftmsControlSubEntryCount);
                } else {
                    removeControlSubLocked(connId);
                }
            }
        } else if (pCharacteristic == pCpsMeasurement) {
            adjust(cpsSubCount);
        } else if (pCharacteristic == pCscMeasurement) {
            adjust(cscSubCount);
        }
        portEXIT_CRITICAL(&mux);
    }

    void onWrite(BLECharacteristic* pCharacteristic, ble_gap_conn_desc* desc) override {
        if (pCharacteristic != pFtmsControlPoint) {
            return;
        }
        String val = pCharacteristic->getValue();
        uint16_t connId = (desc != nullptr) ? desc->conn_handle : 0U;
        portENTER_CRITICAL(&mux);
        if (activeClients > 0) {
            controlQueue.push(reinterpret_cast<const uint8_t*>(val.c_str()), val.length(), connId);
        }
        portEXIT_CRITICAL(&mux);
    }
#else
    void onWrite(BLECharacteristic* pCharacteristic) override {
        if (pCharacteristic != pFtmsControlPoint) {
            return;
        }
        String val = pCharacteristic->getValue();
        portENTER_CRITICAL(&mux);
        if (activeClients > 0) {
            controlQueue.push(reinterpret_cast<const uint8_t*>(val.c_str()), val.length(), 0U);
        }
        portEXIT_CRITICAL(&mux);
    }
#endif
};

FitnessBLE::FitnessBLE(const PowerCurveConfig& config)
    : _session(config),
      _impl(new Impl()) {
    FitnessSession::Transports transports;
    transports.indicateControlPoint = [this](const uint8_t* data, size_t len) {
        if (!_impl || !_impl->pFtmsControlPoint) return;
        _impl->pFtmsControlPoint->setValue(const_cast<uint8_t*>(data), len);
#if defined(CONFIG_NIMBLE_ENABLED)
        Impl::ControlSub subs[Impl::kMaxControlSubs] = {};
        size_t subCount = 0;
        portENTER_CRITICAL(&_impl->mux);
        if (_impl->activeClients > 0) {
            subCount = _impl->ftmsControlSubEntryCount;
            for (size_t i = 0; i < subCount; i++) {
                subs[i] = _impl->ftmsControlSubs[i];
            }
        }
        portEXIT_CRITICAL(&_impl->mux);

        if (subCount == 0) {
            return;
        }

        uint16_t attrHandle = _impl->pFtmsControlPoint->getHandle();
        if (attrHandle == 0xFFFFU) {
            return;
        }

        // Send non-blocking NimBLE indications/notifications directly instead of
        // BLECharacteristic::indicate(), which blocks 1000 ms per call due to a missing
        // m_semaphoreConfEvt.give() in Arduino-ESP32's NimBLE GAP handler.
        for (size_t i = 0; i < subCount; i++) {
            os_mbuf* om = ble_hs_mbuf_from_flat(data, len);
            if (om == nullptr) {
                if (serialLogMenu().shouldLog(LogCategory::Ble)) {
                    Serial.println("[FTMS WARN] Out of mbufs for Control Point indicate");
                }
                continue;
            }
            int rc = 0;
            if ((subs[i].subVal & 0x02U) != 0U) {
                rc = ble_gatts_indicate_custom(subs[i].connId, attrHandle, om);
            } else {
                rc = ble_gatts_notify_custom(subs[i].connId, attrHandle, om);
            }
            if (rc != 0 && serialLogMenu().shouldLog(LogCategory::Ble)) {
                Serial.printf("[FTMS WARN] Control Point indicate failed (conn=%u, rc=%d)\n",
                              static_cast<unsigned>(subs[i].connId), rc);
            }
        }
#else
        bool canIndicate = false;
        portENTER_CRITICAL(&_impl->mux);
        canIndicate = (_impl->activeClients > 0 && _impl->ftmsControlSubCount > 0);
        portEXIT_CRITICAL(&_impl->mux);
        if (canIndicate) {
            _impl->pFtmsControlPoint->indicate();
        }
#endif
    };
    transports.notifyFtmsStatus = [this](const uint8_t* data, size_t len) {
        if (!_impl || !_impl->pFtmsStatus) return;
        bool canNotify = false;
        portENTER_CRITICAL(&_impl->mux);
        canNotify = (_impl->activeClients > 0 && _impl->ftmsStatusSubCount > 0);
        portEXIT_CRITICAL(&_impl->mux);
        if (!canNotify) return;
        _impl->pFtmsStatus->setValue(const_cast<uint8_t*>(data), len);
        _impl->pFtmsStatus->notify();
    };
    transports.notifyIndoorBikeData = [this](const uint8_t* data, size_t len) {
        if (!_impl || !_impl->pIndoorBikeData) return;
        _impl->pIndoorBikeData->setValue(const_cast<uint8_t*>(data), len);
        _impl->pIndoorBikeData->notify();
    };
    transports.notifyCpsMeasurement = [this](const uint8_t* data, size_t len) {
        if (!_impl || !_impl->pCpsMeasurement) return;
        _impl->pCpsMeasurement->setValue(const_cast<uint8_t*>(data), len);
        _impl->pCpsMeasurement->notify();
    };
    transports.notifyCscMeasurement = [this](const uint8_t* data, size_t len) {
        if (!_impl || !_impl->pCscMeasurement) return;
        _impl->pCscMeasurement->setValue(const_cast<uint8_t*>(data), len);
        _impl->pCscMeasurement->notify();
    };
    transports.logLine = [](const char* line) {
        if (serialLogMenu().shouldLog(LogCategory::Ble)) {
            Serial.println(line);
        }
    };
    _session.setTransports(transports);
}

FitnessBLE::~FitnessBLE() {
    delete _impl;
    _impl = nullptr;
}

void FitnessBLE::begin(BleServerManager& serverManager) {
    if (!_impl || serverManager.getServer() == nullptr) {
        return;
    }

    BLEServer* pServer = serverManager.getServer();
    serverManager.addListener(_impl);

    // 1. FTMS Service (0x1826)
    BLEService* pFtms = pServer->createService(BLEUUID(kFtmsServiceUuid));

    BLECharacteristic* pFtmsFeature = pFtms->createCharacteristic(
        BLEUUID(kFtmsFeatureUuid), BLECharacteristic::PROPERTY_READ);
    uint8_t ftmsFeatureBuf[8];
    pFtmsFeature->setValue(ftmsFeatureBuf, FitnessProtocol::buildFtmsFeature(ftmsFeatureBuf));

    BLECharacteristic* pResRange = pFtms->createCharacteristic(
        BLEUUID(kFtmsResRangeUuid), BLECharacteristic::PROPERTY_READ);
    uint8_t resRangeBuf[6];
    pResRange->setValue(resRangeBuf, FitnessProtocol::buildSupportedResistanceRange(resRangeBuf));

    BLECharacteristic* pPowerRange = pFtms->createCharacteristic(
        BLEUUID(kFtmsPowerRangeUuid), BLECharacteristic::PROPERTY_READ);
    uint8_t powerRangeBuf[6];
    pPowerRange->setValue(powerRangeBuf, FitnessProtocol::buildSupportedPowerRange(
        _session.getEstimator().getConfig().maxPowerW, powerRangeBuf));

    _impl->pIndoorBikeData = pFtms->createCharacteristic(
        BLEUUID(kFtmsIndoorBikeDataUuid), BLECharacteristic::PROPERTY_NOTIFY);
    _impl->pIndoorBikeData->setCallbacks(_impl);
#if !defined(CONFIG_NIMBLE_ENABLED)
    _impl->pIndoorBikeData->addDescriptor(new BLE2902());
#endif

    _impl->pFtmsControlPoint = pFtms->createCharacteristic(
        BLEUUID(kFtmsControlPointUuid),
        BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_INDICATE);
    _impl->pFtmsControlPoint->setCallbacks(_impl);
#if !defined(CONFIG_NIMBLE_ENABLED)
    _impl->pFtmsControlPoint->addDescriptor(new BLE2902());
#endif

    _impl->pFtmsStatus = pFtms->createCharacteristic(
        BLEUUID(kFtmsStatusUuid), BLECharacteristic::PROPERTY_NOTIFY);
    _impl->pFtmsStatus->setCallbacks(_impl);
#if !defined(CONFIG_NIMBLE_ENABLED)
    _impl->pFtmsStatus->addDescriptor(new BLE2902());
#endif

    pFtms->start();

    // 2. Cycling Power Service (0x1818)
    BLEService* pCps = pServer->createService(BLEUUID(kCpsServiceUuid));

    BLECharacteristic* pCpsFeature = pCps->createCharacteristic(
        BLEUUID(kCpsFeatureUuid), BLECharacteristic::PROPERTY_READ);
    uint8_t cpsFeatureBuf[4];
    pCpsFeature->setValue(cpsFeatureBuf, FitnessProtocol::buildCpsFeature(cpsFeatureBuf));

    BLECharacteristic* pCpsLoc = pCps->createCharacteristic(
        BLEUUID(kSensorLocationUuid), BLECharacteristic::PROPERTY_READ);
    uint8_t locBuf[1];
    pCpsLoc->setValue(locBuf, FitnessProtocol::buildSensorLocation(locBuf));

    _impl->pCpsMeasurement = pCps->createCharacteristic(
        BLEUUID(kCpsMeasurementUuid), BLECharacteristic::PROPERTY_NOTIFY);
    _impl->pCpsMeasurement->setCallbacks(_impl);
#if !defined(CONFIG_NIMBLE_ENABLED)
    _impl->pCpsMeasurement->addDescriptor(new BLE2902());
#endif

    pCps->start();

    // 3. Cycling Speed and Cadence Service (0x1816)
    BLEService* pCsc = pServer->createService(BLEUUID(kCscServiceUuid));

    BLECharacteristic* pCscFeature = pCsc->createCharacteristic(
        BLEUUID(kCscFeatureUuid), BLECharacteristic::PROPERTY_READ);
    uint8_t cscFeatureBuf[2];
    pCscFeature->setValue(cscFeatureBuf, FitnessProtocol::buildCscFeature(cscFeatureBuf));

    BLECharacteristic* pCscLoc = pCsc->createCharacteristic(
        BLEUUID(kSensorLocationUuid), BLECharacteristic::PROPERTY_READ);
    pCscLoc->setValue(locBuf, FitnessProtocol::buildSensorLocation(locBuf));

    _impl->pCscMeasurement = pCsc->createCharacteristic(
        BLEUUID(kCscMeasurementUuid), BLECharacteristic::PROPERTY_NOTIFY);
    _impl->pCscMeasurement->setCallbacks(_impl);
#if !defined(CONFIG_NIMBLE_ENABLED)
    _impl->pCscMeasurement->addDescriptor(new BLE2902());
#endif

    pCsc->start();

    Serial.println("[FitnessBLE] Registered FTMS (0x1826), CPS (0x1818), and CSC (0x1816) services");
}

void FitnessBLE::update(int currentResistance, const CadenceSensor::Snapshot& cadenceSnap) {
    if (!_impl) {
        return;
    }

    // 1. Process any queued client disconnects
    uint16_t disconnects[Impl::kDisconnectQueueCap] = {};
    size_t discCount = 0;
    uint16_t remaining = 0;
    uint32_t droppedCmds = 0;

    portENTER_CRITICAL(&_impl->mux);
    discCount = _impl->disconnectCount;
    for (size_t i = 0; i < discCount; i++) {
        disconnects[i] = _impl->disconnectQueue[i];
    }
    _impl->disconnectCount = 0;
    remaining = _impl->activeClients;
    droppedCmds = _impl->controlQueue.takeDroppedCount();
    portEXIT_CRITICAL(&_impl->mux);

    for (size_t i = 0; i < discCount; i++) {
        _session.onClientDisconnect(disconnects[i], remaining);
    }
    if (droppedCmds > 0 && serialLogMenu().shouldLog(LogCategory::Ble)) {
        Serial.printf("[FTMS WARN] Dropped %lu malformed or overflow Control Point write(s)\n",
                      static_cast<unsigned long>(droppedCmds));
    }

    if (remaining == 0) {
        return;
    }

    // 2. Drain queued FTMS Control Point commands (bounded per loop tick so
    //    motor safety limits and closed-loop control are never starved by BLE writes)
    constexpr size_t kMaxControlCmdsPerUpdate = 4;
    FitnessControlQueue::Command cmd;
    for (size_t processed = 0; processed < kMaxControlCmdsPerUpdate; processed++) {
        bool hasCmd = false;
        portENTER_CRITICAL(&_impl->mux);
        if (_impl->activeClients > 0) {
            hasCmd = _impl->controlQueue.pop(cmd);
        } else {
            _impl->controlQueue.clear();
        }
        portEXIT_CRITICAL(&_impl->mux);

        if (!hasCmd) {
            break;
        }

        _session.handleControlPointWrite(cmd.data,
                                         cmd.len,
                                         cmd.connId,
                                         millis(),
                                         currentResistance,
                                         cadenceSnap.rpm);
    }

    // 3. Snapshot subscription states and emit 1 Hz telemetry
    FitnessSession::Subscriptions subs;
    portENTER_CRITICAL(&_impl->mux);
    if (_impl->activeClients > 0) {
        subs.indoorBikeData = (_impl->indoorBikeSubCount > 0);
        subs.ftmsStatus = (_impl->ftmsStatusSubCount > 0);
        subs.ftmsControlPoint = (_impl->ftmsControlSubCount > 0);
        subs.cpsMeasurement = (_impl->cpsSubCount > 0);
        subs.cscMeasurement = (_impl->cscSubCount > 0);
    }
    portEXIT_CRITICAL(&_impl->mux);

    _session.tick(millis(),
                  subs,
                  currentResistance,
                  cadenceSnap.rpm,
                  cadenceSnap.revolutions,
                  cadenceSnap.lastPulseMs);
}

void FitnessBLE::onExternalResistanceOverride() {
    _session.onExternalResistanceOverride();
}

void FitnessBLE::onPhysicalResistanceChanged(int newLevel) {
    _session.onPhysicalResistanceChanged(newLevel);
}

void FitnessBLE::onTargetResistanceChanged(ResistanceCallback cb) {
    _session.onTargetResistanceChanged(cb);
}

bool FitnessBLE::isConnected() const {
    if (!_impl) return false;
    portENTER_CRITICAL(&_impl->mux);
    bool connected = (_impl->activeClients > 0);
    portEXIT_CRITICAL(&_impl->mux);
    return connected;
}

#else // !ARDUINO

struct FitnessBLE::Impl {};

FitnessBLE::FitnessBLE(const PowerCurveConfig& config)
    : _session(config) {}

FitnessBLE::~FitnessBLE() = default;
void FitnessBLE::begin(BleServerManager& serverManager) { (void)serverManager; }
void FitnessBLE::update(int currentResistance, const CadenceSensor::Snapshot& cadenceSnap) {
    (void)currentResistance;
    (void)cadenceSnap;
}
void FitnessBLE::onExternalResistanceOverride() { _session.onExternalResistanceOverride(); }
void FitnessBLE::onPhysicalResistanceChanged(int newLevel) { _session.onPhysicalResistanceChanged(newLevel); }
void FitnessBLE::onTargetResistanceChanged(ResistanceCallback cb) { _session.onTargetResistanceChanged(cb); }
bool FitnessBLE::isConnected() const { return false; }

#endif // ARDUINO
