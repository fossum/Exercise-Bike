#include "wifi_ota.h"
#include "ble_server_manager.h"

#include <cctype>
#include <cstdio>
#include <cstring>

#if defined(ARDUINO) && OTA_ENABLED
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <BLECharacteristic.h>
#include <BLEServer.h>
#include <BLEService.h>
#include <BLEUUID.h>
#include <WiFi.h>
#if !defined(CONFIG_NIMBLE_ENABLED)
#include <BLE2902.h>
#endif
#endif

namespace OtaProtocol {

namespace {
bool equalsIgnoreCaseAscii(const char* a, size_t lenA, const char* literalB) {
    size_t lenB = std::strlen(literalB);
    if (lenA != lenB) {
        return false;
    }
    for (size_t i = 0; i < lenA; i++) {
        char ca = static_cast<char>(std::toupper(static_cast<unsigned char>(a[i])));
        char cb = static_cast<char>(std::toupper(static_cast<unsigned char>(literalB[i])));
        if (ca != cb) {
            return false;
        }
    }
    return true;
}

size_t writeFormatted(char* out, size_t outSize, const char* text) {
    if (out == nullptr || outSize == 0) {
        return 0;
    }
    int n = std::snprintf(out, outSize, "%s", text != nullptr ? text : "");
    if (n < 0) {
        out[0] = '\0';
        return 0;
    }
    size_t written = static_cast<size_t>(n);
    return (written >= outSize) ? (outSize - 1U) : written;
}
} // namespace

Command parseCommand(const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0 || len > kMaxCmdLen) {
        return Command::Invalid;
    }

    if (len == 1U) {
        if (data[0] == 0x01U || data[0] == static_cast<uint8_t>('1')) {
            return Command::Start;
        }
        if (data[0] == 0x00U || data[0] == static_cast<uint8_t>('0')) {
            return Command::Cancel;
        }
        return Command::Invalid;
    }

    size_t trimmedLen = len;
    while (trimmedLen > 0U &&
           (data[trimmedLen - 1U] == static_cast<uint8_t>('\r') ||
            data[trimmedLen - 1U] == static_cast<uint8_t>('\n'))) {
        trimmedLen--;
    }

    if (trimmedLen == 0U) {
        return Command::Invalid;
    }

    const char* str = reinterpret_cast<const char*>(data);
    if (equalsIgnoreCaseAscii(str, trimmedLen, "START") ||
        equalsIgnoreCaseAscii(str, trimmedLen, "1")) {
        return Command::Start;
    }
    if (equalsIgnoreCaseAscii(str, trimmedLen, "STOP") ||
        equalsIgnoreCaseAscii(str, trimmedLen, "CANCEL") ||
        equalsIgnoreCaseAscii(str, trimmedLen, "0")) {
        return Command::Cancel;
    }

    return Command::Invalid;
}

size_t formatIdleStatus(const char* lastError, char* out, size_t outSize) {
    if (out == nullptr || outSize == 0) {
        return 0;
    }
    if (lastError == nullptr || lastError[0] == '\0') {
        return writeFormatted(out, outSize, "IDLE");
    }
    int n = std::snprintf(out, outSize, "IDLE (err: %s)", lastError);
    if (n < 0) {
        out[0] = '\0';
        return 0;
    }
    size_t written = static_cast<size_t>(n);
    return (written >= outSize) ? (outSize - 1U) : written;
}

size_t formatReadyStatus(const char* ip,
                         const char* hostname,
                         uint16_t port,
                         char* out,
                         size_t outSize) {
    if (out == nullptr || outSize == 0) {
        return 0;
    }
    const char* safeIp = (ip != nullptr && ip[0] != '\0') ? ip : "0.0.0.0";
    const char* safeHost = (hostname != nullptr && hostname[0] != '\0') ? hostname : "exercise-bike";
    int n = std::snprintf(out, outSize, "READY %s %s.local:%u",
                          safeIp, safeHost, static_cast<unsigned>(port));
    if (n < 0) {
        out[0] = '\0';
        return 0;
    }
    size_t written = static_cast<size_t>(n);
    return (written >= outSize) ? (outSize - 1U) : written;
}

