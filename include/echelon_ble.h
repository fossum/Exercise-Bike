#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

// Set to 0 to silence general BLE packet hex dumps on Serial
#ifndef ENABLE_BLE_PACKET_LOGS
#define ENABLE_BLE_PACKET_LOGS 1
#endif

// Set to 1 to also log periodic 0xA0 keepalive polls from the tablet (muted by default)
#ifndef ENABLE_BLE_POLL_LOGS
#define ENABLE_BLE_POLL_LOGS 0
#endif

namespace EchelonProtocol {

constexpr uint8_t kHeaderByte = 0xF0;
constexpr int kMinResistance = 1;
constexpr int kMaxResistance = 32;

constexpr uint8_t kControlStop = 0x00;
constexpr uint8_t kControlStart = 0x01;
constexpr uint8_t kControlPause = 0x02;

constexpr size_t kMaxFrameLen = 64;
constexpr size_t kRxQueueCapacity = 16;

int clampResistance(int level);
uint8_t computeChecksum(const uint8_t* data, size_t len);

// Validates 0xF0 header, minimum length (>=4), payload length byte (len == rx[2] + 4), and checksum
bool isValidFrame(const uint8_t* rx, size_t len);
bool isSetResistanceFrame(const uint8_t* rx, size_t len);

const char* cmdName(uint8_t cmd);

// Formats an entire BLE hex dump line into a single buffer so callers can emit one atomic log line
size_t formatHexPacket(char* out,
                       size_t outSize,
                       const char* dirTag,
                       const char* charTag,
                       const uint8_t* data,
                       size_t len,
                       const char* label = nullptr);

size_t buildDeviceInfoResponse(uint8_t out[10]);
size_t buildErrorLogResponse(uint8_t out[5]);
size_t buildResistanceRangeResponse(uint8_t out[6]);
size_t buildControlStateResponse(uint8_t state, uint8_t out[5]);
size_t buildResistanceResponse(int level, uint8_t out[5]);
size_t buildControlStateNotification(uint8_t state, uint8_t out[5]);
size_t buildResistanceNotification(int level, uint8_t out[5]);
size_t buildWorkoutStatusNotification(uint16_t rpm,
                                      uint16_t elapsedSeconds,
                                      uint32_t revolutions,
                                      uint8_t out[13]);

} // namespace EchelonProtocol

class EchelonRxQueue {
public:
    struct Frame {
        uint8_t data[EchelonProtocol::kMaxFrameLen] = {};
        size_t len = 0;
    };

    // Enqueues a frame; rejects empty or >kMaxFrameLen payloads without truncating,
    // and coalesces consecutive/pending 0xB1 resistance-setpoint frames so slider bursts
    // never tail-drop the latest target level.
    bool push(const uint8_t* data, size_t len);
    bool pop(Frame& out);
    void clear();

    size_t size() const { return _count; }
    uint32_t takeDroppedCount();

private:
    Frame _slots[EchelonProtocol::kRxQueueCapacity];
    size_t _head = 0;
    size_t _tail = 0;
    size_t _count = 0;
    uint32_t _droppedCount = 0;
};

// Platform-independent Echelon protocol & workout session engine (owned exclusively by loopTask)
class EchelonSession {
public:
    using ResponseFn = std::function<void(const uint8_t* data, size_t len, const char* label)>;
    using NotifyFn = std::function<bool(const uint8_t* data, size_t len, const char* label)>;
    using ResistanceCallback = std::function<void(int newLevel)>;
    using LedCommandCallback = std::function<void(const uint8_t* payload, size_t payloadLen)>;
    using LedResetCallback = std::function<void()>;
    using LogFn = std::function<void(const char* message)>;

    void setTransports(ResponseFn sendResponse, NotifyFn sendNotification, LogFn logLine = nullptr);
    void onTargetResistanceChanged(ResistanceCallback cb) { _resCallback = cb; }
    void onLedCommand(LedCommandCallback cb) { _ledCallback = cb; }
    void onLedReset(LedResetCallback cb) { _ledResetCallback = cb; }

