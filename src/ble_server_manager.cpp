#include "ble_server_manager.h"

#include <cstring>

#ifdef ARDUINO
#include <Arduino.h>
#include <BLEAdvertising.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include "serial_log_menu.h"
#endif

namespace BleAdvBuilder {

namespace {
// 0bf669f0-45f2-11e7-9598-0800200c9a66 in BLE little-endian byte order
constexpr uint8_t kEchelonAdvUuid128LE[16] = {
    0x66, 0x9a, 0x0c, 0x20, 0x00, 0x08, 0x98, 0x95,
    0xe7, 0x11, 0xf2, 0x45, 0xf0, 0x69, 0xf6, 0x0b
};
} // namespace

size_t buildPrimaryAdvPayload(uint8_t out[kMaxLegacyAdvPduBytes]) {
    size_t idx = 0;

    // 1. Flags AD structure (3 bytes): LE General Discoverable | BR/EDR Not Supported
    out[idx++] = 0x02;
    out[idx++] = 0x01;
    out[idx++] = 0x06;

    // 2. Complete List of 128-bit Service Class UUIDs (18 bytes): Echelon 0x69f0
    out[idx++] = 0x11; // 1 type byte + 16 UUID bytes
    out[idx++] = 0x07;
    std::memcpy(&out[idx], kEchelonAdvUuid128LE, sizeof(kEchelonAdvUuid128LE));
    idx += sizeof(kEchelonAdvUuid128LE);

    // 3. Complete List of 16-bit Service Class UUIDs (8 bytes): FTMS, CPS, CSC
    out[idx++] = 0x07; // 1 type byte + 3 * 2 UUID bytes
    out[idx++] = 0x03;
    // 0x1826 (FTMS)
    out[idx++] = 0x26;
    out[idx++] = 0x18;
    // 0x1818 (CPS)
    out[idx++] = 0x18;
    out[idx++] = 0x18;
    // 0x1816 (CSC)
    out[idx++] = 0x16;
    out[idx++] = 0x18;

    return idx; // 29 bytes (<= 31)
}

size_t buildScanResponsePayload(const char* deviceName, uint8_t out[kMaxLegacyAdvPduBytes]) {
    size_t idx = 0;

    // 1. FTMS Service Data - 16-bit UUID (7 bytes):
    //    UUID = 0x1826, Flags = 0x01 (Fitness Machine Available),
    //    Fitness Machine Type = 0x0020 (bit 5 = Indoor Bike)
    out[idx++] = 0x06; // 1 type + 2 UUID + 1 flags + 2 machine type
    out[idx++] = 0x16;
    out[idx++] = 0x26;
    out[idx++] = 0x18;
    out[idx++] = 0x01;
    out[idx++] = 0x20;
    out[idx++] = 0x00;

    // 2. Local Name (Complete 0x09 or Shortened 0x08 if truncated to fit 31 B PDU)
    if (deviceName != nullptr && deviceName[0] != '\0') {
        size_t nameLen = std::strlen(deviceName);
        size_t maxNameBytes = kMaxLegacyAdvPduBytes - idx - 2U;
        uint8_t adType = 0x09; // Complete Local Name
        if (nameLen > maxNameBytes) {
            nameLen = maxNameBytes;
            adType = 0x08; // Shortened Local Name
        }
        out[idx++] = static_cast<uint8_t>(nameLen + 1U);
        out[idx++] = adType;
        std::memcpy(&out[idx], deviceName, nameLen);
        idx += nameLen;
    }

    return idx;
}

} // namespace BleAdvBuilder

#ifdef ARDUINO

struct BleServerManager::Impl : public BLEServerCallbacks {
    BLEServer* server = nullptr;
    BleConnectionListener* listeners[kMaxListeners] = {};
    size_t listenerCount = 0;

    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    uint16_t connectedCount = 0;
    bool pendingRestartAdv = false;
    bool advertisingStarted = false;

    static constexpr uint16_t kMaxConns =
#if defined(CONFIG_BT_NIMBLE_MAX_CONNECTIONS)
        static_cast<uint16_t>(CONFIG_BT_NIMBLE_MAX_CONNECTIONS);
#elif defined(CONFIG_NIMBLE_ENABLED)
        3U;
#else
        1U;
#endif

    void notifyListenersConnect(uint16_t connId) {
        BleConnectionListener* localListeners[kMaxListeners] = {};
        size_t count = 0;
        portENTER_CRITICAL(&mux);
        connectedCount++;
        if (advertisingStarted && connectedCount < kMaxConns) {
            pendingRestartAdv = true;
        }
        count = listenerCount;
        for (size_t i = 0; i < count; i++) {
            localListeners[i] = listeners[i];
        }
        portEXIT_CRITICAL(&mux);

        for (size_t i = 0; i < count; i++) {
            if (localListeners[i] != nullptr) {
                localListeners[i]->onBleConnect(connId);
            }
        }
    }

    void notifyListenersDisconnect(uint16_t connId) {
        BleConnectionListener* localListeners[kMaxListeners] = {};
        size_t count = 0;
        portENTER_CRITICAL(&mux);
        if (connectedCount > 0) {
            connectedCount--;
        }
        if (advertisingStarted) {
            pendingRestartAdv = true;
        }
        count = listenerCount;
        for (size_t i = 0; i < count; i++) {
            localListeners[i] = listeners[i];
        }
        portEXIT_CRITICAL(&mux);

        for (size_t i = 0; i < count; i++) {
            if (localListeners[i] != nullptr) {
                localListeners[i]->onBleDisconnect(connId);
            }
        }
    }

#if defined(CONFIG_NIMBLE_ENABLED)
    void onConnect(BLEServer* pServer, ble_gap_conn_desc* desc) override {
        (void)pServer;
        uint16_t connId = (desc != nullptr) ? desc->conn_handle : 0U;
        notifyListenersConnect(connId);
    }