size_t formatUpdatingStatus(uint8_t percent, char* out, size_t outSize) {
    if (out == nullptr || outSize == 0) {
        return 0;
    }
    uint8_t clampedPct = (percent > 100U) ? 100U : percent;
    int n = std::snprintf(out, outSize, "UPDATING %u%%", static_cast<unsigned>(clampedPct));
    if (n < 0) {
        out[0] = '\0';
        return 0;
    }
    size_t written = static_cast<size_t>(n);
    return (written >= outSize) ? (outSize - 1U) : written;
}

size_t formatErrorStatus(const char* reason, char* out, size_t outSize) {
    if (out == nullptr || outSize == 0) {
        return 0;
    }
    const char* safeReason = (reason != nullptr && reason[0] != '\0') ? reason : "unknown";
    int n = std::snprintf(out, outSize, "ERROR %s", safeReason);
    if (n < 0) {
        out[0] = '\0';
        return 0;
    }
    size_t written = static_cast<size_t>(n);
    return (written >= outSize) ? (outSize - 1U) : written;
}

} // namespace OtaProtocol

// ============================================================================
// OtaCmdQueue
// ============================================================================

bool OtaCmdQueue::push(const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0 || len > OtaProtocol::kMaxCmdLen) {
        _droppedCount++;
        return false;
    }
    if (_count >= OtaProtocol::kCmdQueueCapacity) {
        _droppedCount++;
        return false;
    }

    Entry& slot = _slots[_tail];
    std::memcpy(slot.data, data, len);
    slot.len = len;
    _tail = (_tail + 1U) % OtaProtocol::kCmdQueueCapacity;
    _count++;
    return true;
}

bool OtaCmdQueue::pop(Entry& out) {
    if (_count == 0) {
        return false;
    }
    out = _slots[_head];
    _head = (_head + 1U) % OtaProtocol::kCmdQueueCapacity;
    _count--;
    return true;
}

void OtaCmdQueue::clear() {
    _head = 0;
    _tail = 0;
    _count = 0;
}

uint32_t OtaCmdQueue::takeDroppedCount() {
    uint32_t dropped = _droppedCount;
    _droppedCount = 0;
    return dropped;
}

// ============================================================================
// OtaSession
// ============================================================================

OtaSession::OtaSession() : OtaSession(Config{}) {}

OtaSession::OtaSession(const Config& config) : _config(config) {
    OtaProtocol::formatIdleStatus(nullptr, _statusText, sizeof(_statusText));
}

void OtaSession::setTransports(const Transports& transports) {
    _transports = transports;
}

void OtaSession::publishStatus(const char* text) {
    if (text == nullptr) {
        return;
    }
    std::snprintf(_statusText, sizeof(_statusText), "%s", text);
    if (_transports.notifyStatus) {
        _transports.notifyStatus(_statusText);
    }
}

void OtaSession::emitLog(const char* msg) const {
    if (_transports.logLine && msg != nullptr) {
        _transports.logLine(msg);
    }
}

void OtaSession::teardownToIdle(const char* errorReason) {
    if (errorReason != nullptr && errorReason[0] != '\0') {
        std::snprintf(_lastError, sizeof(_lastError), "%s", errorReason);
        _state = State::Error;

        char errBuf[OtaProtocol::kMaxStatusLen];
        OtaProtocol::formatErrorStatus(_lastError, errBuf, sizeof(errBuf));
        publishStatus(errBuf);

        char logBuf[96];
        std::snprintf(logBuf, sizeof(logBuf), "[OTA] Error: %s", _lastError);
        emitLog(logBuf);
    } else {
        _lastError[0] = '\0';
    }

    if (_otaStarted) {
        _otaStarted = false;
        if (_transports.stopOta) {
            _transports.stopOta();
        }
    }
    if (_transports.stopWifi) {
        _transports.stopWifi();
    }

    _state = State::Idle;
    _nextProgressPct = 10U;

    char idleBuf[OtaProtocol::kMaxStatusLen];
    OtaProtocol::formatIdleStatus(_lastError, idleBuf, sizeof(idleBuf));
    publishStatus(idleBuf);

    if (_transports.onExitOta) {
        _transports.onExitOta();
    }
}

