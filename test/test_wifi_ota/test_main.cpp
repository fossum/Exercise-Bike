#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <cstring>
#include <string>
#include <vector>
#include <unity.h>

#include "wifi_ota.h"

namespace {

OtaProtocol::Command parseStr(const char* s) {
    return OtaProtocol::parseCommand(reinterpret_cast<const uint8_t*>(s), std::strlen(s));
}

struct OtaHarness {
    OtaSession session;
    bool wifiConnected = false;
    std::string localIp = "192.168.1.42";
    int startWifiCalls = 0;
    int stopWifiCalls = 0;
    int startOtaCalls = 0;
    int handleOtaCalls = 0;
    int stopOtaCalls = 0;
    int enterOtaCalls = 0;
    int exitOtaCalls = 0;
    std::vector<std::string> statuses;
    std::vector<std::string> logs;

    explicit OtaHarness(const OtaSession::Config& cfg = OtaSession::Config{})
        : session(cfg) {
        OtaSession::Transports t;
        t.startWifi = [this]() { startWifiCalls++; };
        t.stopWifi = [this]() {
            stopWifiCalls++;
            wifiConnected = false;
        };
        t.isWifiConnected = [this]() { return wifiConnected; };
        t.getLocalIp = [this](char* buf, size_t bufSize) {
            std::snprintf(buf, bufSize, "%s", localIp.c_str());
        };
        t.startOta = [this]() { startOtaCalls++; };
        t.handleOta = [this]() { handleOtaCalls++; };
        t.stopOta = [this]() { stopOtaCalls++; };
        t.notifyStatus = [this](const char* s) { statuses.emplace_back(s); };
        t.onEnterOta = [this]() { enterOtaCalls++; };
        t.onExitOta = [this]() { exitOtaCalls++; };
        t.logLine = [this](const char* m) { logs.emplace_back(m); };
        session.setTransports(t);
    }

    void sendByte(uint8_t b, uint32_t nowMs) {
        session.handleControlWrite(&b, 1, nowMs);
    }

    void sendText(const char* s, uint32_t nowMs) {
        session.handleControlWrite(reinterpret_cast<const uint8_t*>(s), std::strlen(s), nowMs);
    }
};

} // namespace

void setUp(void) {}
void tearDown(void) {}

