#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <cstring>
#include <string>
#include <vector>
#include <unity.h>
#include "echelon_ble.h"

namespace {

struct CapturedPacket {
    std::vector<uint8_t> bytes;
};

struct SessionHarness {
    EchelonSession session;
    bool notifySubscribed = true;
    int lastCallbackLevel = -1;
    int callbackCount = 0;
    std::vector<CapturedPacket> responses;
    std::vector<CapturedPacket> notifications;

    SessionHarness() {
        session.setTransports(
            [this](const uint8_t* data, size_t len, const char*) {
                responses.push_back({std::vector<uint8_t>(data, data + len)});
            },
            [this](const uint8_t* data, size_t len, const char*) -> bool {
                if (!notifySubscribed) {
                    return false;
                }
                notifications.push_back({std::vector<uint8_t>(data, data + len)});
                return true;
            });
        session.onTargetResistanceChanged([this](int lvl) {
            lastCallbackLevel = lvl;
            callbackCount++;
        });
    }
};

void buildCmd1(uint8_t cmd, uint8_t arg, uint8_t out[5]) {
    out[0] = 0xF0;
    out[1] = cmd;
    out[2] = 0x01;
    out[3] = arg;
    out[4] = EchelonProtocol::computeChecksum(out, 4);
}

uint16_t readBE16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

uint32_t readBE32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

} // namespace

void setUp(void) {}
void tearDown(void) {}

void test_protocol_frame_validation_and_packet_builders(void) {
    uint8_t validB1[5];
    buildCmd1(0xB1, 15, validB1);
    TEST_ASSERT_TRUE(EchelonProtocol::isValidFrame(validB1, sizeof(validB1)));
    TEST_ASSERT_TRUE(EchelonProtocol::isSetResistanceFrame(validB1, sizeof(validB1)));

    // Bad checksum must be invalid
    uint8_t badChecksum[5];
    std::memcpy(badChecksum, validB1, 5);
    badChecksum[4] ^= 0xFF;
    TEST_ASSERT_FALSE(EchelonProtocol::isValidFrame(badChecksum, 5));

    // Mismatched payload length byte rx[2] must be invalid even if checksum matches
    uint8_t badLen[6] = {0xF0, 0xB1, 0x01, 15, 0x00, 0x00};
    badLen[5] = EchelonProtocol::computeChecksum(badLen, 5);
    TEST_ASSERT_FALSE(EchelonProtocol::isValidFrame(badLen, 6));

    // Verify 0xD1 big-endian encoding and valid checksum
    uint8_t d1[13];
    TEST_ASSERT_EQUAL_UINT(13, EchelonProtocol::buildWorkoutStatusNotification(92, 3661, 0x01020304U, d1));
    TEST_ASSERT_TRUE(EchelonProtocol::isValidFrame(d1, 13));
    TEST_ASSERT_EQUAL_UINT8(0xD1, d1[1]);
    TEST_ASSERT_EQUAL_UINT16(3661, readBE16(&d1[3]));
    TEST_ASSERT_EQUAL_UINT32(0x01020304U, readBE32(&d1[5]));
    TEST_ASSERT_EQUAL_UINT16(92, readBE16(&d1[9]));
    TEST_ASSERT_EQUAL_UINT8(0, d1[11]);

    // Verify 0xA3 range order (MAX=32 then MIN=1) and clamping on 0xA5/0xD2
    uint8_t rangeResp[6];
    EchelonProtocol::buildResistanceRangeResponse(rangeResp);
    TEST_ASSERT_TRUE(EchelonProtocol::isValidFrame(rangeResp, 6));
    TEST_ASSERT_EQUAL_UINT8(32, rangeResp[3]);
    TEST_ASSERT_EQUAL_UINT8(1, rangeResp[4]);

    uint8_t clampedLow[5], clampedHigh[5];
    EchelonProtocol::buildResistanceNotification(0, clampedLow);
    EchelonProtocol::buildResistanceNotification(99, clampedHigh);
    TEST_ASSERT_EQUAL_UINT8(1, clampedLow[3]);
    TEST_ASSERT_EQUAL_UINT8(32, clampedHigh[3]);
}