void OtaSession::handleControlWrite(const uint8_t* data, size_t len, uint32_t nowMs) {
    OtaProtocol::Command cmd = OtaProtocol::parseCommand(data, len);
    if (cmd == OtaProtocol::Command::Invalid) {
        return;
    }

    if (cmd == OtaProtocol::Command::Start) {
        if (_state != State::Idle) {
            return;
        }
        _lastError[0] = '\0';
        _otaStarted = false;
        _state = State::ConnectingWifi;
        _stateEnteredMs = nowMs;
        _nextProgressPct = 10U;

        if (_transports.onEnterOta) {
            _transports.onEnterOta();
        }
        publishStatus("CONNECTING");
        emitLog("[OTA] Starting Wi-Fi connection for OTA...");
        if (_transports.startWifi) {
            _transports.startWifi();
        }
        return;
    }

    // Command::Cancel
    if (_state == State::ConnectingWifi || _state == State::Ready) {
        emitLog("[OTA] Cancelled via BLE command; turning Wi-Fi off.");
        teardownToIdle(nullptr);
    }
}

void OtaSession::tick(uint32_t nowMs) {
    if (_state == State::ConnectingWifi) {
        bool connected = _transports.isWifiConnected && _transports.isWifiConnected();
        if (connected) {
            char ipBuf[48] = "0.0.0.0";
            if (_transports.getLocalIp) {
                _transports.getLocalIp(ipBuf, sizeof(ipBuf));
            }
            if (_transports.startOta) {
                _transports.startOta();
            }
            _otaStarted = true;
            _state = State::Ready;
            _stateEnteredMs = nowMs;

            char readyBuf[OtaProtocol::kMaxStatusLen];
            OtaProtocol::formatReadyStatus(ipBuf, _config.hostname, _config.port,
                                           readyBuf, sizeof(readyBuf));
            publishStatus(readyBuf);

            char logBuf[128];
            std::snprintf(logBuf, sizeof(logBuf), "[OTA] %s", readyBuf);
            emitLog(logBuf);
            return;
        }

        if (nowMs - _stateEnteredMs >= _config.wifiConnectTimeoutMs) {
            teardownToIdle("wifi_timeout");
        }
        return;
    }

    if (_state == State::Ready) {
        if (_transports.handleOta) {
            _transports.handleOta();
        }
        // handleOta() may synchronously trigger onOtaStart()/onOtaError() and change state.
        if (_state != State::Ready) {
            return;
        }
        if (nowMs - _stateEnteredMs >= _config.timeoutMs) {
            emitLog("[OTA] Ready inactivity timeout elapsed; turning Wi-Fi off.");
            teardownToIdle(nullptr);
        }
    }
}

void OtaSession::onBleDisconnect() {
    // OTA persists across BLE disconnects so the user can switch devices to push firmware.
}

void OtaSession::onOtaStart() {
    if (_state != State::Ready) {
        return;
    }
    _state = State::Updating;
    _nextProgressPct = 10U;

    char buf[OtaProtocol::kMaxStatusLen];
    OtaProtocol::formatUpdatingStatus(0U, buf, sizeof(buf));
    publishStatus(buf);
    emitLog("[OTA] Firmware upload started (0%)");
}

void OtaSession::onOtaProgress(uint32_t progress, uint32_t total) {
    if (_state != State::Updating || total == 0U) {
        return;
    }
    uint8_t pct = (progress >= total)
                      ? 100U
                      : static_cast<uint8_t>((static_cast<uint64_t>(progress) * 100ULL) / total);
    if (pct < _nextProgressPct) {
        return;
    }

    _nextProgressPct = (pct >= 100U)
                           ? 101U
                           : static_cast<uint8_t>(((pct / 10U) + 1U) * 10U);

    char buf[OtaProtocol::kMaxStatusLen];
    OtaProtocol::formatUpdatingStatus(pct, buf, sizeof(buf));
    publishStatus(buf);

    char logBuf[48];
    std::snprintf(logBuf, sizeof(logBuf), "[OTA] Progress: %u%%", static_cast<unsigned>(pct));
    emitLog(logBuf);
}