    void reset();

    void handleRxFrame(const uint8_t* rx,
                       size_t len,
                       uint32_t nowMs,
                       int& currentResistance,
                       uint16_t currentCadenceRpm,
                       uint32_t totalRevolutions);

    void tick(uint32_t nowMs,
              bool notifySubscribed,
              int currentResistance,
              uint16_t currentCadenceRpm,
              uint32_t totalRevolutions);

    bool notifyResistance(int level);
    bool notifyWorkoutStatus(uint16_t rpm, uint16_t elapsedSeconds, uint32_t revolutions);

    uint8_t getControlState() const { return _controlState; }
    bool isStreamingEnabled() const { return _streamingEnabled; }
    int getLastSentResistance() const { return _lastSentResistance; }

    void setBleLoggingEnabled(bool enabled) { _bleLoggingEnabled = enabled; }
    bool isBleLoggingEnabled() const { return _bleLoggingEnabled; }
    void setPollLoggingEnabled(bool enabled) { _pollLoggingEnabled = enabled; }
    bool isPollLoggingEnabled() const { return _pollLoggingEnabled; }

private:
    uint8_t _controlState = EchelonProtocol::kControlStop;
    bool _streamingEnabled = false;
    bool _baselineSeeded = false;
    bool _pendingResistanceNotify = false;
    int _lastSentResistance = -1;
    bool _bleLoggingEnabled = (ENABLE_BLE_PACKET_LOGS != 0);
    bool _pollLoggingEnabled = (ENABLE_BLE_POLL_LOGS != 0);

    uint32_t _lastTelemetryMs = 0;
    uint32_t _segmentStartMs = 0;
    uint32_t _accumulatedElapsedMs = 0;
    uint32_t _segmentRevolutionsBase = 0;
    uint32_t _accumulatedRevolutions = 0;

    ResponseFn _sendResponse = nullptr;
    NotifyFn _sendNotification = nullptr;
    ResistanceCallback _resCallback = nullptr;
    LedCommandCallback _ledCallback = nullptr;
    LedResetCallback _ledResetCallback = nullptr;
    LogFn _logLine = nullptr;

    void emitLog(const char* line) const;
    void emitHexLog(const char* dirTag,
                    const char* charTag,
                    const uint8_t* data,
                    size_t len,
                    const char* label) const;
};

class BleServerManager;

class EchelonBLE {
public:
    using ResistanceCallback = EchelonSession::ResistanceCallback;
    using LedCommandCallback = EchelonSession::LedCommandCallback;
    using LedResetCallback = EchelonSession::LedResetCallback;

    explicit EchelonBLE(const char* deviceName = "ECHEX-5s-109843");
    ~EchelonBLE();

    EchelonBLE(const EchelonBLE&) = delete;
    EchelonBLE& operator=(const EchelonBLE&) = delete;

    // Standalone initialization (creates its own BLEServer and starts Echelon-only advertising)
    void begin();
    // Shared-server initialization (attaches 0x69f0/0x69f1 to an existing BleServerManager)
    void begin(BleServerManager& serverManager);
    void update(int currentResistance, uint16_t currentCadenceRpm, uint32_t totalRevolutions);
    void notifyResistance(int level);
    void notifyWorkoutStatus(uint16_t rpm, uint16_t elapsedSeconds, uint32_t revolutions);

    // Register a callback for when the tablet commands a new resistance level (1-32)
    void onTargetResistanceChanged(ResistanceCallback cb);
    // Register callbacks for Echelon 0x71 LED commands and session disconnect resets
    void onLedCommand(LedCommandCallback cb);
    void onLedReset(LedResetCallback cb);

    bool isConnected() const;
    bool isStreamingEnabled() const { return _session.isStreamingEnabled(); }

private:
    const char* _deviceName;
    EchelonSession _session;

    struct Impl;
    Impl* _impl = nullptr;
};