void test_session_rejects_corrupted_checksum_and_bad_length(void) {
    SessionHarness h;
    int currentRes = 10;

    // 1. Corrupted 0xB1 checksum MUST NOT invoke motor callback or mutate resistance
    uint8_t badCsum[5] = {0xF0, 0xB1, 0x01, 28, 0x00}; // wrong checksum
    h.session.handleRxFrame(badCsum, sizeof(badCsum), 1000, currentRes, 80, 50);
    TEST_ASSERT_EQUAL_INT(10, currentRes);
    TEST_ASSERT_EQUAL_INT(0, h.callbackCount);
    TEST_ASSERT_TRUE(h.notifications.empty());

    // 2. Mismatched rx[2] length with valid checksum MUST ALSO be rejected
    uint8_t badLen[6] = {0xF0, 0xB1, 0x01, 28, 0x99, 0x00};
    badLen[5] = EchelonProtocol::computeChecksum(badLen, 5);
    h.session.handleRxFrame(badLen, sizeof(badLen), 1000, currentRes, 80, 50);
    TEST_ASSERT_EQUAL_INT(10, currentRes);
    TEST_ASSERT_EQUAL_INT(0, h.callbackCount);

    // 3. Valid 0xB1 succeeds and clamps [1..32]
    uint8_t goodB1[5];
    buildCmd1(0xB1, 24, goodB1);
    h.session.handleRxFrame(goodB1, sizeof(goodB1), 1000, currentRes, 80, 50);
    TEST_ASSERT_EQUAL_INT(24, currentRes);
    TEST_ASSERT_EQUAL_INT(1, h.callbackCount);
    TEST_ASSERT_EQUAL_INT(24, h.lastCallbackLevel);
    TEST_ASSERT_EQUAL_UINT(1, h.notifications.size());
    TEST_ASSERT_EQUAL_UINT8(0xD2, h.notifications.back().bytes[1]);
    TEST_ASSERT_EQUAL_UINT8(24, h.notifications.back().bytes[3]);
}

void test_workout_pause_and_resume_preserves_elapsed_time_and_revolutions(void) {
    SessionHarness h;
    int res = 12;

    uint8_t startCmd[5], pauseCmd[5], stopCmd[5], invalidStateCmd[5];
    buildCmd1(0xB0, EchelonProtocol::kControlStart, startCmd);
    buildCmd1(0xB0, EchelonProtocol::kControlPause, pauseCmd);
    buildCmd1(0xB0, EchelonProtocol::kControlStop, stopCmd);
    buildCmd1(0xB0, 0xFF, invalidStateCmd);

    // Start workout at t = 10,000 ms, totalRevs = 100
    h.session.handleRxFrame(startCmd, 5, 10000, res, 85, 100);
    TEST_ASSERT_TRUE(h.session.isStreamingEnabled());
    TEST_ASSERT_EQUAL_UINT8(EchelonProtocol::kControlStart, h.session.getControlState());

    // Invalid state byte (0xFF) is ignored without corrupting active workout
    h.session.handleRxFrame(invalidStateCmd, 5, 15000, res, 85, 107);
    TEST_ASSERT_EQUAL_UINT8(EchelonProtocol::kControlStart, h.session.getControlState());

    // Pause at t = 55,000 ms (+45s) and totalRevs = 160 (+60 revs)
    h.session.handleRxFrame(pauseCmd, 5, 55000, res, 0, 160);
    TEST_ASSERT_FALSE(h.session.isStreamingEnabled());
    TEST_ASSERT_EQUAL_UINT8(EchelonProtocol::kControlPause, h.session.getControlState());

    // Rider coasts 5 extra revs during a 30s pause; Resume at t = 85,000 ms, totalRevs = 165
    h.notifications.clear();
    h.session.handleRxFrame(startCmd, 5, 85000, res, 78, 165);
    TEST_ASSERT_TRUE(h.session.isStreamingEnabled());
    // Expect 0xD0 (Start), 0xD1 (elapsed=45s, revs=60), 0xD2 (res=12)
    TEST_ASSERT_EQUAL_UINT(3, h.notifications.size());
    TEST_ASSERT_EQUAL_UINT8(0xD1, h.notifications[1].bytes[1]);
    TEST_ASSERT_EQUAL_UINT16(45, readBE16(&h.notifications[1].bytes[3]));
    TEST_ASSERT_EQUAL_UINT32(60, readBE32(&h.notifications[1].bytes[5]));

    // 15s and 20 revs after resume (t = 100,000 ms, totalRevs = 185) => elapsed=60s, revs=80
    h.notifications.clear();
    h.session.tick(100000, true, res, 80, 185);
    TEST_ASSERT_EQUAL_UINT(2, h.notifications.size());
    TEST_ASSERT_EQUAL_UINT8(0xD1, h.notifications[0].bytes[1]);
    TEST_ASSERT_EQUAL_UINT16(60, readBE16(&h.notifications[0].bytes[3]));
    TEST_ASSERT_EQUAL_UINT32(80, readBE32(&h.notifications[0].bytes[5]));

    // Stop (0x00) then Start (0x01) starts a brand-new workout at 0s / 0 revs
    h.session.handleRxFrame(stopCmd, 5, 105000, res, 0, 190);
    h.notifications.clear();
    h.session.handleRxFrame(startCmd, 5, 110000, res, 70, 190);
    TEST_ASSERT_EQUAL_UINT16(0, readBE16(&h.notifications[1].bytes[3]));
    TEST_ASSERT_EQUAL_UINT32(0, readBE32(&h.notifications[1].bytes[5]));
}