void OtaSession::onOtaEnd() {
    if (_state != State::Updating) {
        return;
    }
    if (_nextProgressPct <= 100U) {
        _nextProgressPct = 101U;
        char buf[OtaProtocol::kMaxStatusLen];
        OtaProtocol::formatUpdatingStatus(100U, buf, sizeof(buf));
        publishStatus(buf);
    }
    emitLog("[OTA] Firmware upload complete (100%); rebooting...");
}

void OtaSession::onOtaError(const char* reason) {
    if (!isActive()) {
        return;
    }
    const char* safeReason = (reason != nullptr && reason[0] != '\0') ? reason : "unknown";
    teardownToIdle(safeReason);
}

// ============================================================================
// WifiOta Adapter
// ============================================================================

#if !defined(ARDUINO) || !OTA_ENABLED

struct WifiOta::Impl {};

WifiOta::WifiOta() = default;
WifiOta::~WifiOta() = default;

void WifiOta::onEnterOta(LifecycleCallback cb) {
    _enterCallback = cb;
}

void WifiOta::onExitOta(LifecycleCallback cb) {
    _exitCallback = cb;
}

void WifiOta::onOtaProgress(LifecycleCallback cb) {
    _progressCallback = cb;
}

void WifiOta::begin(BleServerManager& serverManager) {
    (void)serverManager;
}

void WifiOta::update() {}

bool WifiOta::isActive() const {
    return false;
}

bool WifiOta::isEnabled() const {
    return OTA_ENABLED != 0;
}

OtaSession::State WifiOta::getState() const {
    return OtaSession::State::Idle;
}

const char* WifiOta::getStatusText() const {
    return "IDLE";
}

const char* WifiOta::getLastError() const {
    return "";
}

#else // defined(ARDUINO) && OTA_ENABLED

namespace {
const char* otaErrorToReason(ota_error_t err) {
    switch (err) {
        case OTA_AUTH_ERROR:    return "auth_error";
        case OTA_BEGIN_ERROR:   return "begin_error";
        case OTA_CONNECT_ERROR: return "connect_error";
        case OTA_RECEIVE_ERROR: return "receive_error";
        case OTA_END_ERROR:     return "end_error";
        default:                return "unknown_error";
    }
}
} // namespace

struct WifiOta::Impl : public BLECharacteristicCallbacks,
                       public BleConnectionListener {
    BLECharacteristic* pControlChar = nullptr;
    BLECharacteristic* pStatusChar = nullptr;

    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    OtaCmdQueue cmdQueue;
    uint16_t activeClients = 0;
    uint16_t statusSubCount = 0;

    bool otaCallbacksRegistered = false;
    bool hasPendingOtaError = false;
    char pendingOtaError[OtaProtocol::kMaxErrorReasonLen] = {};

    void onBleConnect(uint16_t connId) override {
        (void)connId;
        portENTER_CRITICAL(&mux);
        activeClients++;
#if !defined(CONFIG_NIMBLE_ENABLED)
        statusSubCount = 1;
#endif
        portEXIT_CRITICAL(&mux);
    }

    void onBleDisconnect(uint16_t connId) override {
        (void)connId;
        portENTER_CRITICAL(&mux);
        if (activeClients > 0) {
            activeClients--;
        }
        if (activeClients == 0) {
            statusSubCount = 0;
        }
        portEXIT_CRITICAL(&mux);
    }

#if defined(CONFIG_NIMBLE_ENABLED)
    void onSubscribe(BLECharacteristic* pCharacteristic,
                     ble_gap_conn_desc* desc,
                     uint16_t subValue) override {
        (void)desc;
        if (pCharacteristic != pStatusChar) {
            return;
        }
        bool active = (subValue & 0x03U) != 0;
        portENTER_CRITICAL(&mux);
        if (active) {
            statusSubCount++;
        } else if (statusSubCount > 0) {
            statusSubCount--;
        }
        portEXIT_CRITICAL(&mux);
    }

    void onWrite(BLECharacteristic* pCharacteristic, ble_gap_conn_desc* desc) override {
        (void)desc;
        if (pCharacteristic != pControlChar) {
            return;
        }
        String val = pCharacteristic->getValue();
        portENTER_CRITICAL(&mux);
        cmdQueue.push(reinterpret_cast<const uint8_t*>(val.c_str()), val.length());
        portEXIT_CRITICAL(&mux);
    }
#else
    void onWrite(BLECharacteristic* pCharacteristic) override {
        if (pCharacteristic != pControlChar) {
            return;
        }
        String val = pCharacteristic->getValue();
        portENTER_CRITICAL(&mux);
        cmdQueue.push(reinterpret_cast<const uint8_t*>(val.c_str()), val.length());
        portEXIT_CRITICAL(&mux);
    }
#endif
};

