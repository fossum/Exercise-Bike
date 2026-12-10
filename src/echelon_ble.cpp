#include "echelon_ble.h"
#include "ble_server_manager.h"

#include <cstdio>
#include <cstring>

#ifdef ARDUINO
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#if !defined(CONFIG_NIMBLE_ENABLED)
#include <BLE2902.h>
#endif
#include "serial_log_menu.h"
#endif

namespace EchelonProtocol {

int clampResistance(int level) {
    if (level < kMinResistance) return kMinResistance;
    if (level > kMaxResistance) return kMaxResistance;
    return level;
}

uint8_t computeChecksum(const uint8_t* data, size_t len) {
    uint8_t sum = 0;
    for (size_t i = 0; i < len; i++) {
        sum = static_cast<uint8_t>(sum + data[i]);
    }
    return sum;
}

bool isValidFrame(const uint8_t* rx, size_t len) {
    if (rx == nullptr || len < 4 || rx[0] != kHeaderByte) {
        return false;
    }
    size_t expectedLen = static_cast<size_t>(rx[2]) + 4U;
    if (len != expectedLen) {
        return false;
    }
    return computeChecksum(rx, len - 1U) == rx[len - 1U];
}

bool isSetResistanceFrame(const uint8_t* rx, size_t len) {
    return len == 5U && isValidFrame(rx, len) && rx[1] == 0xB1;
}

const char* cmdName(uint8_t cmd) {
    switch (cmd) {
        case 0x71: return "SET_LED_COLOR";
        case 0xA0: return "KEEPALIVE_POLL";
        case 0xA1: return "GET_DEVICE_INFO";
        case 0xA2: return "GET_ERROR_LOG";
        case 0xA3: return "GET_RESISTANCE_RANGE";
        case 0xA4: return "GET_CONTROL_STATE";
        case 0xA5: return "GET_RESISTANCE_LEVEL";
        case 0xB0: return "SET_CONTROL_STATE";
        case 0xB1: return "SET_RESISTANCE_LEVEL";
        case 0xD0: return "NOTIFY_CONTROL_STATE";
        case 0xD1: return "NOTIFY_WORKOUT_STATUS";
        case 0xD2: return "NOTIFY_RESISTANCE_LEVEL";
        default:   return "UNKNOWN_CMD";
    }
}

size_t formatHexPacket(char* out,
                       size_t outSize,
                       const char* dirTag,
                       const char* charTag,
                       const uint8_t* data,
                       size_t len,
                       const char* label) {
    if (out == nullptr || outSize == 0) {
        return 0;
    }
    int n = std::snprintf(out, outSize, "[BLE %s %s] (%uB):",
                          dirTag ? dirTag : "?",
                          charTag ? charTag : "?",
                          static_cast<unsigned>(len));
    size_t pos = (n > 0) ? (static_cast<size_t>(n) < outSize ? static_cast<size_t>(n) : outSize - 1U) : 0U;

    for (size_t i = 0; i < len && pos + 3U < outSize; i++) {
        int written = std::snprintf(out + pos, outSize - pos, " %02X", data[i]);
        if (written <= 0) break;
        pos += (static_cast<size_t>(written) < (outSize - pos)) ? static_cast<size_t>(written) : (outSize - pos - 1U);
    }

    if (label != nullptr && label[0] != '\0' && pos + 4U < outSize) {
        int written = std::snprintf(out + pos, outSize - pos, "  [%s]", label);
        if (written > 0) {
            pos += (static_cast<size_t>(written) < (outSize - pos)) ? static_cast<size_t>(written) : (outSize - pos - 1U);
        }
    }
    return pos;
}

size_t buildDeviceInfoResponse(uint8_t out[10]) {
    // [3]=ModelID, [4]=HW_Major, [5]=HW_Minor, [6]=FW_Major, [7]=FW_Minor, [8]=FW_Patch
    const uint8_t tmpl[10] = {0xF0, 0xA1, 0x06, 0x01, 0x02, 0x08, 0x02, 0x00, 0x01, 0x00};
    std::memcpy(out, tmpl, sizeof(tmpl));
    out[9] = computeChecksum(out, 9);
    return 10;
}

size_t buildErrorLogResponse(uint8_t out[5]) {
    out[0] = 0xF0;
    out[1] = 0xA2;
    out[2] = 0x01;
    out[3] = 0x00;
    out[4] = computeChecksum(out, 4);
    return 5;
}

size_t buildResistanceRangeResponse(uint8_t out[6]) {
    // Note Echelon order: [3]=MAX (0x20=32), [4]=MIN (0x01=1)
    out[0] = 0xF0;
    out[1] = 0xA3;
    out[2] = 0x02;
    out[3] = static_cast<uint8_t>(kMaxResistance);
    out[4] = static_cast<uint8_t>(kMinResistance);
    out[5] = computeChecksum(out, 5);
    return 6;
}

size_t buildControlStateResponse(uint8_t state, uint8_t out[5]) {
    out[0] = 0xF0;
    out[1] = 0xA4;
    out[2] = 0x01;
    out[3] = state;
    out[4] = computeChecksum(out, 4);
    return 5;
}

size_t buildResistanceResponse(int level, uint8_t out[5]) {
    out[0] = 0xF0;
    out[1] = 0xA5;
    out[2] = 0x01;
    out[3] = static_cast<uint8_t>(clampResistance(level));
    out[4] = computeChecksum(out, 4);
    return 5;
}

size_t buildControlStateNotification(uint8_t state, uint8_t out[5]) {
    out[0] = 0xF0;
    out[1] = 0xD0;
    out[2] = 0x01;
    out[3] = state;
    out[4] = computeChecksum(out, 4);
    return 5;
}

size_t buildResistanceNotification(int level, uint8_t out[5]) {
    out[0] = 0xF0;
    out[1] = 0xD2;
    out[2] = 0x01;
    out[3] = static_cast<uint8_t>(clampResistance(level));
    out[4] = computeChecksum(out, 4);
    return 5;
}

size_t buildWorkoutStatusNotification(uint16_t rpm,
                                      uint16_t elapsedSeconds,
                                      uint32_t revolutions,
                                      uint8_t out[13]) {
    // Echelon 0xD1 layout:
    // [3..4] = elapsedSeconds (uint16 BE)
    // [5..8] = revolutions    (uint32 BE)
    // [9..10] = rpm           (uint16 BE)
    // [11] = heartRate        (uint8)
    // [12] = checksum
    out[0] = 0xF0;
    out[1] = 0xD1;
    out[2] = 0x09;
    out[3] = static_cast<uint8_t>((elapsedSeconds >> 8) & 0xFF);
    out[4] = static_cast<uint8_t>(elapsedSeconds & 0xFF);
    out[5] = static_cast<uint8_t>((revolutions >> 24) & 0xFF);
    out[6] = static_cast<uint8_t>((revolutions >> 16) & 0xFF);
    out[7] = static_cast<uint8_t>((revolutions >> 8) & 0xFF);
    out[8] = static_cast<uint8_t>(revolutions & 0xFF);
    out[9] = static_cast<uint8_t>((rpm >> 8) & 0xFF);
    out[10] = static_cast<uint8_t>(rpm & 0xFF);
    out[11] = 0x00;
    out[12] = computeChecksum(out, 12);
    return 13;
}

} // namespace EchelonProtocol