void test_subscription_gating_and_handshake_baseline(void) {
    SessionHarness h;
    h.notifySubscribed = false;
    int res = 8;

    // Initial tick on connect quietly seeds baseline resistance without sending unsolicited 0xD2
    h.session.tick(1000, false, res, 0, 0);
    h.notifySubscribed = true;
    h.session.tick(1010, true, res, 0, 0);
    TEST_ASSERT_TRUE(h.notifications.empty());

    // Reset for new connection: 0xB1 arrives BEFORE client subscribes to 0x69f4
    h.session.reset();
    h.notifySubscribed = false;
    uint8_t set20[5];
    buildCmd1(0xB1, 20, set20);
    h.session.handleRxFrame(set20, 5, 2000, res, 0, 0);
    TEST_ASSERT_EQUAL_INT(20, res);
    TEST_ASSERT_TRUE(h.notifications.empty());

    // As soon as subscription activates, tick() flushes the pending 0xD2(20) notification
    h.notifySubscribed = true;
    h.session.tick(2020, true, res, 0, 0);
    TEST_ASSERT_EQUAL_UINT(1, h.notifications.size());
    TEST_ASSERT_EQUAL_UINT8(0xD2, h.notifications[0].bytes[1]);
    TEST_ASSERT_EQUAL_UINT8(20, h.notifications[0].bytes[3]);
}

void test_rx_queue_rejects_oversize_and_coalesces_slider_bursts(void) {
    EchelonRxQueue q;

    // Oversize (>64B) and empty writes are rejected rather than truncated
    uint8_t oversize[65] = {};
    oversize[0] = 0xF0;
    TEST_ASSERT_FALSE(q.push(oversize, sizeof(oversize)));
    TEST_ASSERT_FALSE(q.push(oversize, 0));
    TEST_ASSERT_EQUAL_UINT(0, q.size());
    TEST_ASSERT_EQUAL_UINT32(2, q.takeDroppedCount());

    // Push a 0xA1 request followed by 25 rapid 0xB1 slider updates (1..25) and a 0xA5 request:
    // coalescing updates the pending 0xB1 slot in place so the final setpoint (25) is preserved!
    const uint8_t getInfo[4] = {0xF0, 0xA1, 0x00, 0x91};
    const uint8_t getRes[4] = {0xF0, 0xA5, 0x00, 0x95};
    TEST_ASSERT_TRUE(q.push(getInfo, sizeof(getInfo)));

    for (uint8_t lvl = 1; lvl <= 25; lvl++) {
        uint8_t b1[5];
        buildCmd1(0xB1, lvl, b1);
        TEST_ASSERT_TRUE(q.push(b1, sizeof(b1)));
    }
    TEST_ASSERT_TRUE(q.push(getRes, sizeof(getRes)));

    TEST_ASSERT_EQUAL_UINT(3, q.size());
    TEST_ASSERT_EQUAL_UINT32(0, q.takeDroppedCount());

    EchelonRxQueue::Frame f1, f2, f3;
    TEST_ASSERT_TRUE(q.pop(f1));
    TEST_ASSERT_TRUE(q.pop(f2));
    TEST_ASSERT_TRUE(q.pop(f3));
    TEST_ASSERT_EQUAL_UINT8(0xA1, f1.data[1]);
    TEST_ASSERT_EQUAL_UINT8(0xB1, f2.data[1]);
    TEST_ASSERT_EQUAL_UINT8(25, f2.data[3]);
    TEST_ASSERT_EQUAL_UINT8(0xA5, f3.data[1]);
}

