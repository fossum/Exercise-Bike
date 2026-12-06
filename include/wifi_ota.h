#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

// Compile-time Wi-Fi OTA configuration validation and defaults.
// Both OTA_WIFI_SSID and OTA_WIFI_PASSWORD must be defined together to enable OTA.
// Omitting both compiles cleanly with OTA disabled (OTA_ENABLED=0).
#if defined(OTA_WIFI_SSID) && !defined(OTA_WIFI_PASSWORD)
#error "OTA_WIFI_PASSWORD must be defined when OTA_WIFI_SSID is set (use \"\" for open networks)."
#endif

#if !defined(OTA_WIFI_SSID) && defined(OTA_WIFI_PASSWORD)
#error "OTA_WIFI_SSID must be defined when OTA_WIFI_PASSWORD is set."
#endif

#ifndef OTA_ENABLED
#if defined(OTA_WIFI_SSID) && defined(OTA_WIFI_PASSWORD)
#define OTA_ENABLED 1
#else
#define OTA_ENABLED 0
#endif
#endif

#if OTA_ENABLED
#if !defined(OTA_WIFI_SSID) || !defined(OTA_WIFI_PASSWORD)
#error "OTA_ENABLED=1 requires both OTA_WIFI_SSID and OTA_WIFI_PASSWORD to be defined."
#endif
#endif

#ifndef OTA_HOSTNAME
#define OTA_HOSTNAME "exercise-bike"
#endif

#ifndef OTA_PORT
#define OTA_PORT 3232
#endif

#ifndef OTA_TIMEOUT_MS
#define OTA_TIMEOUT_MS 300000UL
#endif

#ifndef OTA_WIFI_CONNECT_TIMEOUT_MS
#define OTA_WIFI_CONNECT_TIMEOUT_MS 30000UL
#endif

namespace OtaConfigValidation {
#if OTA_ENABLED
static_assert(sizeof("" OTA_WIFI_SSID) > 1, "OTA_WIFI_SSID must be a non-empty string literal");
static_assert(sizeof("" OTA_WIFI_PASSWORD) >= 1, "OTA_WIFI_PASSWORD must be a string literal");
#endif
static_assert(sizeof("" OTA_HOSTNAME) > 1, "OTA_HOSTNAME must be a non-empty string literal");
constexpr long long kValidatedPort = (OTA_PORT);
static_assert(kValidatedPort >= 1 && kValidatedPort <= 65535, "OTA_PORT must be in 1..65535");
static_assert((OTA_TIMEOUT_MS) > 0, "OTA_TIMEOUT_MS must be > 0");
static_assert((OTA_WIFI_CONNECT_TIMEOUT_MS) > 0, "OTA_WIFI_CONNECT_TIMEOUT_MS must be > 0");
} // namespace OtaConfigValidation

class BleServerManager;

namespace OtaProtocol {

// Custom BLE Maintenance/OTA GATT Service UUIDs (not placed in legacy 31 B advertising PDUs)
constexpr const char* kServiceUuid     = "e5c4e100-45f2-11e7-9598-0800200c9a66";
constexpr const char* kControlCharUuid = "e5c4e101-45f2-11e7-9598-0800200c9a66";
constexpr const char* kStatusCharUuid  = "e5c4e102-45f2-11e7-9598-0800200c9a66";

constexpr size_t kMaxCmdLen = 16;
constexpr size_t kCmdQueueCapacity = 8;
constexpr size_t kMaxStatusLen = 96;
constexpr size_t kMaxErrorReasonLen = 32;

enum class Command {
    Invalid = 0,
    Start,
    Cancel
};

// Parses binary (0x01/0x00) or UTF-8 text ("START"/"1", "STOP"/"CANCEL"/"0", case-insensitive,
// trailing \r/\n trimmed) Control payloads.
Command parseCommand(const uint8_t* data, size_t len);

size_t formatIdleStatus(const char* lastError, char* out, size_t outSize);
size_t formatReadyStatus(const char* ip,
                         const char* hostname,
                         uint16_t port,
                         char* out,
                         size_t outSize);
size_t formatUpdatingStatus(uint8_t percent, char* out, size_t outSize);
size_t formatErrorStatus(const char* reason, char* out, size_t outSize);

} // namespace OtaProtocol