// ============================================================================
// EchelonRxQueue
// ============================================================================

bool EchelonRxQueue::push(const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0 || len > EchelonProtocol::kMaxFrameLen) {
        _droppedCount++;
        return false;
    }

    // Coalesce pending 0xB1 resistance-setpoint frames so rapid slider drags
    // update the target in place rather than filling the queue and tail-dropping
    // the final requested resistance level.
    if (EchelonProtocol::isSetResistanceFrame(data, len) && _count > 0) {
        for (size_t i = _count; i > 0; i--) {
            size_t idx = (_head + i - 1U) % EchelonProtocol::kRxQueueCapacity;
            if (EchelonProtocol::isSetResistanceFrame(_slots[idx].data, _slots[idx].len)) {
                std::memcpy(_slots[idx].data, data, len);
                _slots[idx].len = len;
                return true;
            }
        }
    }

    if (_count >= EchelonProtocol::kRxQueueCapacity) {
        _droppedCount++;
        return false;
    }

    Frame& slot = _slots[_tail];
    std::memcpy(slot.data, data, len);
    slot.len = len;
    _tail = (_tail + 1U) % EchelonProtocol::kRxQueueCapacity;
    _count++;
    return true;
}

bool EchelonRxQueue::pop(Frame& out) {
    if (_count == 0) {
        return false;
    }
    out = _slots[_head];
    _head = (_head + 1U) % EchelonProtocol::kRxQueueCapacity;
    _count--;
    return true;
}

void EchelonRxQueue::clear() {
    _head = 0;
    _tail = 0;
    _count = 0;
}

uint32_t EchelonRxQueue::takeDroppedCount() {
    uint32_t dropped = _droppedCount;
    _droppedCount = 0;
    return dropped;
}

// ============================================================================
// EchelonSession
// ============================================================================

void EchelonSession::setTransports(ResponseFn sendResponse, NotifyFn sendNotification, LogFn logLine) {
    _sendResponse = sendResponse;
    _sendNotification = sendNotification;
    _logLine = logLine;
}

void EchelonSession::reset() {
    _controlState = EchelonProtocol::kControlStop;
    _streamingEnabled = false;
    _baselineSeeded = false;
    _pendingResistanceNotify = false;
    _lastSentResistance = -1;
    _lastTelemetryMs = 0;
    _segmentStartMs = 0;
    _accumulatedElapsedMs = 0;
    _segmentRevolutionsBase = 0;
    _accumulatedRevolutions = 0;
    if (_ledResetCallback) {
        _ledResetCallback();
    }
}