void test_ota_command_parsing_and_status_formatters(void) {
    // Binary commands
    const uint8_t startByte = 0x01;
    const uint8_t stopByte = 0x00;
    const uint8_t badByte = 0x02;
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Start),
                          static_cast<int>(OtaProtocol::parseCommand(&startByte, 1)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Cancel),
                          static_cast<int>(OtaProtocol::parseCommand(&stopByte, 1)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Invalid),
                          static_cast<int>(OtaProtocol::parseCommand(&badByte, 1)));

    // Text commands (case-insensitive, trailing \r / \n trimmed)
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Start), static_cast<int>(parseStr("START")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Start), static_cast<int>(parseStr("start\n")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Start), static_cast<int>(parseStr("StArT\r\n")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Start), static_cast<int>(parseStr("1")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Start), static_cast<int>(parseStr("1\r\n")));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Cancel), static_cast<int>(parseStr("STOP")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Cancel), static_cast<int>(parseStr("stop\n")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Cancel), static_cast<int>(parseStr("CANCEL")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Cancel), static_cast<int>(parseStr("cancel\r\n")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Cancel), static_cast<int>(parseStr("0")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Cancel), static_cast<int>(parseStr("0\n")));

    // Invalid / empty / oversized payloads
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Invalid),
                          static_cast<int>(OtaProtocol::parseCommand(nullptr, 1)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Invalid),
                          static_cast<int>(OtaProtocol::parseCommand(&startByte, 0)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Invalid), static_cast<int>(parseStr("\r\n")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Invalid), static_cast<int>(parseStr("STARTX")));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaProtocol::Command::Invalid), static_cast<int>(parseStr("START_EXTRA_LONG_CMD")));

    // Status formatters
    char buf[OtaProtocol::kMaxStatusLen] = {};
    OtaProtocol::formatIdleStatus(nullptr, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("IDLE", buf);

    OtaProtocol::formatIdleStatus("wifi_timeout", buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("IDLE (err: wifi_timeout)", buf);

    OtaProtocol::formatReadyStatus("192.168.1.42", "exercise-bike", 3232, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("READY 192.168.1.42 exercise-bike.local:3232", buf);

    OtaProtocol::formatUpdatingStatus(40, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("UPDATING 40%", buf);

    OtaProtocol::formatErrorStatus("receive_error", buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("ERROR receive_error", buf);
}

void test_ota_cmd_queue_bounds_and_fifo(void) {
    OtaCmdQueue q;
    uint8_t valid[5] = {'S', 'T', 'A', 'R', 'T'};
    uint8_t tooBig[OtaProtocol::kMaxCmdLen + 1] = {};

    TEST_ASSERT_FALSE(q.push(nullptr, 1));
    TEST_ASSERT_FALSE(q.push(valid, 0));
    TEST_ASSERT_FALSE(q.push(tooBig, sizeof(tooBig)));
    TEST_ASSERT_EQUAL_UINT32(3, q.takeDroppedCount());
    TEST_ASSERT_EQUAL_UINT32(0, q.takeDroppedCount());

    for (size_t i = 0; i < OtaProtocol::kCmdQueueCapacity; i++) {
        uint8_t b = static_cast<uint8_t>(i);
        TEST_ASSERT_TRUE(q.push(&b, 1));
    }
    TEST_ASSERT_EQUAL_UINT(OtaProtocol::kCmdQueueCapacity, q.size());
    // Queue full -> drop without overwriting existing items
    TEST_ASSERT_FALSE(q.push(valid, 1));
    TEST_ASSERT_EQUAL_UINT32(1, q.takeDroppedCount());

    OtaCmdQueue::Entry out;
    for (size_t i = 0; i < OtaProtocol::kCmdQueueCapacity; i++) {
        TEST_ASSERT_TRUE(q.pop(out));
        TEST_ASSERT_EQUAL_UINT(1, out.len);
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(i), out.data[0]);
    }
    TEST_ASSERT_FALSE(q.pop(out));

    TEST_ASSERT_TRUE(q.push(valid, sizeof(valid)));
    q.clear();
    TEST_ASSERT_EQUAL_UINT(0, q.size());
    TEST_ASSERT_FALSE(q.pop(out));
}

void test_ota_session_happy_path_progress_and_cancel_lockout(void) {
    OtaSession::Config cfg;
    cfg.hostname = "exercise-bike";
    cfg.port = 3232;
    cfg.timeoutMs = 300000;
    cfg.wifiConnectTimeoutMs = 30000;
    OtaHarness h(cfg);

    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Idle),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_FALSE(h.session.isActive());
    TEST_ASSERT_EQUAL_STRING("IDLE", h.session.getStatusText());

    // Malformed write while Idle does nothing
    h.sendText("NOPE", 100);
    TEST_ASSERT_EQUAL_INT(0, h.enterOtaCalls);
    TEST_ASSERT_EQUAL_UINT(0, h.statuses.size());

    // Start command -> ConnectingWifi
    h.sendText("start\n", 1000);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::ConnectingWifi),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_TRUE(h.session.isActive());
    TEST_ASSERT_EQUAL_INT(1, h.enterOtaCalls);
    TEST_ASSERT_EQUAL_INT(1, h.startWifiCalls);
    TEST_ASSERT_EQUAL_STRING("CONNECTING", h.session.getStatusText());

    // Duplicate Start while ConnectingWifi is ignored
    h.sendByte(0x01, 1100);
    TEST_ASSERT_EQUAL_INT(1, h.startWifiCalls);

    // Wi-Fi connects -> Ready
    h.wifiConnected = true;
    h.session.tick(2500);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Ready),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_TRUE(h.session.isActive());
    TEST_ASSERT_EQUAL_INT(1, h.startOtaCalls);
    TEST_ASSERT_EQUAL_STRING("READY 192.168.1.42 exercise-bike.local:3232",
                             h.session.getStatusText());

    // Ready loop polls handleOta
    h.session.tick(2600);
    TEST_ASSERT_EQUAL_INT(1, h.handleOtaCalls);

    // OTA starts -> Updating (0%), throttles progress at 10% intervals, ignores Cancel
    h.session.onOtaStart();
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Updating),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_TRUE(h.session.isActive());
    TEST_ASSERT_EQUAL_STRING("UPDATING 0%", h.session.getStatusText());

    size_t statusCountBeforeProgress = h.statuses.size();
    h.session.onOtaProgress(5, 100); // 5% skipped
    TEST_ASSERT_EQUAL_UINT(statusCountBeforeProgress, h.statuses.size());

    h.session.onOtaProgress(10, 100); // 10% emitted
    TEST_ASSERT_EQUAL_STRING("UPDATING 10%", h.statuses.back().c_str());

    h.session.onOtaProgress(19, 100); // 19% skipped
    TEST_ASSERT_EQUAL_UINT(statusCountBeforeProgress + 1U, h.statuses.size());

    h.session.onOtaProgress(25, 100); // 25% emitted (next threshold becomes 30%)
    TEST_ASSERT_EQUAL_STRING("UPDATING 25%", h.statuses.back().c_str());

    // Cancel ignored during flash write
    h.sendText("CANCEL", 3000);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Updating),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_EQUAL_INT(0, h.stopOtaCalls);
    TEST_ASSERT_EQUAL_INT(0, h.stopWifiCalls);
    TEST_ASSERT_EQUAL_INT(0, h.exitOtaCalls);

    h.session.onOtaProgress(100, 100); // 100% emitted once
    TEST_ASSERT_EQUAL_STRING("UPDATING 100%", h.statuses.back().c_str());
    size_t countAt100 = h.statuses.size();
    h.session.onOtaEnd(); // Does not duplicate 100%
    TEST_ASSERT_EQUAL_UINT(countAt100, h.statuses.size());
}

