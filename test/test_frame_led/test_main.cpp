#ifdef ARDUINO
#include <Arduino.h>
#endif

#include <cstdint>
#include <vector>
#include <unity.h>

#include "frame_led.h"

namespace {

struct PinModeCall {
    uint8_t pin;
    uint8_t mode;
};

struct AnalogWriteCall {
    uint8_t pin;
    int value;
};

std::vector<PinModeCall> gPinModeCalls;
std::vector<AnalogWriteCall> gAnalogWriteCalls;

void mockPinMode(uint8_t pin, uint8_t mode) {
    gPinModeCalls.push_back({pin, mode});
}

void mockAnalogWrite(uint8_t pin, int value) {
    gAnalogWriteCalls.push_back({pin, value});
}

void resetMocks() {
    gPinModeCalls.clear();
    gAnalogWriteCalls.clear();
}

FrameLed makeLed(const FrameLedConfig& cfg) {
    FrameLed led(cfg);
    led.setHardwareWriters(mockAnalogWrite, mockPinMode);
    return led;
}

} // namespace

void setUp(void) {
    resetMocks();
}

void tearDown(void) {}

void test_init_active_high_and_unwired_noop(void) {
    FrameLedConfig cfg;
    cfg.pin = 10;
    cfg.activeHigh = true;
    cfg.pwmResolutionBits = 8;
    cfg.maxBrightness = 200;

    FrameLed led = makeLed(cfg);
    led.begin(1000);

    TEST_ASSERT_EQUAL_UINT(1, gPinModeCalls.size());
    TEST_ASSERT_EQUAL_UINT8(10, gPinModeCalls[0].pin);
    TEST_ASSERT_EQUAL_UINT8(OUTPUT, gPinModeCalls[0].mode);
    TEST_ASSERT_EQUAL_UINT(1, gAnalogWriteCalls.size());
    TEST_ASSERT_EQUAL_UINT8(10, gAnalogWriteCalls[0].pin);
    TEST_ASSERT_EQUAL_INT(0, gAnalogWriteCalls[0].value);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());

    // Unwired (-1) must perform zero hardware writes
    resetMocks();
    FrameLedConfig unwiredCfg;
    unwiredCfg.pin = FrameLed::kNoPin;
    FrameLed unwired = makeLed(unwiredCfg);
    unwired.begin(1000);
    FrameLedInputs in;
    in.bleConnected = true;
    unwired.update(1010, in);

    TEST_ASSERT_FALSE(unwired.hasPin());
    TEST_ASSERT_TRUE(gPinModeCalls.empty());
    TEST_ASSERT_TRUE(gAnalogWriteCalls.empty());
}

void test_polarity_inversion_and_brightness_ceiling(void) {
    // Active-low, 8-bit, maxBrightness = 200 -> off = 255, full = 55
    FrameLedConfig cfg;
    cfg.pin = 10;
    cfg.activeHigh = false;
    cfg.pwmResolutionBits = 8;
    cfg.maxBrightness = 200;

    FrameLed led = makeLed(cfg);
    led.begin(0);
    TEST_ASSERT_EQUAL_INT(255, gAnalogWriteCalls.back().value);

    FrameLedInputs in;
    in.bleConnected = true;
    led.update(10, in);
    TEST_ASSERT_EQUAL_INT(55, gAnalogWriteCalls.back().value);
    TEST_ASSERT_EQUAL_UINT8(255, led.getLogicalBrightness());

    // Active-high with maxBrightness = 180 -> full = 180
    resetMocks();
    cfg.activeHigh = true;
    cfg.maxBrightness = 180;
    FrameLed ledHigh = makeLed(cfg);
    ledHigh.begin(0);
    ledHigh.update(10, in);
    TEST_ASSERT_EQUAL_INT(180, gAnalogWriteCalls.back().value);

    // Active-low with maxBrightness = 180 -> full = 75
    resetMocks();
    cfg.activeHigh = false;
    FrameLed ledLow = makeLed(cfg);
    ledLow.begin(0);
    ledLow.update(10, in);
    TEST_ASSERT_EQUAL_INT(75, gAnalogWriteCalls.back().value);
}

void test_redundant_pwm_writes_are_suppressed(void) {
    FrameLedConfig cfg;
    cfg.pin = 10;
    cfg.maxBrightness = 200;

    FrameLed led = makeLed(cfg);
    led.begin(0);
    TEST_ASSERT_EQUAL_UINT(1, gAnalogWriteCalls.size()); // unconditional init write

    FrameLedInputs in;
    in.bleConnected = true;
    led.update(10, in); // transitions 0 -> 200
    TEST_ASSERT_EQUAL_UINT(2, gAnalogWriteCalls.size());
    TEST_ASSERT_EQUAL_INT(200, gAnalogWriteCalls.back().value);

    // Subsequent unchanged ticks must not write again
    led.update(20, in);
    led.update(30, in);
    led.update(500, in);
    TEST_ASSERT_EQUAL_UINT(2, gAnalogWriteCalls.size());
}