void EchelonSession::emitLog(const char* line) const {
    if (_bleLoggingEnabled && _logLine && line != nullptr) {
        _logLine(line);
    }
}

void EchelonSession::emitHexLog(const char* dirTag,
                                const char* charTag,
                                const uint8_t* data,
                                size_t len,
                                const char* label) const {
    if (!_logLine) return;
    char buf[320];
    EchelonProtocol::formatHexPacket(buf, sizeof(buf), dirTag, charTag, data, len, label);
    _logLine(buf);
}

void EchelonSession::handleRxFrame(const uint8_t* rx,
                                   size_t len,
                                   uint32_t nowMs,
                                   int& currentResistance,
                                   uint16_t currentCadenceRpm,
                                   uint32_t totalRevolutions) {
    if (rx == nullptr || len < 4 || rx[0] != EchelonProtocol::kHeaderByte) {
        if (_bleLoggingEnabled) {
            emitHexLog("RX", "0x69f2 (Write)", rx, len, "RAW / NON-STANDARD");
        }
        return;
    }

    uint8_t cmd = rx[1];
    size_t expectedLen = static_cast<size_t>(rx[2]) + 4U;
    if (len != expectedLen) {
        if (_bleLoggingEnabled) {
            char errLabel[64];
            std::snprintf(errLabel, sizeof(errLabel), "%s, REJECTED len=%u!=%u",
                          EchelonProtocol::cmdName(cmd),
                          static_cast<unsigned>(len),
                          static_cast<unsigned>(expectedLen));
            emitHexLog("RX", "0x69f2 (Write)", rx, len, errLabel);
        }
        return;
    }

    uint8_t expectedSum = EchelonProtocol::computeChecksum(rx, len - 1U);
    uint8_t actualSum = rx[len - 1U];
    if (expectedSum != actualSum) {
        if (_bleLoggingEnabled) {
            char errLabel[64];
            std::snprintf(errLabel, sizeof(errLabel), "%s, REJECTED csum=0x%02X!=0x%02X",
                          EchelonProtocol::cmdName(cmd), actualSum, expectedSum);
            emitHexLog("RX", "0x69f2 (Write)", rx, len, errLabel);
        }
        return;
    }

    bool shouldLogFrame = (cmd == 0xA0) ? _pollLoggingEnabled : _bleLoggingEnabled;
    if (shouldLogFrame) {
        emitHexLog("RX", "0x69f2 (Write)", rx, len, EchelonProtocol::cmdName(cmd));
    }

    switch (cmd) {
        case 0x71: {
            // 0x71 = status LED command (no response frame required on 0x69f3)
            size_t payloadLen = static_cast<size_t>(rx[2]);
            if (payloadLen >= 1U && _ledCallback) {
                _ledCallback(rx + 3, payloadLen);
            }
            break;
        }
        case 0xA0:
            // 0xA0 = periodic keepalive poll (no response frame required)
            break;

        case 0xA1: {
            uint8_t resp[10];
            size_t respLen = EchelonProtocol::buildDeviceInfoResponse(resp);
            if (_sendResponse) _sendResponse(resp, respLen, "RESP_DEVICE_INFO");
            break;
        }
        case 0xA2: {
            uint8_t resp[5];
            size_t respLen = EchelonProtocol::buildErrorLogResponse(resp);
            if (_sendResponse) _sendResponse(resp, respLen, "RESP_ERROR_LOG");
            break;
        }
        case 0xA3: {
            uint8_t resp[6];
            size_t respLen = EchelonProtocol::buildResistanceRangeResponse(resp);
            if (_sendResponse) _sendResponse(resp, respLen, "RESP_RESISTANCE_RANGE max=32 min=1");
            break;
        }
        case 0xA4: {
            uint8_t resp[5];
            size_t respLen = EchelonProtocol::buildControlStateResponse(_controlState, resp);
            if (_sendResponse) _sendResponse(resp, respLen, "RESP_CONTROL_STATE");
            break;
        }
        case 0xA5: {
            uint8_t resp[5];
            size_t respLen = EchelonProtocol::buildResistanceResponse(currentResistance, resp);
            if (_sendResponse) _sendResponse(resp, respLen, "RESP_RESISTANCE_LEVEL");
            break;
        }
        case 0xB0: {
            if (len < 5) break;
            uint8_t nextState = rx[3];
            if (nextState > EchelonProtocol::kControlPause) {
                char msg[64];
                std::snprintf(msg, sizeof(msg), "[BLE] Ignored invalid 0xB0 control state: 0x%02X", nextState);
                emitLog(msg);
                break;
            }

            uint8_t prevState = _controlState;
            if (nextState == EchelonProtocol::kControlStop) {
                _controlState = EchelonProtocol::kControlStop;
                _streamingEnabled = false;
                _accumulatedElapsedMs = 0;
                _accumulatedRevolutions = 0;
                _segmentStartMs = nowMs;
                _segmentRevolutionsBase = totalRevolutions;
            } else if (nextState == EchelonProtocol::kControlPause) {
                if (prevState == EchelonProtocol::kControlStart) {
                    _accumulatedElapsedMs += (nowMs - _segmentStartMs);
                    uint32_t segRevs = (totalRevolutions >= _segmentRevolutionsBase)
                                           ? (totalRevolutions - _segmentRevolutionsBase)
                                           : totalRevolutions;
                    _accumulatedRevolutions += segRevs;
                }
                _segmentStartMs = nowMs;
                _segmentRevolutionsBase = totalRevolutions;
                _controlState = EchelonProtocol::kControlPause;
                _streamingEnabled = false;
            } else if (nextState == EchelonProtocol::kControlStart) {
                if (prevState == EchelonProtocol::kControlStop) {
                    _accumulatedElapsedMs = 0;
                    _accumulatedRevolutions = 0;
                    _segmentStartMs = nowMs;
                    _lastTelemetryMs = nowMs;
                    _segmentRevolutionsBase = totalRevolutions;
                } else if (prevState == EchelonProtocol::kControlPause) {
                    // Resume without wiping pre-pause elapsed time or cumulative revolutions
                    _segmentStartMs = nowMs;
                    _lastTelemetryMs = nowMs;
                    _segmentRevolutionsBase = totalRevolutions;
                }
                _controlState = EchelonProtocol::kControlStart;
                _streamingEnabled = true;
            }

            char stateMsg[80];
            std::snprintf(stateMsg, sizeof(stateMsg),
                          "[BLE] Control state set to 0x%02X (streaming %s)",
                          _controlState, _streamingEnabled ? "ENABLED" : "DISABLED");
            emitLog(stateMsg);

            uint8_t ack[5];
            size_t ackLen = EchelonProtocol::buildControlStateNotification(_controlState, ack);
            if (_sendNotification) {
                _sendNotification(ack, ackLen, "NOTIFY_CONTROL_STATE");
            }

            if (_streamingEnabled && prevState != EchelonProtocol::kControlStart) {
                uint32_t elapsedSec32 = _accumulatedElapsedMs / 1000U;
                uint16_t elapsedSec = (elapsedSec32 > 0xFFFFU) ? 0xFFFFU : static_cast<uint16_t>(elapsedSec32);
                notifyWorkoutStatus(currentCadenceRpm, elapsedSec, _accumulatedRevolutions);
                if (!notifyResistance(currentResistance)) {
                    _pendingResistanceNotify = true;
                }
            }
            break;
        }
        case 0xB1: {
            if (len < 5) break;
            int targetLevel = EchelonProtocol::clampResistance(static_cast<int>(rx[3]));
            char reqMsg[64];
            std::snprintf(reqMsg, sizeof(reqMsg), "[BLE] Tablet requested Resistance Level: %d", targetLevel);
            emitLog(reqMsg);

            currentResistance = targetLevel;
            if (_resCallback) {
                _resCallback(targetLevel);
            }
            if (!notifyResistance(targetLevel)) {
                _pendingResistanceNotify = true;
            }
            break;
        }
        default:
            break;
    }
}