    void onDisconnect(BLEServer* pServer, ble_gap_conn_desc* desc) override {
        (void)pServer;
        uint16_t connId = (desc != nullptr) ? desc->conn_handle : 0U;
        notifyListenersDisconnect(connId);
    }
#else
    void onConnect(BLEServer* pServer) override {
        (void)pServer;
        notifyListenersConnect(0U);
    }

    void onDisconnect(BLEServer* pServer) override {
        (void)pServer;
        notifyListenersDisconnect(0U);
    }
#endif
};

BleServerManager::BleServerManager(const char* deviceName)
    : _deviceName(deviceName),
      _impl(new Impl()) {}

BleServerManager::~BleServerManager() {
    delete _impl;
    _impl = nullptr;
}

void BleServerManager::begin() {
    if (!_impl || _impl->server != nullptr) {
        return;
    }
    BLEDevice::init(_deviceName);
    _impl->server = BLEDevice::createServer();
    _impl->server->setCallbacks(_impl);
    _impl->server->advertiseOnDisconnect(true);
}

bool BleServerManager::addListener(BleConnectionListener* listener) {
    if (!_impl || listener == nullptr) {
        return false;
    }
    portENTER_CRITICAL(&_impl->mux);
    if (_impl->listenerCount >= kMaxListeners) {
        portEXIT_CRITICAL(&_impl->mux);
        return false;
    }
    _impl->listeners[_impl->listenerCount++] = listener;
    portEXIT_CRITICAL(&_impl->mux);
    return true;
}

void BleServerManager::startAdvertising() {
    if (!_impl || !_impl->server) {
        return;
    }

    uint8_t advBuf[BleAdvBuilder::kMaxLegacyAdvPduBytes] = {};
    size_t advLen = BleAdvBuilder::buildPrimaryAdvPayload(advBuf);

    uint8_t scanBuf[BleAdvBuilder::kMaxLegacyAdvPduBytes] = {};
    size_t scanLen = BleAdvBuilder::buildScanResponsePayload(_deviceName, scanBuf);

    BLEAdvertisementData advData;
    advData.addData(String(reinterpret_cast<const char*>(advBuf), advLen));

    BLEAdvertisementData scanRespData;
    scanRespData.addData(String(reinterpret_cast<const char*>(scanBuf), scanLen));

    BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->setAdvertisementData(advData);
    pAdvertising->setScanResponseData(scanRespData);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06);
    pAdvertising->setMaxPreferred(0x18);

    portENTER_CRITICAL(&_impl->mux);
    _impl->advertisingStarted = true;
    _impl->pendingRestartAdv = false;
    portEXIT_CRITICAL(&_impl->mux);

    BLEDevice::startAdvertising();
    Serial.printf("[BLE] Advertising '%s' (Echelon 0x69f0 + FTMS 0x1826 + CPS 0x1818 + CSC 0x1816, adv=%uB scan=%uB, maxConns=%u)\n",
                  _deviceName,
                  static_cast<unsigned>(advLen),
                  static_cast<unsigned>(scanLen),
                  static_cast<unsigned>(Impl::kMaxConns));
}

void BleServerManager::update() {
    if (!_impl) {
        return;
    }
    bool shouldRestart = false;
    uint16_t conns = 0;
    portENTER_CRITICAL(&_impl->mux);
    if (_impl->pendingRestartAdv && _impl->advertisingStarted && _impl->connectedCount < Impl::kMaxConns) {
        shouldRestart = true;
        conns = _impl->connectedCount;
    }
    _impl->pendingRestartAdv = false;
    portEXIT_CRITICAL(&_impl->mux);

    if (shouldRestart) {
        BLEDevice::startAdvertising();
        if (serialLogMenu().shouldLog(LogCategory::Ble)) {
            Serial.printf("[BLE] Advertising restarted (%u/%u clients connected)\n",
                          static_cast<unsigned>(conns),
                          static_cast<unsigned>(Impl::kMaxConns));
        }
    }
}

uint16_t BleServerManager::getConnectedCount() const {
    if (!_impl) {
        return 0;
    }
    portENTER_CRITICAL(&_impl->mux);
    uint16_t count = _impl->connectedCount;
    portEXIT_CRITICAL(&_impl->mux);
    return count;
}

uint16_t BleServerManager::getMaxConnections() const {
    return Impl::kMaxConns;
}

BLEServer* BleServerManager::getServer() const {
    return _impl ? _impl->server : nullptr;
}

#else // !ARDUINO

struct BleServerManager::Impl {
    uint16_t connectedCount = 0;
};

BleServerManager::BleServerManager(const char* deviceName)
    : _deviceName(deviceName),
      _impl(new Impl()) {}

BleServerManager::~BleServerManager() {
    delete _impl;
    _impl = nullptr;
}

void BleServerManager::begin() {}
bool BleServerManager::addListener(BleConnectionListener* listener) {
    (void)listener;
    return true;
}
void BleServerManager::startAdvertising() {}
void BleServerManager::update() {}
uint16_t BleServerManager::getConnectedCount() const { return _impl ? _impl->connectedCount : 0; }
uint16_t BleServerManager::getMaxConnections() const { return 3; }

#endif // ARDUINO
