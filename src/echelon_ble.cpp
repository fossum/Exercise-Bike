#ifdef ARDUINO
#include "echelon_ble.h"
#include <cstring>

#define ECHELON_ADV_UUID     "0bf669f0-45f2-11e7-9598-0800200c9a66"
#define ECHELON_SERVICE_UUID "0bf669f1-45f2-11e7-9598-0800200c9a66"
#define ECHELON_WRITE_UUID   "0bf669f2-45f2-11e7-9598-0800200c9a66"
#define ECHELON_READ_UUID    "0bf669f3-45f2-11e7-9598-0800200c9a66"
#define ECHELON_NOTIFY_UUID  "0bf669f4-45f2-11e7-9598-0800200c9a66"

EchelonBLE::EchelonBLE(const char* deviceName) : _deviceName(deviceName) {}

void EchelonBLE::begin() {
    BLEDevice::init(_deviceName);
    _pServer = BLEDevice::createServer();
    _pServer->setCallbacks(this);
    _pServer->advertiseOnDisconnect(true);

    // 1. Create the Advertising Service (0x69f0) so the tablet discovers the bike
    BLEService* pAdvService = _pServer->createService(ECHELON_ADV_UUID);
    pAdvService->start();

    // 2. Create the Primary Communication Service (0x69f1)
    BLEService* pCommService = _pServer->createService(ECHELON_SERVICE_UUID);

    _pWriteChar = pCommService->createCharacteristic(
        ECHELON_WRITE_UUID,
        BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
    );
    _pWriteChar->setCallbacks(this);

    _pReadChar = pCommService->createCharacteristic(
        ECHELON_READ_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    _pReadChar->setCallbacks(this);

    // Pre-populate 0x69f3 with 10-byte Device Info response (6 payload bytes: Model, HW Maj/Min, FW Maj/Min/Patch)
    uint8_t defaultInfo[10] = {0xF0, 0xA1, 0x06, 0x01, 0x02, 0x08, 0x02, 0x00, 0x01, 0x00};
    defaultInfo[9] = computeChecksum(defaultInfo, 9);
    _pReadChar->setValue(defaultInfo, sizeof(defaultInfo));

    _pNotifyChar = pCommService->createCharacteristic(
        ECHELON_NOTIFY_UUID,
        BLECharacteristic::PROPERTY_NOTIFY
    );
    _pNotifyChar->setCallbacks(this);

    pCommService->start();

    // 3. Start Advertising
    BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(ECHELON_ADV_UUID);
    pAdvertising->addServiceUUID(ECHELON_SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06);
    BLEDevice::startAdvertising();

    Serial.printf("[BLE] Advertising as '%s'\n", _deviceName);
}

uint8_t EchelonBLE::computeChecksum(const uint8_t* data, size_t len) {
    uint8_t sum = 0;
    for (size_t i = 0; i < len; i++) {
        sum += data[i];
    }
    return sum;
}

const char* EchelonBLE::shortCharName(BLECharacteristic* pChar) const {
    if (pChar == _pWriteChar) return "0x69f2 (Write)";
    if (pChar == _pReadChar)  return "0x69f3 (Read/ACK)";
    if (pChar == _pNotifyChar) return "0x69f4 (Notify)";
    return "0x????";
}

const char* EchelonBLE::cmdName(uint8_t cmd) {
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

void EchelonBLE::printHexPacket(const char* dirTag, const char* charTag, const uint8_t* data, size_t len, const char* label) {
    Serial.printf("[BLE %s %s] (%uB):", dirTag, charTag, static_cast<unsigned>(len));
    for (size_t i = 0; i < len; i++) {
        Serial.printf(" %02X", data[i]);
    }
    if (label && label[0] != '\0') {
        Serial.printf("  [%s]", label);
    }
    Serial.println();
}

#if defined(CONFIG_NIMBLE_ENABLED)
void EchelonBLE::onConnect(BLEServer* pServer, ble_gap_conn_desc* desc) {
    (void)pServer;
    _deviceConnected = true;
    _readCharSubscribed = false;
    _notifyCharSubscribed = false;
    _streamingEnabled = false;
    _controlState = 0x00;
    _sessionStartMs = millis();
    _lastSentResistance = -1;

    if (desc) {
        const uint8_t* addr = desc->peer_ota_addr.val;
        Serial.printf("[BLE] Connected! conn_handle=%u peer=%02X:%02X:%02X:%02X:%02X:%02X itvl=%.2fms\n",
                      desc->conn_handle,
                      addr[5], addr[4], addr[3], addr[2], addr[1], addr[0],
                      desc->conn_itvl * 1.25f);
    } else {
        Serial.println("[BLE] Connected!");
    }
}

void EchelonBLE::onDisconnect(BLEServer* pServer, ble_gap_conn_desc* desc) {
    (void)pServer;
    (void)desc;
    _deviceConnected = false;
    _readCharSubscribed = false;
    _notifyCharSubscribed = false;
    _streamingEnabled = false;
    _controlState = 0x00;

    Serial.println("[BLE] Disconnected. Auto-restarting advertising...");
}

void EchelonBLE::onMtuChanged(BLEServer* pServer, ble_gap_conn_desc* desc, uint16_t mtu) {
    (void)pServer;
    Serial.printf("[BLE] MTU updated: conn_handle=%u mtu=%u\n",
                  desc ? desc->conn_handle : 0, mtu);
}

void EchelonBLE::onSubscribe(BLECharacteristic* pCharacteristic, ble_gap_conn_desc* desc, uint16_t subValue) {
    (void)desc;
    bool notifyOn = (subValue & 0x01) != 0;
    bool indicateOn = (subValue & 0x02) != 0;

    if (pCharacteristic == _pReadChar) {
        _readCharSubscribed = notifyOn || indicateOn;
    } else if (pCharacteristic == _pNotifyChar) {
        _notifyCharSubscribed = notifyOn || indicateOn;
    }

    Serial.printf("[BLE] Subscribe %s: subValue=0x%04X (notify=%d, indicate=%d)\n",
                  shortCharName(pCharacteristic), subValue, notifyOn ? 1 : 0, indicateOn ? 1 : 0);
}
#else
void EchelonBLE::onConnect(BLEServer* pServer) {
    (void)pServer;
    _deviceConnected = true;
    _readCharSubscribed = true;
    _notifyCharSubscribed = true;
    _streamingEnabled = false;
    _controlState = 0x00;
    _sessionStartMs = millis();
    _lastSentResistance = -1;
    Serial.println("[BLE] Connected!");
}

void EchelonBLE::onDisconnect(BLEServer* pServer) {
    (void)pServer;
    _deviceConnected = false;
    _readCharSubscribed = false;
    _notifyCharSubscribed = false;
    _streamingEnabled = false;
    _controlState = 0x00;
    Serial.println("[BLE] Disconnected. Auto-restarting advertising...");
}
#endif

void EchelonBLE::onRead(BLECharacteristic* pCharacteristic) {
    String val = pCharacteristic->getValue();
    printHexPacket("TX-READ", shortCharName(pCharacteristic),
                   reinterpret_cast<const uint8_t*>(val.c_str()), val.length(), "GATT_READ");
}

void EchelonBLE::onStatus(BLECharacteristic* pCharacteristic, Status s, uint32_t code) {
    if (s == Status::SUCCESS_NOTIFY || s == Status::SUCCESS_INDICATE) {
        return;
    }
    Serial.printf("[BLE TX WARN %s] notify status=%d code=%lu\n",
                  shortCharName(pCharacteristic), static_cast<int>(s), static_cast<unsigned long>(code));
}

void EchelonBLE::onWrite(BLECharacteristic* pCharacteristic) {
    String val = pCharacteristic->getValue();
    size_t len = val.length();
    if (len == 0) {
        return;
    }
    if (len > RX_MAX_FRAME_LEN) {
        len = RX_MAX_FRAME_LEN;
    }

    // Enqueue quickly so NimBLE sends the ATT Write Response immediately without blocking.
    portENTER_CRITICAL(&_rxMux);
    if (_rxCount < RX_QUEUE_CAPACITY) {
        RxFrame& slot = _rxQueue[_rxTail];
        std::memcpy(slot.data, val.c_str(), len);
        slot.len = len;
        _rxTail = (_rxTail + 1) % RX_QUEUE_CAPACITY;
        _rxCount++;
    }
    portEXIT_CRITICAL(&_rxMux);
}

bool EchelonBLE::popRxFrame(RxFrame& out) {
    bool hasItem = false;
    portENTER_CRITICAL(&_rxMux);
    if (_rxCount > 0) {
        out = _rxQueue[_rxHead];
        _rxHead = (_rxHead + 1) % RX_QUEUE_CAPACITY;
        _rxCount--;
        hasItem = true;
    }
    portEXIT_CRITICAL(&_rxMux);
    return hasItem;
}

void EchelonBLE::sendResponse(const uint8_t* payload, size_t len, const char* label) {
    if (!_pReadChar) return;

    // Always store on 0x69f3 in case the client issues a GATT Read on 0x69f3
    _pReadChar->setValue(payload, len);

    if (!_deviceConnected) {
        return;
    }

    if (_readCharSubscribed) {
        printHexPacket("TX", "0x69f3 (Read/ACK)", payload, len, label);
        _pReadChar->notify();
    } else if (_notifyCharSubscribed && _pNotifyChar) {
        printHexPacket("TX", "0x69f4 (Notify fallback)", payload, len, label);
        _pNotifyChar->setValue(payload, len);
        _pNotifyChar->notify();
    } else {
        printHexPacket("TX-STORED", "0x69f3 (no notify subscriber)", payload, len, label);
    }
}

void EchelonBLE::sendNotification(const uint8_t* payload, size_t len, const char* label) {
    if (!_deviceConnected || !_pNotifyChar) return;

    _pNotifyChar->setValue(payload, len);
    printHexPacket("TX", "0x69f4 (Notify)", payload, len, label);
    _pNotifyChar->notify();
}

void EchelonBLE::processRxFrame(const uint8_t* rx, size_t len, int& currentResistance, uint16_t currentCadenceRpm, uint32_t totalRevolutions) {
    if (len < 4 || rx[0] != 0xF0) {
        printHexPacket("RX", "0x69f2 (Write)", rx, len, "RAW / NON-STANDARD");
        return;
    }

    uint8_t cmd = rx[1];
    uint8_t expectedSum = computeChecksum(rx, len - 1);
    uint8_t actualSum = rx[len - 1];

    if (cmd != 0xA0 || ENABLE_BLE_POLL_LOGS) {
        char rxLabel[64];
        if (expectedSum == actualSum) {
            snprintf(rxLabel, sizeof(rxLabel), "%s", cmdName(cmd));
        } else {
            snprintf(rxLabel, sizeof(rxLabel), "%s, csum=0x%02X!=0x%02X", cmdName(cmd), actualSum, expectedSum);
        }
        printHexPacket("RX", "0x69f2 (Write)", rx, len, rxLabel);
    }

    switch (cmd) {
        case 0x71:
        case 0xA0: {
            // 0x71 = status LED color command, 0xA0 = periodic keepalive poll from tablet (no response frame required)
            break;
        }
        case 0xA1: {
            // Device Info request -> 6 payload bytes:
            // [3]=ModelID, [4]=HW_Major, [5]=HW_Minor, [6]=FW_Major, [7]=FW_Minor, [8]=FW_Patch
            uint8_t resp[10] = {0xF0, 0xA1, 0x06, 0x01, 0x02, 0x08, 0x02, 0x00, 0x01, 0x00};
            resp[9] = computeChecksum(resp, 9);
            sendResponse(resp, sizeof(resp), "RESP_DEVICE_INFO");
            break;
        }
        case 0xA2: {
            // Error log request -> Respond with 0 errors
            uint8_t resp[5] = {0xF0, 0xA2, 0x01, 0x00, 0x00};
            resp[4] = computeChecksum(resp, 4);
            sendResponse(resp, sizeof(resp), "RESP_ERROR_LOG");
            break;
        }
        case 0xA3: {
            // Resistance range request -> Note Echelon order: [3]=MAX (0x20=32), [4]=MIN (0x01=1)
            uint8_t resp[6] = {0xF0, 0xA3, 0x02, 0x20, 0x01, 0x00};
            resp[5] = computeChecksum(resp, 5);
            sendResponse(resp, sizeof(resp), "RESP_RESISTANCE_RANGE max=32 min=1");
            break;
        }
        case 0xA4: {
            // Control state request -> Stop(0x00) / Start(0x01) / Pause(0x02)
            uint8_t resp[5] = {0xF0, 0xA4, 0x01, _controlState, 0x00};
            resp[4] = computeChecksum(resp, 4);
            sendResponse(resp, sizeof(resp), "RESP_CONTROL_STATE");
            break;
        }
        case 0xA5: {
            // Current resistance level request
            uint8_t lvl = static_cast<uint8_t>(constrain(currentResistance, 1, 32));
            uint8_t resp[5] = {0xF0, 0xA5, 0x01, lvl, 0x00};
            resp[4] = computeChecksum(resp, 4);
            sendResponse(resp, sizeof(resp), "RESP_RESISTANCE_LEVEL");
            break;
        }
        case 0xB0: {
            // Sensor stream / control state: Stop(0x00), Start(0x01), Pause(0x02)
            if (len >= 5) {
                bool wasStreaming = _streamingEnabled;
                _controlState = rx[3];
                _streamingEnabled = (_controlState == 0x01);
                Serial.printf("[BLE] Control state set to 0x%02X (streaming %s)\n",
                              _controlState, _streamingEnabled ? "ENABLED" : "DISABLED");

                uint8_t ack[5] = {0xF0, 0xD0, 0x01, _controlState, 0x00};
                ack[4] = computeChecksum(ack, 4);
                sendNotification(ack, sizeof(ack), "NOTIFY_CONTROL_STATE");

                if (_streamingEnabled && !wasStreaming) {
                    uint32_t now = millis();
                    _sessionStartMs = now;
                    _lastTelemetryMs = now;
                    _sessionRevolutionsBase = totalRevolutions;
                    notifyWorkoutStatus(currentCadenceRpm, 0, 0);
                    notifyResistance(currentResistance);
                }
            }
            break;
        }
        case 0xB1: {
            // Tablet sets target resistance level (1 - 32)
            if (len >= 5) {
                int targetLevel = constrain(static_cast<int>(rx[3]), 1, 32);
                Serial.printf("[BLE] Tablet requested Resistance Level: %d\n", targetLevel);
                currentResistance = targetLevel;
                if (_resCallback) {
                    _resCallback(targetLevel);
                }
                notifyResistance(targetLevel);
            }
            break;
        }
        default:
            break;
    }
}

void EchelonBLE::notifyResistance(int level) {
    if (!_deviceConnected) return;

    uint8_t clamped = static_cast<uint8_t>(constrain(level, 1, 32));
    uint8_t pkt[5] = {0xF0, 0xD2, 0x01, clamped, 0x00};
    pkt[4] = computeChecksum(pkt, 4);

    char label[32];
    snprintf(label, sizeof(label), "NOTIFY_RESISTANCE=%u", clamped);
    sendNotification(pkt, sizeof(pkt), label);
    _lastSentResistance = clamped;
}

void EchelonBLE::notifyWorkoutStatus(uint16_t rpm, uint16_t elapsedSeconds, uint32_t revolutions) {
    if (!_deviceConnected) return;

    // Echelon 0xD1 layout:
    // [3..4] = elapsedSeconds (uint16 BE)
    // [5..8] = revolutions    (uint32 BE)
    // [9..10] = rpm           (uint16 BE)
    // [11] = heartRate        (uint8)
    // [12] = checksum
    uint8_t pkt[13] = {
        0xF0, 0xD1, 0x09,
        static_cast<uint8_t>((elapsedSeconds >> 8) & 0xFF),
        static_cast<uint8_t>(elapsedSeconds & 0xFF),
        static_cast<uint8_t>((revolutions >> 24) & 0xFF),
        static_cast<uint8_t>((revolutions >> 16) & 0xFF),
        static_cast<uint8_t>((revolutions >> 8) & 0xFF),
        static_cast<uint8_t>(revolutions & 0xFF),
        static_cast<uint8_t>((rpm >> 8) & 0xFF),
        static_cast<uint8_t>(rpm & 0xFF),
        0x00,
        0x00
    };
    pkt[12] = computeChecksum(pkt, 12);

    char label[64];
    snprintf(label, sizeof(label), "NOTIFY_WORKOUT rpm=%u revs=%lu t=%us",
             rpm, static_cast<unsigned long>(revolutions), elapsedSeconds);
    sendNotification(pkt, sizeof(pkt), label);
}

void EchelonBLE::notifyCadenceAndTime(uint16_t rpm, uint16_t elapsedSeconds) {
    notifyWorkoutStatus(rpm, elapsedSeconds, 0);
}

void EchelonBLE::update(int currentResistance, uint16_t currentCadenceRpm, uint32_t totalRevolutions) {
    // Drain and handle any incoming BLE commands first (may update currentResistance on 0xB1)
    RxFrame frame;
    while (popRxFrame(frame)) {
        processRxFrame(frame.data, frame.len, currentResistance, currentCadenceRpm, totalRevolutions);
    }

    if (!_deviceConnected) return;

    // Quietly seed baseline resistance on connect without firing an unsolicited 0xD2 during handshake
    if (_lastSentResistance < 0) {
        _lastSentResistance = constrain(currentResistance, 1, 32);
    }

    // 1. Immediately push 0xD2 whenever physical resistance changes once subscribed
    int clampedRes = constrain(currentResistance, 1, 32);
    if (clampedRes != _lastSentResistance && _notifyCharSubscribed) {
        notifyResistance(clampedRes);
    }

    if (!_streamingEnabled) return;

    // 2. Broadcast heartbeat telemetry (0xD1 + 0xD2) every 1000ms during an active workout
    uint32_t now = millis();
    if (now - _lastTelemetryMs >= 1000) {
        _lastTelemetryMs = now;
        uint16_t elapsedSec = static_cast<uint16_t>((now - _sessionStartMs) / 1000);
        uint32_t sessionRevs = totalRevolutions - _sessionRevolutionsBase;
        notifyWorkoutStatus(currentCadenceRpm, elapsedSec, sessionRevs);
        notifyResistance(clampedRes);
    }
}
#endif // ARDUINO