bool EchelonSession::notifyResistance(int level) {
    int clamped = EchelonProtocol::clampResistance(level);
    uint8_t pkt[5];
    size_t len = EchelonProtocol::buildResistanceNotification(clamped, pkt);

    char label[32];
    std::snprintf(label, sizeof(label), "NOTIFY_RESISTANCE=%d", clamped);
    if (_sendNotification && _sendNotification(pkt, len, label)) {
        _lastSentResistance = clamped;
        _baselineSeeded = true;
        _pendingResistanceNotify = false;
        return true;
    }
    return false;
}

bool EchelonSession::notifyWorkoutStatus(uint16_t rpm, uint16_t elapsedSeconds, uint32_t revolutions) {
    uint8_t pkt[13];
    size_t len = EchelonProtocol::buildWorkoutStatusNotification(rpm, elapsedSeconds, revolutions, pkt);

    char label[64];
    std::snprintf(label, sizeof(label), "NOTIFY_WORKOUT rpm=%u revs=%lu t=%us",
                  rpm, static_cast<unsigned long>(revolutions), elapsedSeconds);
    return _sendNotification && _sendNotification(pkt, len, label);
}

void EchelonSession::tick(uint32_t nowMs,
                          bool notifySubscribed,
                          int currentResistance,
                          uint16_t currentCadenceRpm,
                          uint32_t totalRevolutions) {
    int clampedRes = EchelonProtocol::clampResistance(currentResistance);

    // Quietly seed baseline resistance on connect so we do not fire an unsolicited 0xD2
    // during handshake, unless an explicit 0xB0/0xB1 notify is already pending.
    if (!_baselineSeeded && !_pendingResistanceNotify) {
        _lastSentResistance = clampedRes;
        _baselineSeeded = true;
    }

    if (notifySubscribed && (_pendingResistanceNotify || clampedRes != _lastSentResistance)) {
        notifyResistance(clampedRes);
    }

    if (!_streamingEnabled) {
        return;
    }

    if (nowMs - _lastTelemetryMs >= 1000U) {
        _lastTelemetryMs += 1000U;
        if (nowMs - _lastTelemetryMs >= 1000U) {
            _lastTelemetryMs = nowMs;
        }

        if (totalRevolutions < _segmentRevolutionsBase) {
            _segmentRevolutionsBase = totalRevolutions;
        }

        uint32_t totalElapsedMs = _accumulatedElapsedMs + (nowMs - _segmentStartMs);
        uint32_t elapsedSec32 = totalElapsedMs / 1000U;
        uint16_t elapsedSec = (elapsedSec32 > 0xFFFFU) ? 0xFFFFU : static_cast<uint16_t>(elapsedSec32);
        uint32_t sessionRevs = _accumulatedRevolutions + (totalRevolutions - _segmentRevolutionsBase);

        notifyWorkoutStatus(currentCadenceRpm, elapsedSec, sessionRevs);
        notifyResistance(clampedRes);
    }
}