void test_echelon_0x71_led_dispatch_rejection_and_reset(void) {
    SessionHarness h;
    std::vector<std::vector<uint8_t>> ledPayloads;
    int ledResetCount = 0;

    h.session.onLedCommand([&](const uint8_t* payload, size_t payloadLen) {
        ledPayloads.emplace_back(payload, payload + payloadLen);
    });
    h.session.onLedReset([&]() {
        ledResetCount++;
    });

    int currentRes = 12;

    // 1. Valid 3-byte RGB 0x71 frame: F0 71 03 00 FF 00 63 -> dispatches {0x00, 0xFF, 0x00}, no 0x69f3 response
    const uint8_t valid3[7] = {0xF0, 0x71, 0x03, 0x00, 0xFF, 0x00, 0x63};
    TEST_ASSERT_TRUE(EchelonProtocol::isValidFrame(valid3, sizeof(valid3)));
    h.session.handleRxFrame(valid3, sizeof(valid3), 1000, currentRes, 0, 0);
    TEST_ASSERT_EQUAL_UINT(1, ledPayloads.size());
    TEST_ASSERT_EQUAL_UINT(3, ledPayloads[0].size());
    TEST_ASSERT_EQUAL_UINT8(0x00, ledPayloads[0][0]);
    TEST_ASSERT_EQUAL_UINT8(0xFF, ledPayloads[0][1]);
    TEST_ASSERT_EQUAL_UINT8(0x00, ledPayloads[0][2]);
    TEST_ASSERT_TRUE(h.responses.empty());

    // 2. Valid 1-byte 0x71 frame -> dispatches {0x02}, no 0x69f3 response
    uint8_t valid1[5];
    buildCmd1(0x71, 0x02, valid1);
    h.session.handleRxFrame(valid1, sizeof(valid1), 1100, currentRes, 0, 0);
    TEST_ASSERT_EQUAL_UINT(2, ledPayloads.size());
    TEST_ASSERT_EQUAL_UINT(1, ledPayloads[1].size());
    TEST_ASSERT_EQUAL_UINT8(0x02, ledPayloads[1][0]);
    TEST_ASSERT_TRUE(h.responses.empty());

    // 3. Bad checksum 0x71 must be rejected
    uint8_t badCsum[7];
    std::memcpy(badCsum, valid3, sizeof(valid3));
    badCsum[6] ^= 0xFF;
    h.session.handleRxFrame(badCsum, sizeof(badCsum), 1200, currentRes, 0, 0);
    TEST_ASSERT_EQUAL_UINT(2, ledPayloads.size());

    // 4. Length-mismatched 0x71 must be rejected even with matching checksum
    uint8_t badLen[6] = {0xF0, 0x71, 0x01, 0x02, 0x03, 0x00};
    badLen[5] = EchelonProtocol::computeChecksum(badLen, 5);
    h.session.handleRxFrame(badLen, sizeof(badLen), 1300, currentRes, 0, 0);
    TEST_ASSERT_EQUAL_UINT(2, ledPayloads.size());

    // 5. Zero-length payload 0x71 (valid frame checksum, rx[2] == 0) must be ignored
    uint8_t emptyPayload[4] = {0xF0, 0x71, 0x00, 0x00};
    emptyPayload[3] = EchelonProtocol::computeChecksum(emptyPayload, 3);
    TEST_ASSERT_TRUE(EchelonProtocol::isValidFrame(emptyPayload, sizeof(emptyPayload)));
    h.session.handleRxFrame(emptyPayload, sizeof(emptyPayload), 1400, currentRes, 0, 0);
    TEST_ASSERT_EQUAL_UINT(2, ledPayloads.size());
    TEST_ASSERT_TRUE(h.responses.empty());

    // 6. Session reset (disconnect) invokes LED reset callback
    h.session.reset();
    TEST_ASSERT_EQUAL_INT(1, ledResetCount);
}

