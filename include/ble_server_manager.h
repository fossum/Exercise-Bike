#pragma once

#include <cstddef>
#include <cstdint>

#ifdef ARDUINO
class BLEServer;
#endif

namespace BleAdvBuilder {

constexpr size_t kMaxLegacyAdvPduBytes = 31;

// Builds the 29-byte primary legacy advertising PDU:
//   - Flags (0x01): LE General Discoverable | BR/EDR Not Supported (3 B)
//   - Complete 128-bit Service UUID (0x07): Echelon 0bf669f0-45f2-11e7-9598-0800200c9a66 (18 B)
//   - Complete 16-bit Service UUIDs (0x03): FTMS 0x1826, CPS 0x1818, CSC 0x1816 (8 B)
size_t buildPrimaryAdvPayload(uint8_t out[kMaxLegacyAdvPduBytes]);

// Builds the scan-response legacy PDU (<= 31 B):
//   - Service Data 16-bit (0x16): FTMS 0x1826, flags=0x01 (available), Indoor Bike 0x0020 (7 B)
//   - Complete Local Name (0x09) or Shortened Local Name (0x08) if > 22 chars
size_t buildScanResponsePayload(const char* deviceName, uint8_t out[kMaxLegacyAdvPduBytes]);

} // namespace BleAdvBuilder

class BleConnectionListener {
public:
    virtual ~BleConnectionListener() = default;
    // Invoked from BLE host task (NimBLE/Bluedroid). Must be non-blocking and ISR/spinlock-safe.
    virtual void onBleConnect(uint16_t connId) = 0;
    virtual void onBleDisconnect(uint16_t connId) = 0;
};

class BleServerManager {
public:
    static constexpr size_t kMaxListeners = 4;

    explicit BleServerManager(const char* deviceName = "ECHEX-5s-109843");
    ~BleServerManager();

    BleServerManager(const BleServerManager&) = delete;
    BleServerManager& operator=(const BleServerManager&) = delete;

    // Initializes BLEDevice and creates the shared BLEServer. Safe to call once before registering services.
    void begin();

    // Registers a connection lifecycle listener (must be called before startAdvertising()).
    bool addListener(BleConnectionListener* listener);

    // Configures legacy advertising + scan response PDUs and starts advertising.
    void startAdvertising();

    // Call from loopTask to service deferred advertising restarts (for multi-client concurrency).
    void update();

    uint16_t getConnectedCount() const;
    uint16_t getMaxConnections() const;
    const char* getDeviceName() const { return _deviceName; }

#ifdef ARDUINO
    BLEServer* getServer() const;
#endif

private:
    const char* _deviceName;
    struct Impl;
    Impl* _impl = nullptr;
};