// ============================================================================
// EchelonBLE (ESP32 NimBLE / Bluedroid GATT Adapter)
// ============================================================================

#ifdef ARDUINO

namespace {
constexpr const char* kEchelonAdvUuid     = "0bf669f0-45f2-11e7-9598-0800200c9a66";
constexpr const char* kEchelonServiceUuid = "0bf669f1-45f2-11e7-9598-0800200c9a66";
constexpr const char* kEchelonWriteUuid   = "0bf669f2-45f2-11e7-9598-0800200c9a66";
constexpr const char* kEchelonReadUuid    = "0bf669f3-45f2-11e7-9598-0800200c9a66";
constexpr const char* kEchelonNotifyUuid  = "0bf669f4-45f2-11e7-9598-0800200c9a66";
} // namespace

struct EchelonBLE::Impl : public BLEServerCallbacks,
                          public BLECharacteristicCallbacks,
                          public BleConnectionListener {
    BLEServer* pServer = nullptr;
    BLECharacteristic* pWriteChar = nullptr;
    BLECharacteristic* pReadChar = nullptr;
    BLECharacteristic* pNotifyChar = nullptr;

    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    bool deviceConnected = false;
    uint16_t activeClients = 0;
    int32_t echelonConnId = -1;
    bool readCharSubscribed = false;
    bool notifyCharSubscribed = false;
    uint32_t connGeneration = 0;

    // Pending event flags for loopTask logging (avoids Serial.printf on nimble_host)
    bool pendingConnectLog = false;
    bool pendingDisconnectLog = false;
    uint32_t notifyErrorCount = 0;
    int lastNotifyErrorStatus = 0;
    uint32_t lastNotifyErrorCode = 0;

    // Thread-safe fallback payload for GATT Read requests on 0x69f3 when unsubscribed
    uint8_t latestReadPayload[16] = {};
    size_t latestReadPayloadLen = 0;

    // loopTask-only tracking
    uint32_t observedConnGen = 0;
    bool sessionAttached = false;

    EchelonRxQueue rxQueue;

    void seedDefaultReadPayload(bool writeCharacteristicDirectly) {
        uint8_t defaultInfo[10];
        size_t len = EchelonProtocol::buildDeviceInfoResponse(defaultInfo);
        portENTER_CRITICAL(&mux);
        std::memcpy(latestReadPayload, defaultInfo, len);
        latestReadPayloadLen = len;
        portEXIT_CRITICAL(&mux);
        if (writeCharacteristicDirectly && pReadChar != nullptr) {
            pReadChar->setValue(defaultInfo, len);
        }
    }

    void onBleConnect(uint16_t connId) override {
        (void)connId;
        portENTER_CRITICAL(&mux);
        activeClients++;
        bool wasConnected = deviceConnected;
        deviceConnected = true;
        if (!wasConnected) {
#if defined(CONFIG_NIMBLE_ENABLED)
            readCharSubscribed = false;
            notifyCharSubscribed = false;
#else
            readCharSubscribed = true;
            notifyCharSubscribed = true;
#endif
            echelonConnId = -1;
            connGeneration++;
            rxQueue.clear();
            pendingConnectLog = true;
        }
        portEXIT_CRITICAL(&mux);
    }

    void onBleDisconnect(uint16_t connId) override {
        portENTER_CRITICAL(&mux);
        if (activeClients > 0) {
            activeClients--;
        }
        bool isEchelonClient = (echelonConnId >= 0 && static_cast<uint16_t>(echelonConnId) == connId);
        if (isEchelonClient || activeClients == 0) {
            echelonConnId = -1;
            readCharSubscribed = false;
            notifyCharSubscribed = false;
            connGeneration++;
            rxQueue.clear();
            if (activeClients == 0) {
                deviceConnected = false;
            }
            pendingDisconnectLog = true;
        }
        portEXIT_CRITICAL(&mux);
    }

#if defined(CONFIG_NIMBLE_ENABLED)
    void onConnect(BLEServer* server, ble_gap_conn_desc* desc) override {
        (void)server;
        onBleConnect(desc != nullptr ? desc->conn_handle : 0U);
    }

    void onDisconnect(BLEServer* server, ble_gap_conn_desc* desc) override {
        (void)server;
        onBleDisconnect(desc != nullptr ? desc->conn_handle : 0U);
    }

    void onSubscribe(BLECharacteristic* pCharacteristic, ble_gap_conn_desc* desc, uint16_t subValue) override {
        bool active = (subValue & 0x03U) != 0;
        portENTER_CRITICAL(&mux);
        if (active && desc != nullptr) {
            echelonConnId = static_cast<int32_t>(desc->conn_handle);
        }
        if (pCharacteristic == pReadChar) {
            readCharSubscribed = active;
        } else if (pCharacteristic == pNotifyChar) {
            notifyCharSubscribed = active;
        }
        portEXIT_CRITICAL(&mux);
    }

    void onWrite(BLECharacteristic* pCharacteristic, ble_gap_conn_desc* desc) override {
        String val = pCharacteristic->getValue();
        size_t len = val.length();
        const auto* raw = reinterpret_cast<const uint8_t*>(val.c_str());

        portENTER_CRITICAL(&mux);
        if (deviceConnected) {
            if (desc != nullptr) {
                echelonConnId = static_cast<int32_t>(desc->conn_handle);
            }
            rxQueue.push(raw, len);
        }
        portEXIT_CRITICAL(&mux);
    }
#else
    void onConnect(BLEServer* server) override {
        (void)server;
        onBleConnect(0U);
    }

    void onDisconnect(BLEServer* server) override {
        (void)server;
        onBleDisconnect(0U);
    }

    void onWrite(BLECharacteristic* pCharacteristic) override {
        String val = pCharacteristic->getValue();
        size_t len = val.length();
        const auto* raw = reinterpret_cast<const uint8_t*>(val.c_str());

        portENTER_CRITICAL(&mux);
        if (deviceConnected) {
            rxQueue.push(raw, len);
        }
        portEXIT_CRITICAL(&mux);
    }
#endif

    void onRead(BLECharacteristic* pCharacteristic) override {
        if (pCharacteristic != pReadChar) {
            return;
        }
        // Synchronously stage the latest stored response on nimble_host right before
        // NimBLE copies m_value into the ATT Read Response mbuf (only when not notifying 0x69f3).
        uint8_t localBuf[16];
        size_t localLen = 0;
        bool shouldStage = false;
        portENTER_CRITICAL(&mux);
        if (!readCharSubscribed && latestReadPayloadLen > 0) {
            localLen = latestReadPayloadLen;
            std::memcpy(localBuf, latestReadPayload, localLen);
            shouldStage = true;
        }
        portEXIT_CRITICAL(&mux);

        if (shouldStage) {
            pCharacteristic->setValue(localBuf, localLen);
        }
    }

    void onStatus(BLECharacteristic* pCharacteristic, Status s, uint32_t code) override {
        (void)pCharacteristic;
        if (s == Status::SUCCESS_NOTIFY || s == Status::SUCCESS_INDICATE) {
            return;
        }
        portENTER_CRITICAL(&mux);
        notifyErrorCount++;
        lastNotifyErrorStatus = static_cast<int>(s);
        lastNotifyErrorCode = code;
        portEXIT_CRITICAL(&mux);
    }

    void registerServices(BLEServer* server) {
        pServer = server;

        // 1. Create the Advertising Service (0x69f0) so the tablet discovers the bike
        BLEService* pAdvService = pServer->createService(kEchelonAdvUuid);
        pAdvService->start();

        // 2. Create the Primary Communication Service (0x69f1)
        BLEService* pCommService = pServer->createService(kEchelonServiceUuid);

        pWriteChar = pCommService->createCharacteristic(
            kEchelonWriteUuid,
            BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
        );
        pWriteChar->setCallbacks(this);

        pReadChar = pCommService->createCharacteristic(
            kEchelonReadUuid,
            BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
        );
        pReadChar->setCallbacks(this);
#if !defined(CONFIG_NIMBLE_ENABLED)
        pReadChar->addDescriptor(new BLE2902());
#endif
        seedDefaultReadPayload(true);

        pNotifyChar = pCommService->createCharacteristic(
            kEchelonNotifyUuid,
            BLECharacteristic::PROPERTY_NOTIFY
        );
        pNotifyChar->setCallbacks(this);
#if !defined(CONFIG_NIMBLE_ENABLED)
        pNotifyChar->addDescriptor(new BLE2902());
#endif

        pCommService->start();
    }
};