class OtaCmdQueue {
public:
    struct Entry {
        uint8_t data[OtaProtocol::kMaxCmdLen] = {};
        size_t len = 0;
    };

    bool push(const uint8_t* data, size_t len);
    bool pop(Entry& out);
    void clear();

    size_t size() const { return _count; }
    uint32_t takeDroppedCount();

private:
    Entry _slots[OtaProtocol::kCmdQueueCapacity];
    size_t _head = 0;
    size_t _tail = 0;
    size_t _count = 0;
    uint32_t _droppedCount = 0;
};

class OtaSession {
public:
    enum class State {
        Idle = 0,
        ConnectingWifi,
        Ready,
        Updating,
        Error
    };

    struct Config {
        const char* hostname = OTA_HOSTNAME;
        uint16_t port = static_cast<uint16_t>(OTA_PORT);
        uint32_t timeoutMs = static_cast<uint32_t>(OTA_TIMEOUT_MS);
        uint32_t wifiConnectTimeoutMs = static_cast<uint32_t>(OTA_WIFI_CONNECT_TIMEOUT_MS);
    };

    struct Transports {
        std::function<void()> startWifi = nullptr;
        std::function<void()> stopWifi = nullptr;
        std::function<bool()> isWifiConnected = nullptr;
        std::function<void(char* buf, size_t bufSize)> getLocalIp = nullptr;
        std::function<void()> startOta = nullptr;
        std::function<void()> handleOta = nullptr;
        std::function<void()> stopOta = nullptr;
        std::function<void(const char* status)> notifyStatus = nullptr;
        std::function<void()> onEnterOta = nullptr;
        std::function<void()> onExitOta = nullptr;
        std::function<void(const char* message)> logLine = nullptr;
    };

    OtaSession();
    explicit OtaSession(const Config& config);

    void setTransports(const Transports& transports);
    void setConfig(const Config& config) { _config = config; }
    const Config& getConfig() const { return _config; }

    void handleControlWrite(const uint8_t* data, size_t len, uint32_t nowMs);
    void tick(uint32_t nowMs);

    // BLE disconnects do not cancel an active OTA session.
    void onBleDisconnect();

    // ArduinoOTA lifecycle hooks (invoked on loopTask)
    void onOtaStart();
    void onOtaProgress(uint32_t progress, uint32_t total);
    void onOtaEnd();
    void onOtaError(const char* reason);

    State getState() const { return _state; }
    bool isActive() const {
        return _state == State::ConnectingWifi ||
               _state == State::Ready ||
               _state == State::Updating;
    }
    const char* getStatusText() const { return _statusText; }
    const char* getLastError() const { return _lastError; }

private:
    Config _config;
    Transports _transports;
    State _state = State::Idle;
    bool _otaStarted = false;
    uint32_t _stateEnteredMs = 0;
    uint8_t _nextProgressPct = 10U;
    char _statusText[OtaProtocol::kMaxStatusLen] = "IDLE";
    char _lastError[OtaProtocol::kMaxErrorReasonLen] = {};

    void publishStatus(const char* text);
    void emitLog(const char* msg) const;
    void teardownToIdle(const char* errorReason);
};

class WifiOta {
public:
    using LifecycleCallback = std::function<void()>;

    WifiOta();
    ~WifiOta();

    WifiOta(const WifiOta&) = delete;
    WifiOta& operator=(const WifiOta&) = delete;

    void onEnterOta(LifecycleCallback cb);
    void onExitOta(LifecycleCallback cb);
    void onOtaProgress(LifecycleCallback cb);

    void begin(BleServerManager& serverManager);
    void update();

    bool isActive() const;
    bool isEnabled() const;
    OtaSession::State getState() const;
    const char* getStatusText() const;
    const char* getLastError() const;

private:
    OtaSession _session;
    LifecycleCallback _enterCallback = nullptr;
    LifecycleCallback _exitCallback = nullptr;
    LifecycleCallback _progressCallback = nullptr;

    struct Impl;
    Impl* _impl = nullptr;
};