void test_runtime_ble_logging_toggle(void) {
    SessionHarness h;
    std::vector<std::string> logs;
    h.session.setTransports(
        [&h](const uint8_t* data, size_t len, const char*) {
            h.responses.push_back({std::vector<uint8_t>(data, data + len)});
        },
        [&h](const uint8_t* data, size_t len, const char*) -> bool {
            h.notifications.push_back({std::vector<uint8_t>(data, data + len)});
            return true;
        },
        [&logs](const char* line) {
            if (line != nullptr) {
                logs.emplace_back(line);
            }
        });

    uint8_t frame[5];
    int currentRes = 10;

    h.session.setBleLoggingEnabled(true);
    TEST_ASSERT_TRUE(h.session.isBleLoggingEnabled());
    buildCmd1(0xB1, 15, frame);
    h.session.handleRxFrame(frame, sizeof(frame), 1000, currentRes, 0, 0);
    TEST_ASSERT_EQUAL_INT(15, h.lastCallbackLevel);
    TEST_ASSERT_GREATER_THAN_UINT(0, logs.size());

    size_t prevLogs = logs.size();
    h.session.setBleLoggingEnabled(false);
    TEST_ASSERT_FALSE(h.session.isBleLoggingEnabled());
    buildCmd1(0xB1, 20, frame);
    h.session.handleRxFrame(frame, sizeof(frame), 1100, currentRes, 0, 0);
    TEST_ASSERT_EQUAL_INT(20, h.lastCallbackLevel);
    TEST_ASSERT_EQUAL_UINT(prevLogs, logs.size());
}

void test_runtime_poll_logging_independent_of_ble(void) {
    SessionHarness h;
    std::vector<std::string> logs;
    h.session.setTransports(
        [&h](const uint8_t* data, size_t len, const char*) {
            h.responses.push_back({std::vector<uint8_t>(data, data + len)});
        },
        [&h](const uint8_t* data, size_t len, const char*) -> bool {
            h.notifications.push_back({std::vector<uint8_t>(data, data + len)});
            return true;
        },
        [&logs](const char* line) {
            if (line != nullptr) {
                logs.emplace_back(line);
            }
        });

    uint8_t pollFrame[5];
    uint8_t resFrame[5];
    buildCmd1(0xA0, 0x00, pollFrame);
    buildCmd1(0xB1, 12, resFrame);
    int currentRes = 10;

    // BLE OFF, BLE Polls ON -> 0xA0 logs, 0xB1 does not
    h.session.setBleLoggingEnabled(false);
    h.session.setPollLoggingEnabled(true);
    TEST_ASSERT_FALSE(h.session.isBleLoggingEnabled());
    TEST_ASSERT_TRUE(h.session.isPollLoggingEnabled());

    h.session.handleRxFrame(pollFrame, sizeof(pollFrame), 1000, currentRes, 0, 0);
    TEST_ASSERT_EQUAL_UINT(1, logs.size());

    h.session.handleRxFrame(resFrame, sizeof(resFrame), 1100, currentRes, 0, 0);
    TEST_ASSERT_EQUAL_UINT(1, logs.size());

    // BLE Polls OFF -> 0xA0 emits nothing
    h.session.setPollLoggingEnabled(false);
    TEST_ASSERT_FALSE(h.session.isPollLoggingEnabled());
    h.session.handleRxFrame(pollFrame, sizeof(pollFrame), 1200, currentRes, 0, 0);
    TEST_ASSERT_EQUAL_UINT(1, logs.size());
}

int runUnityTests(void) {
    UNITY_BEGIN();
    RUN_TEST(test_protocol_frame_validation_and_packet_builders);
    RUN_TEST(test_session_rejects_corrupted_checksum_and_bad_length);
    RUN_TEST(test_workout_pause_and_resume_preserves_elapsed_time_and_revolutions);
    RUN_TEST(test_subscription_gating_and_handshake_baseline);
    RUN_TEST(test_rx_queue_rejects_oversize_and_coalesces_slider_bursts);
    RUN_TEST(test_echelon_0x71_led_dispatch_rejection_and_reset);
    RUN_TEST(test_runtime_ble_logging_toggle);
    RUN_TEST(test_runtime_poll_logging_independent_of_ble);
    return UNITY_END();
}

#ifdef ARDUINO
void setup() {
    delay(2000);
    runUnityTests();
}
void loop() {}
#else
int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    return runUnityTests();
}
#endif