EchelonBLE::EchelonBLE(const char* deviceName)
    : _deviceName(deviceName),
      _impl(new Impl()) {
    _session.setTransports(
        // ResponseFn (0xA1-0xA5 responses)
        [this](const uint8_t* payload, size_t len, const char* label) {
            if (!_impl || !_impl->pReadChar) return;

            bool connected = false;
            bool readSub = false;
            bool notifySub = false;
            portENTER_CRITICAL(&_impl->mux);
            connected = _impl->deviceConnected;
            readSub = _impl->readCharSubscribed;
            notifySub = _impl->notifyCharSubscribed;
            if (len <= sizeof(_impl->latestReadPayload)) {
                std::memcpy(_impl->latestReadPayload, payload, len);
                _impl->latestReadPayloadLen = len;
            }
            portEXIT_CRITICAL(&_impl->mux);

            if (!connected) return;

            const char* dirTag = "TX-STORED";
            const char* charTag = "0x69f3 (no notify subscriber)";
            if (readSub) {
                _impl->pReadChar->setValue(const_cast<uint8_t*>(payload), len);
                _impl->pReadChar->notify();
                dirTag = "TX";
                charTag = "0x69f3 (Read/ACK)";
            } else if (notifySub && _impl->pNotifyChar) {
                _impl->pNotifyChar->setValue(const_cast<uint8_t*>(payload), len);
                _impl->pNotifyChar->notify();
                dirTag = "TX";
                charTag = "0x69f4 (Notify fallback)";
            }

            if (serialLogMenu().shouldLog(LogCategory::Ble)) {
                char line[320];
                EchelonProtocol::formatHexPacket(line, sizeof(line), dirTag, charTag, payload, len, label);
                Serial.println(line);
            }
        },
        // NotifyFn (0xD0-0xD2 notifications)
        [this](const uint8_t* payload, size_t len, const char* label) -> bool {
            if (!_impl || !_impl->pNotifyChar) return false;

            bool canNotify = false;
            portENTER_CRITICAL(&_impl->mux);
            canNotify = _impl->deviceConnected && _impl->notifyCharSubscribed;
            portEXIT_CRITICAL(&_impl->mux);

            if (!canNotify) {
                return false;
            }

            _impl->pNotifyChar->setValue(const_cast<uint8_t*>(payload), len);
            _impl->pNotifyChar->notify();

            if (serialLogMenu().shouldLog(LogCategory::Ble)) {
                char line[320];
                EchelonProtocol::formatHexPacket(line, sizeof(line), "TX", "0x69f4 (Notify)", payload, len, label);
                Serial.println(line);
            }
            return true;
        },
        // LogFn (single-call Serial.println on loopTask)
        [](const char* line) {
            Serial.println(line);
        });
}