void test_ota_session_timeouts_and_cancellations(void) {
    OtaSession::Config cfg;
    cfg.timeoutMs = 10000;
    cfg.wifiConnectTimeoutMs = 3000;

    // 1. Wi-Fi connect timeout -> ERROR wifi_timeout -> IDLE (err: wifi_timeout), no stopOta
    {
        OtaHarness h(cfg);
        h.sendByte(0x01, 1000);
        h.session.tick(3999);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::ConnectingWifi),
                              static_cast<int>(h.session.getState()));
        h.session.tick(4000);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Idle),
                              static_cast<int>(h.session.getState()));
        TEST_ASSERT_FALSE(h.session.isActive());
        TEST_ASSERT_EQUAL_INT(0, h.stopOtaCalls);
        TEST_ASSERT_EQUAL_INT(1, h.stopWifiCalls);
        TEST_ASSERT_EQUAL_INT(1, h.exitOtaCalls);
        TEST_ASSERT_EQUAL_STRING("wifi_timeout", h.session.getLastError());
        TEST_ASSERT_EQUAL_STRING("IDLE (err: wifi_timeout)", h.session.getStatusText());
        TEST_ASSERT_EQUAL_STRING("ERROR wifi_timeout", h.statuses[h.statuses.size() - 2].c_str());
        TEST_ASSERT_EQUAL_STRING("IDLE (err: wifi_timeout)", h.statuses.back().c_str());
    }

    // 2. Ready inactivity timeout -> stopOta + stopWifi + IDLE + onExitOta
    {
        OtaHarness h(cfg);
        h.sendByte(0x01, 0);
        h.wifiConnected = true;
        h.session.tick(1000);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Ready),
                              static_cast<int>(h.session.getState()));

        h.session.tick(10999);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Ready),
                              static_cast<int>(h.session.getState()));
        h.session.tick(11000);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Idle),
                              static_cast<int>(h.session.getState()));
        TEST_ASSERT_EQUAL_INT(1, h.stopOtaCalls);
        TEST_ASSERT_EQUAL_INT(1, h.stopWifiCalls);
        TEST_ASSERT_EQUAL_INT(1, h.exitOtaCalls);
        TEST_ASSERT_EQUAL_STRING("IDLE", h.session.getStatusText());
    }

    // 3. Explicit Cancel during ConnectingWifi -> stopWifi + onExitOta, no stopOta
    {
        OtaHarness h(cfg);
        h.sendText("1", 0);
        h.sendByte(0x00, 500);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Idle),
                              static_cast<int>(h.session.getState()));
        TEST_ASSERT_EQUAL_INT(0, h.stopOtaCalls);
        TEST_ASSERT_EQUAL_INT(1, h.stopWifiCalls);
        TEST_ASSERT_EQUAL_INT(1, h.exitOtaCalls);
        TEST_ASSERT_EQUAL_STRING("IDLE", h.session.getStatusText());
    }

    // 4. Explicit Cancel during Ready -> stopOta + stopWifi + onExitOta
    {
        OtaHarness h(cfg);
        h.sendText("START", 0);
        h.wifiConnected = true;
        h.session.tick(500);
        h.sendText("stop\r\n", 1000);
        TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Idle),
                              static_cast<int>(h.session.getState()));
        TEST_ASSERT_EQUAL_INT(1, h.stopOtaCalls);
        TEST_ASSERT_EQUAL_INT(1, h.stopWifiCalls);
        TEST_ASSERT_EQUAL_INT(1, h.exitOtaCalls);
        TEST_ASSERT_EQUAL_STRING("IDLE", h.session.getStatusText());
    }
}