WifiOta::WifiOta() : _impl(new Impl()) {
    OtaSession::Transports transports;
    transports.startWifi = []() {
        WiFi.persistent(false);
        WiFi.mode(WIFI_STA);
        WiFi.setSleep(true);
        WiFi.setHostname(OTA_HOSTNAME);
        WiFi.begin(OTA_WIFI_SSID, OTA_WIFI_PASSWORD);
    };
    transports.stopWifi = []() {
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    };
    transports.isWifiConnected = []() {
        return WiFi.status() == WL_CONNECTED;
    };
    transports.getLocalIp = [](char* buf, size_t bufSize) {
        if (buf == nullptr || bufSize == 0) {
            return;
        }
        IPAddress ip = WiFi.localIP();
        std::snprintf(buf, bufSize, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
    };
    transports.startOta = [this]() {
        if (_impl && !_impl->otaCallbacksRegistered) {
            _impl->otaCallbacksRegistered = true;
            ArduinoOTA.onStart([this]() {
                _session.onOtaStart();
                if (_progressCallback) {
                    _progressCallback();
                }
            });
            ArduinoOTA.onProgress([this](unsigned int progress, unsigned int total) {
                _session.onOtaProgress(static_cast<uint32_t>(progress),
                                       static_cast<uint32_t>(total));
                if (_progressCallback) {
                    _progressCallback();
                }
            });
            ArduinoOTA.onEnd([this]() {
                _session.onOtaEnd();
            });
            ArduinoOTA.onError([this](ota_error_t err) {
                const char* reason = otaErrorToReason(err);
                Serial.printf("[OTA] ArduinoOTA error (%d): %s\n", static_cast<int>(err), reason);
                if (_impl) {
                    std::snprintf(_impl->pendingOtaError,
                                  sizeof(_impl->pendingOtaError),
                                  "%s",
                                  reason);
                    _impl->hasPendingOtaError = true;
                }
            });
        }
        if (_impl) {
            _impl->hasPendingOtaError = false;
            _impl->pendingOtaError[0] = '\0';
        }
        ArduinoOTA.setHostname(OTA_HOSTNAME);
        ArduinoOTA.setPort(static_cast<uint16_t>(OTA_PORT));
        ArduinoOTA.setMdnsEnabled(true);
        ArduinoOTA.setRebootOnSuccess(true);
        ArduinoOTA.begin();
    };
    transports.handleOta = [this]() {
        ArduinoOTA.handle();
        if (_impl && _impl->hasPendingOtaError) {
            char reason[OtaProtocol::kMaxErrorReasonLen];
            std::snprintf(reason, sizeof(reason), "%s", _impl->pendingOtaError);
            _impl->hasPendingOtaError = false;
            _impl->pendingOtaError[0] = '\0';
            _session.onOtaError(reason);
        }
    };
    transports.stopOta = []() {
        ArduinoOTA.end();
    };
    transports.notifyStatus = [this](const char* status) {
        if (!_impl || !_impl->pStatusChar || status == nullptr) {
            return;
        }
        _impl->pStatusChar->setValue(reinterpret_cast<const uint8_t*>(status),
                                     std::strlen(status));
        bool canNotify = false;
        portENTER_CRITICAL(&_impl->mux);
        canNotify = (_impl->activeClients > 0 && _impl->statusSubCount > 0);
        portEXIT_CRITICAL(&_impl->mux);
        if (canNotify) {
            _impl->pStatusChar->notify();
        }
    };
    transports.onEnterOta = [this]() {
        if (_enterCallback) {
            _enterCallback();
        }
    };
    transports.onExitOta = [this]() {
        if (_exitCallback) {
            _exitCallback();
        }
    };
    transports.logLine = [](const char* msg) {
        Serial.println(msg);
    };
    _session.setTransports(transports);
}

WifiOta::~WifiOta() {
    delete _impl;
    _impl = nullptr;
}

void WifiOta::onEnterOta(LifecycleCallback cb) {
    _enterCallback = cb;
}

void WifiOta::onExitOta(LifecycleCallback cb) {
    _exitCallback = cb;
}

void WifiOta::onOtaProgress(LifecycleCallback cb) {
    _progressCallback = cb;
}

void WifiOta::begin(BleServerManager& serverManager) {
    if (!_impl || serverManager.getServer() == nullptr) {
        return;
    }

    BLEServer* pServer = serverManager.getServer();
    if (!serverManager.addListener(_impl)) {
        Serial.println("[OTA] Warning: failed to register BLE connection listener");
    }

    BLEService* pService = pServer->createService(BLEUUID(OtaProtocol::kServiceUuid));

    _impl->pControlChar = pService->createCharacteristic(
        BLEUUID(OtaProtocol::kControlCharUuid),
        BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
    _impl->pControlChar->setCallbacks(_impl);

    _impl->pStatusChar = pService->createCharacteristic(
        BLEUUID(OtaProtocol::kStatusCharUuid),
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    _impl->pStatusChar->setCallbacks(_impl);
#if !defined(CONFIG_NIMBLE_ENABLED)
    _impl->pStatusChar->addDescriptor(new BLE2902());
#endif
    const char* initialStatus = _session.getStatusText();
    _impl->pStatusChar->setValue(reinterpret_cast<const uint8_t*>(initialStatus),
                                 std::strlen(initialStatus));

    pService->start();

    Serial.printf("[OTA] Registered BLE Maintenance/OTA service (%s.local:%u, Wi-Fi off until triggered)\n",
                  OTA_HOSTNAME,
                  static_cast<unsigned>(OTA_PORT));
}

void WifiOta::update() {
    if (!_impl) {
        return;
    }

    OtaCmdQueue::Entry cmds[OtaProtocol::kCmdQueueCapacity];
    size_t cmdCount = 0;
    uint32_t dropped = 0;

    portENTER_CRITICAL(&_impl->mux);
    while (cmdCount < OtaProtocol::kCmdQueueCapacity && _impl->cmdQueue.pop(cmds[cmdCount])) {
        cmdCount++;
    }
    dropped = _impl->cmdQueue.takeDroppedCount();
    portEXIT_CRITICAL(&_impl->mux);

    if (dropped > 0U) {
        Serial.printf("[OTA] Warning: dropped %u queued BLE OTA command(s)\n",
                      static_cast<unsigned>(dropped));
    }

    uint32_t nowMs = millis();
    for (size_t i = 0; i < cmdCount; i++) {
        _session.handleControlWrite(cmds[i].data, cmds[i].len, nowMs);
    }

    _session.tick(millis());
}

bool WifiOta::isActive() const {
    return _session.isActive();
}

bool WifiOta::isEnabled() const {
    return true;
}

OtaSession::State WifiOta::getState() const {
    return _session.getState();
}

const char* WifiOta::getStatusText() const {
    return _session.getStatusText();
}

const char* WifiOta::getLastError() const {
    return _session.getLastError();
}

#endif // !defined(ARDUINO) || !OTA_ENABLED