EchelonBLE::~EchelonBLE() {
    delete _impl;
    _impl = nullptr;
}

void EchelonBLE::begin() {
    BLEDevice::init(_deviceName);
    BLEServer* pServer = BLEDevice::createServer();
    pServer->setCallbacks(_impl);
    pServer->advertiseOnDisconnect(true);

    _impl->registerServices(pServer);

    // Start Echelon-only advertising when used standalone
    BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(kEchelonAdvUuid);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06);
    pAdvertising->setMaxPreferred(0x18);
    BLEDevice::startAdvertising();

    Serial.printf("[BLE] Advertising as '%s'\n", _deviceName);
}

void EchelonBLE::begin(BleServerManager& serverManager) {
    if (!_impl || serverManager.getServer() == nullptr) {
        return;
    }
    serverManager.addListener(_impl);
    _impl->registerServices(serverManager.getServer());
    Serial.println("[EchelonBLE] Registered 0x69f0/0x69f1 services on shared BLE server");
}

void EchelonBLE::onTargetResistanceChanged(ResistanceCallback cb) {
    _session.onTargetResistanceChanged(cb);
}

void EchelonBLE::onLedCommand(LedCommandCallback cb) {
    _session.onLedCommand(cb);
}

void EchelonBLE::onLedReset(LedResetCallback cb) {
    _session.onLedReset(cb);
}

bool EchelonBLE::isConnected() const {
    if (!_impl) return false;
    portENTER_CRITICAL(&_impl->mux);
    bool connected = _impl->deviceConnected;
    portEXIT_CRITICAL(&_impl->mux);
    return connected;
}

void EchelonBLE::notifyResistance(int level) {
    _session.notifyResistance(level);
}

void EchelonBLE::notifyWorkoutStatus(uint16_t rpm, uint16_t elapsedSeconds, uint32_t revolutions) {
    _session.notifyWorkoutStatus(rpm, elapsedSeconds, revolutions);
}