void test_ota_session_ble_disconnect_persistence_and_error_reentry(void) {
    OtaHarness h;

    // BLE disconnect in ConnectingWifi, Ready, and Updating does NOT cancel OTA
    h.sendByte(0x01, 100);
    h.session.onBleDisconnect();
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::ConnectingWifi),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_EQUAL_INT(0, h.stopWifiCalls);

    h.wifiConnected = true;
    h.session.tick(200);
    h.session.onBleDisconnect();
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Ready),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_EQUAL_INT(0, h.stopOtaCalls);

    h.session.onOtaStart();
    h.session.onBleDisconnect();
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Updating),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_EQUAL_INT(0, h.exitOtaCalls);

    // OTA error tears down cleanly and allows re-entry without reboot
    h.session.onOtaError("receive_error");
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Idle),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_FALSE(h.session.isActive());
    TEST_ASSERT_EQUAL_INT(1, h.stopOtaCalls);
    TEST_ASSERT_EQUAL_INT(1, h.stopWifiCalls);
    TEST_ASSERT_EQUAL_INT(1, h.exitOtaCalls);
    TEST_ASSERT_EQUAL_STRING("receive_error", h.session.getLastError());
    TEST_ASSERT_EQUAL_STRING("IDLE (err: receive_error)", h.session.getStatusText());

    // Re-enter OTA mode cleanly
    h.sendByte(0x01, 1000);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::ConnectingWifi),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_EQUAL_STRING("", h.session.getLastError());
    TEST_ASSERT_EQUAL_STRING("CONNECTING", h.session.getStatusText());
    h.wifiConnected = true;
    h.session.tick(1500);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(OtaSession::State::Ready),
                          static_cast<int>(h.session.getState()));
    TEST_ASSERT_EQUAL_INT(2, h.startOtaCalls);
}

void test_ota_exit_error_visibility_and_wifi_ota_hooks(void) {
    OtaSession::Config cfg;
    cfg.wifiConnectTimeoutMs = 1000;
    OtaSession session(cfg);

    std::vector<std::string> exitErrors;
    OtaSession::Transports t;
    t.isWifiConnected = []() { return false; };
    t.onExitOta = [&]() {
        exitErrors.emplace_back(session.getLastError());
    };
    session.setTransports(t);

    // 1. Normal cancel teardown exposes empty lastError during onExitOta
    const uint8_t startByte = 0x01;
    const uint8_t cancelByte = 0x00;
    session.handleControlWrite(&startByte, 1, 100);
    session.handleControlWrite(&cancelByte, 1, 200);
    TEST_ASSERT_EQUAL_UINT(1, exitErrors.size());
    TEST_ASSERT_EQUAL_STRING("", exitErrors[0].c_str());

    // 2. Timeout error teardown exposes non-empty lastError ("wifi_timeout") during onExitOta
    session.handleControlWrite(&startByte, 1, 300);
    session.tick(1300);
    TEST_ASSERT_EQUAL_UINT(2, exitErrors.size());
    TEST_ASSERT_EQUAL_STRING("wifi_timeout", exitErrors[1].c_str());

    // 3. WifiOta wrapper exposes getLastError() and onOtaProgress() cleanly when OTA is disabled/native
    WifiOta ota;
    ota.onOtaProgress([]() {});
    TEST_ASSERT_EQUAL_STRING("", ota.getLastError());
}

int runUnityTests(void) {
    UNITY_BEGIN();
    RUN_TEST(test_ota_command_parsing_and_status_formatters);
    RUN_TEST(test_ota_cmd_queue_bounds_and_fifo);
    RUN_TEST(test_ota_session_happy_path_progress_and_cancel_lockout);
    RUN_TEST(test_ota_session_timeouts_and_cancellations);
    RUN_TEST(test_ota_session_ble_disconnect_persistence_and_error_reentry);
    RUN_TEST(test_ota_exit_error_visibility_and_wifi_ota_hooks);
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