void test_ota_waveforms_and_error_latch(void) {
    FrameLedConfig cfg;
    cfg.pin = 10;
    cfg.maxBrightness = 200;
    cfg.otaErrorLatchMs = 5000;

    FrameLed led = makeLed(cfg);
    led.begin(0);

    // OtaConnecting: 2 Hz (250 ms on / 250 ms off), starts cleanly at phase 0 even at t=1337
    FrameLedInputs in;
    in.otaState = FrameLedOtaState::ConnectingWifi;
    led.update(1337, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::OtaConnecting), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(1337 + 250, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());
    led.update(1337 + 500, in);
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());

    // OtaReady: 1500 ms double-blink heartbeat (0..120 on, 120..240 off, 240..360 on, 360..1500 off)
    in.otaState = FrameLedOtaState::Ready;
    led.update(2000, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::OtaReady), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(2120, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());
    led.update(2240, in);
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(2360, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());
    led.update(3499, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());
    led.update(3500, in);
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());

    // OtaUpdating: 4 Hz (125 ms on / 125 ms off)
    in.otaState = FrameLedOtaState::Updating;
    led.update(4000, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::OtaUpdating), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(4125, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());
    led.update(4250, in);
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(4375, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());

    // OtaError latch: triple burst (0..80, 160..240, 320..400) for 5000 ms after exiting to Idle
    in.otaState = FrameLedOtaState::Idle;
    in.bleConnected = true;
    led.triggerOtaError(5000);
    led.update(5000, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::OtaError), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(5080, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());
    led.update(5160, in);
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(5240, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());
    led.update(5320, in);
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(5400, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());

    // Expires at 5000 + 5000 = 10000 ms -> reverts to BleConnected
    led.update(10000, in);
    TEST_ASSERT_FALSE(led.isOtaErrorActive());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::BleConnected), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
}

void test_ble_advertising_pairing_burst_and_priority_arbitration(void) {
    FrameLedConfig cfg;
    cfg.pin = 10;
    cfg.maxBrightness = 200;
    cfg.blePairingLatchMs = 1200;

    FrameLed led = makeLed(cfg);
    led.begin(0);

    // BLE Advertising: 500 ms on / 1500 ms off
    FrameLedInputs in;
    led.update(100, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::BleAdvertising), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(600, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());
    led.update(2099, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());
    led.update(2100, in);
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());

    // Client connects -> BlePairing 5 Hz quick-blink (100 ms on / 100 ms off) for 1200 ms
    in.bleConnected = true;
    in.echelonConnected = true;
    led.triggerBlePairing(3000);
    led.update(3000, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::BlePairing), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(3100, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());
    led.update(3200, in);
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());

    // After 1200 ms -> settles to steady BleConnected
    led.update(4200, in);
    TEST_ASSERT_FALSE(led.isBlePairingActive());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::BleConnected), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());

    // Echelon 0x71 override preempts BleConnected
    const uint8_t offPayload[1] = {0x00};
    led.setEchelonOverride(offPayload, sizeof(offPayload), 4300);
    led.update(4300, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::EchelonOverride), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());

    // Second BLE client pairs while Echelon override is active -> BlePairing flashes then returns to override
    led.triggerBlePairing(4500);
    led.update(4500, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::BlePairing), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(200, led.getLastRawPwm());
    led.update(5700, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::EchelonOverride), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());

    // Wi-Fi OTA preempts both BlePairing and EchelonOverride
    led.triggerBlePairing(6000);
    in.otaState = FrameLedOtaState::ConnectingWifi;
    led.update(6000, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::OtaConnecting), static_cast<int>(led.getMode()));

    // Echelon disconnect clears override and restores BLE Advertising once OTA & pairing clear
    in.otaState = FrameLedOtaState::Idle;
    in.bleConnected = false;
    in.echelonConnected = false;
    led.clearEchelonOverride();
    led.update(7300, in);
    TEST_ASSERT_FALSE(led.isEchelonOverrideActive());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::BleAdvertising), static_cast<int>(led.getMode()));
}