void EchelonBLE::update(int currentResistance, uint16_t currentCadenceRpm, uint32_t totalRevolutions) {
    if (!_impl) return;

    bool connected = false;
    bool notifySub = false;
    uint32_t connGen = 0;
    bool logConnect = false;
    bool logDisconnect = false;
    uint32_t droppedRx = 0;
    uint32_t notifyErrors = 0;
    int lastErrStatus = 0;
    uint32_t lastErrCode = 0;

    portENTER_CRITICAL(&_impl->mux);
    connected = _impl->deviceConnected;
    notifySub = _impl->notifyCharSubscribed;
    connGen = _impl->connGeneration;
    logConnect = _impl->pendingConnectLog;
    _impl->pendingConnectLog = false;
    logDisconnect = _impl->pendingDisconnectLog;
    _impl->pendingDisconnectLog = false;
    droppedRx = _impl->rxQueue.takeDroppedCount();
    notifyErrors = _impl->notifyErrorCount;
    _impl->notifyErrorCount = 0;
    lastErrStatus = _impl->lastNotifyErrorStatus;
    lastErrCode = _impl->lastNotifyErrorCode;
    portEXIT_CRITICAL(&_impl->mux);

    const bool bleLogs = serialLogMenu().shouldLog(LogCategory::Ble);
    const bool pollLogs = serialLogMenu().shouldLog(LogCategory::BlePolls);
    _session.setBleLoggingEnabled(bleLogs);
    _session.setPollLoggingEnabled(pollLogs);

    if (bleLogs) {
        if (logDisconnect) {
            Serial.println("[BLE] Disconnected. Auto-restarting advertising...");
        }
        if (logConnect) {
            Serial.println("[BLE] Connected!");
        }
        if (droppedRx > 0) {
            Serial.printf("[BLE RX WARN] Dropped %lu malformed or overflow BLE write(s)\n",
                          static_cast<unsigned long>(droppedRx));
        }
        if (notifyErrors > 0) {
            Serial.printf("[BLE TX WARN] %lu notify error(s), last status=%d code=%lu\n",
                          static_cast<unsigned long>(notifyErrors),
                          lastErrStatus,
                          static_cast<unsigned long>(lastErrCode));
        }
    }

    if (!connected) {
        if (_impl->sessionAttached || _impl->observedConnGen != connGen) {
            _session.reset();
            _impl->seedDefaultReadPayload(true);
            _impl->observedConnGen = connGen;
            _impl->sessionAttached = false;
        }
        return;
    }

    if (!_impl->sessionAttached || _impl->observedConnGen != connGen) {
        _session.reset();
        _impl->seedDefaultReadPayload(false);
        _impl->observedConnGen = connGen;
        _impl->sessionAttached = true;
    }

    // Drain queued writes belonging only to the active connection generation
    EchelonRxQueue::Frame frame;
    while (true) {
        bool gotFrame = false;
        portENTER_CRITICAL(&_impl->mux);
        if (_impl->deviceConnected && _impl->connGeneration == connGen) {
            gotFrame = _impl->rxQueue.pop(frame);
        } else {
            _impl->rxQueue.clear();
        }
        portEXIT_CRITICAL(&_impl->mux);

        if (!gotFrame) {
            break;
        }

        _session.handleRxFrame(frame.data,
                               frame.len,
                               millis(),
                               currentResistance,
                               currentCadenceRpm,
                               totalRevolutions);
    }

    // Re-check connection and subscription state before periodic telemetry
    portENTER_CRITICAL(&_impl->mux);
    connected = _impl->deviceConnected && (_impl->connGeneration == connGen);
    notifySub = _impl->notifyCharSubscribed;
    portEXIT_CRITICAL(&_impl->mux);

    if (!connected) {
        return;
    }

    _session.tick(millis(), notifySub, currentResistance, currentCadenceRpm, totalRevolutions);
}

#else // !ARDUINO

struct EchelonBLE::Impl {};

EchelonBLE::EchelonBLE(const char* deviceName) : _deviceName(deviceName) {}
EchelonBLE::~EchelonBLE() = default;
void EchelonBLE::begin() { (void)_deviceName; }
void EchelonBLE::begin(BleServerManager& serverManager) { (void)serverManager; }
void EchelonBLE::update(int currentResistance, uint16_t currentCadenceRpm, uint32_t totalRevolutions) {
    (void)currentResistance;
    (void)currentCadenceRpm;
    (void)totalRevolutions;
}
void EchelonBLE::notifyResistance(int level) { _session.notifyResistance(level); }
void EchelonBLE::notifyWorkoutStatus(uint16_t rpm, uint16_t elapsedSeconds, uint32_t revolutions) {
    _session.notifyWorkoutStatus(rpm, elapsedSeconds, revolutions);
}
void EchelonBLE::onTargetResistanceChanged(ResistanceCallback cb) { _session.onTargetResistanceChanged(cb); }
void EchelonBLE::onLedCommand(LedCommandCallback cb) { _session.onLedCommand(cb); }
void EchelonBLE::onLedReset(LedResetCallback cb) { _session.onLedReset(cb); }
bool EchelonBLE::isConnected() const { return false; }

#endif // ARDUINO
