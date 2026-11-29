#pragma once
#ifdef ARDUINO
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <functional>

// Set to 0 to mute periodic 0xA0 keepalive poll logs if desired
#ifndef ENABLE_BLE_POLL_LOGS
#define ENABLE_BLE_POLL_LOGS 1
#endif

class EchelonBLE : public BLEServerCallbacks, public BLECharacteristicCallbacks {
public:
    using ResistanceCallback = std::function<void(int newLevel)>;

    EchelonBLE(const char* deviceName = "ECHEX-5s-109843");

    void begin();
    void update(int currentResistance, uint16_t currentCadenceRpm, uint32_t totalRevolutions = 0);
    void notifyResistance(int level);
    void notifyWorkoutStatus(uint16_t rpm, uint16_t elapsedSeconds, uint32_t revolutions);
    void notifyCadenceAndTime(uint16_t rpm, uint16_t elapsedSeconds);

    // Register a callback for when the tablet commands a new resistance level (1-32)
    void onTargetResistanceChanged(ResistanceCallback cb) { _resCallback = cb; }

    bool isConnected() const { return _deviceConnected; }

    // BLEServerCallbacks
#if defined(CONFIG_NIMBLE_ENABLED)
    void onConnect(BLEServer* pServer, ble_gap_conn_desc* desc) override;
    void onDisconnect(BLEServer* pServer, ble_gap_conn_desc* desc) override;
    void onMtuChanged(BLEServer* pServer, ble_gap_conn_desc* desc, uint16_t mtu) override;
#else
    void onConnect(BLEServer* pServer) override;
    void onDisconnect(BLEServer* pServer) override;
#endif

    // BLECharacteristicCallbacks
    void onWrite(BLECharacteristic* pCharacteristic) override;
    void onRead(BLECharacteristic* pCharacteristic) override;
    void onStatus(BLECharacteristic* pCharacteristic, Status s, uint32_t code) override;
#if defined(CONFIG_NIMBLE_ENABLED)
    void onSubscribe(BLECharacteristic* pCharacteristic, ble_gap_conn_desc* desc, uint16_t subValue) override;
#endif

private:
    static constexpr size_t RX_MAX_FRAME_LEN = 64;
    static constexpr size_t RX_QUEUE_CAPACITY = 8;

    struct RxFrame {
        uint8_t data[RX_MAX_FRAME_LEN];
        size_t len = 0;
    };

    const char* _deviceName;
    BLEServer* _pServer = nullptr;
    BLECharacteristic* _pWriteChar = nullptr;
    BLECharacteristic* _pReadChar = nullptr;
    BLECharacteristic* _pNotifyChar = nullptr;

    volatile bool _deviceConnected = false;
    volatile bool _readCharSubscribed = false;
    volatile bool _notifyCharSubscribed = false;
    bool _streamingEnabled = false;
    uint8_t _controlState = 0x00;
    int _lastSentResistance = -1;
    uint32_t _lastTelemetryMs = 0;
    uint32_t _sessionStartMs = 0;
    uint32_t _sessionRevolutionsBase = 0;

    RxFrame _rxQueue[RX_QUEUE_CAPACITY];
    size_t _rxHead = 0;
    size_t _rxTail = 0;
    size_t _rxCount = 0;
    portMUX_TYPE _rxMux = portMUX_INITIALIZER_UNLOCKED;

    ResistanceCallback _resCallback = nullptr;

    uint8_t computeChecksum(const uint8_t* data, size_t len);
    const char* shortCharName(BLECharacteristic* pChar) const;
    static const char* cmdName(uint8_t cmd);
    static void printHexPacket(const char* dirTag, const char* charTag, const uint8_t* data, size_t len, const char* label = nullptr);

    bool popRxFrame(RxFrame& out);
    void processRxFrame(const uint8_t* rx, size_t len, int& currentResistance, uint16_t currentCadenceRpm, uint32_t totalRevolutions);
    void sendResponse(const uint8_t* payload, size_t len, const char* label);
    void sendNotification(const uint8_t* payload, size_t len, const char* label);
};
#endif // ARDUINO