void test_standby_breathing_wake_and_rollover_safety(void) {
    FrameLedConfig cfg;
    cfg.pin = 10;
    cfg.maxBrightness = 255;
    cfg.standbyPeakBrightness = 32;
    cfg.standbyTimeoutMs = 60000;

    FrameLed led = makeLed(cfg);
    led.begin(0);

    FrameLedInputs in;
    led.update(59999, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::BleAdvertising), static_cast<int>(led.getMode()));

    // At 60000 ms -> enters Standby and ramps smoothly over 4000 ms
    led.update(60000, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::Standby), static_cast<int>(led.getMode()));
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());

    led.update(61000, in);
    TEST_ASSERT_EQUAL_INT(16, led.getLastRawPwm());

    led.update(62000, in);
    TEST_ASSERT_EQUAL_INT(32, led.getLastRawPwm());

    led.update(63000, in);
    TEST_ASSERT_EQUAL_INT(16, led.getLastRawPwm());

    led.update(64000, in);
    TEST_ASSERT_EQUAL_INT(0, led.getLastRawPwm());

    // Pedaling / activity wakes immediately
    in.activityDetected = true;
    led.update(64500, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::BleAdvertising), static_cast<int>(led.getMode()));

    // Encoder activity via notifyActivity wakes from Standby
    in.activityDetected = false;
    led.update(64500 + 60000, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::Standby), static_cast<int>(led.getMode()));
    led.notifyActivity(64500 + 60500);
    led.update(64500 + 60500, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::BleAdvertising), static_cast<int>(led.getMode()));

    // 32-bit millis() wraparound safety: 0xFFFFF000 -> 0x00000500 is 5376 ms (< 60000 ms)
    led.notifyActivity(0xFFFFF000U);
    led.update(0x00000500U, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::BleAdvertising), static_cast<int>(led.getMode()));
    led.update(static_cast<uint32_t>(0xFFFFF000U + 60000U), in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::Standby), static_cast<int>(led.getMode()));

    // standbyPeakBrightness == 0 turns LED completely off in Standby
    cfg.standbyPeakBrightness = 0;
    FrameLed ledOff = makeLed(cfg);
    ledOff.begin(0);
    ledOff.update(60000, in);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FrameLedMode::Standby), static_cast<int>(ledOff.getMode()));
    TEST_ASSERT_EQUAL_INT(0, ledOff.getLastRawPwm());
    ledOff.update(62000, in);
    TEST_ASSERT_EQUAL_INT(0, ledOff.getLastRawPwm());
}

void test_echelon_0x71_payload_mapping(void) {
    uint8_t out = 99;

    // Empty / null rejected
    TEST_ASSERT_FALSE(FrameLed::mapEchelonPayload(nullptr, 1, out));
    const uint8_t dummy[1] = {0x01};
    TEST_ASSERT_FALSE(FrameLed::mapEchelonPayload(dummy, 0, out));

    // All-zero payloads map to 0 (off)
    const uint8_t zero1[1] = {0x00};
    TEST_ASSERT_TRUE(FrameLed::mapEchelonPayload(zero1, 1, out));
    TEST_ASSERT_EQUAL_UINT8(0, out);

    const uint8_t zero3[3] = {0x00, 0x00, 0x00};
    TEST_ASSERT_TRUE(FrameLed::mapEchelonPayload(zero3, 3, out));
    TEST_ASSERT_EQUAL_UINT8(0, out);

    // 1-byte and 2-byte non-zero payloads map to 255
    const uint8_t oneByte[1] = {0x02};
    TEST_ASSERT_TRUE(FrameLed::mapEchelonPayload(oneByte, 1, out));
    TEST_ASSERT_EQUAL_UINT8(255, out);

    const uint8_t twoBytes[2] = {0x00, 0x05};
    TEST_ASSERT_TRUE(FrameLed::mapEchelonPayload(twoBytes, 2, out));
    TEST_ASSERT_EQUAL_UINT8(255, out);

    // 3-byte RGB maps via max(R, G, B) with visible floor
    const uint8_t midGreen[3] = {0x00, 0x80, 0x00};
    TEST_ASSERT_TRUE(FrameLed::mapEchelonPayload(midGreen, 3, out));
    TEST_ASSERT_EQUAL_UINT8(0x80, out);

    const uint8_t pureBlue[3] = {0x00, 0x00, 0xFF};
    TEST_ASSERT_TRUE(FrameLed::mapEchelonPayload(pureBlue, 3, out));
    TEST_ASSERT_EQUAL_UINT8(255, out);

    const uint8_t veryDim[3] = {0x01, 0x00, 0x00};
    TEST_ASSERT_TRUE(FrameLed::mapEchelonPayload(veryDim, 3, out));
    TEST_ASSERT_EQUAL_UINT8(FrameLed::kMinVisibleOverride, out);

    // Verify end-to-end scaling with maxBrightness = 200 for {0x00, 0x80, 0x00}
    FrameLedConfig cfg;
    cfg.pin = 10;
    cfg.maxBrightness = 200;
    FrameLed led = makeLed(cfg);
    led.begin(0);
    led.setEchelonOverride(midGreen, sizeof(midGreen), 10);
    FrameLedInputs in;
    in.bleConnected = true;
    in.echelonConnected = true;
    led.update(10, in);
    // (128 * 200 + 127) / 255 = 100
    TEST_ASSERT_EQUAL_INT(100, led.getLastRawPwm());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_init_active_high_and_unwired_noop);
    RUN_TEST(test_polarity_inversion_and_brightness_ceiling);
    RUN_TEST(test_redundant_pwm_writes_are_suppressed);
    RUN_TEST(test_ota_waveforms_and_error_latch);
    RUN_TEST(test_ble_advertising_pairing_burst_and_priority_arbitration);
    RUN_TEST(test_standby_breathing_wake_and_rollover_safety);
    RUN_TEST(test_echelon_0x71_payload_mapping);
    return UNITY_END();
}
