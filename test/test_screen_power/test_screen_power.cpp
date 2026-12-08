#ifdef ARDUINO
#include <Arduino.h>
#endif

#include <cstdint>
#include <vector>
#include <unity.h>

#include "screen_power.h"

namespace {

struct PinModeCall {
    uint8_t pin;
    uint8_t mode;
};

struct DigitalWriteCall {
    uint8_t pin;
    uint8_t value;
};

std::vector<PinModeCall> gPinModeCalls;
std::vector<DigitalWriteCall> gDigitalWriteCalls;

void mockPinMode(uint8_t pin, uint8_t mode) {
    gPinModeCalls.push_back({pin, mode});
}

void mockDigitalWrite(uint8_t pin, uint8_t value) {
    gDigitalWriteCalls.push_back({pin, value});
}

void resetMocks() {
    gPinModeCalls.clear();
    gDigitalWriteCalls.clear();
}

ScreenPower makeScreenPower(const ScreenPowerConfig& cfg) {
    ScreenPower sp(cfg);
    sp.setHardwareWriters(mockDigitalWrite, mockPinMode);
    return sp;
}

} // namespace

void setUp(void) {
    resetMocks();
}

void tearDown(void) {}

void test_init_active_high_and_unwired_noop(void) {
    ScreenPowerConfig cfg;
    cfg.pin = 18;
    cfg.activeHigh = true;

    ScreenPower sp = makeScreenPower(cfg);
    TEST_ASSERT_TRUE(sp.hasPin());
    TEST_ASSERT_EQUAL_INT(18, sp.getPin());
    TEST_ASSERT_EQUAL_UINT32(600000U, sp.getConfig().standbyTimeoutMs);

    sp.begin(100);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    TEST_ASSERT_FALSE(sp.isStandby());
    TEST_ASSERT_EQUAL_UINT(1, gPinModeCalls.size());
    TEST_ASSERT_EQUAL_UINT8(18, gPinModeCalls[0].pin);
    TEST_ASSERT_EQUAL_UINT8(OUTPUT, gPinModeCalls[0].mode);
    TEST_ASSERT_EQUAL_UINT(1, gDigitalWriteCalls.size());
    TEST_ASSERT_EQUAL_UINT8(18, gDigitalWriteCalls[0].pin);
    TEST_ASSERT_EQUAL_UINT8(HIGH, gDigitalWriteCalls[0].value);
    TEST_ASSERT_EQUAL_UINT8(HIGH, sp.getLastWrittenLevel());

    // Unwired (-1) tracks logical awake/standby state with zero hardware writes
    resetMocks();
    ScreenPowerConfig unwiredCfg;
    unwiredCfg.pin = ScreenPower::kNoPin;
    ScreenPower unwired = makeScreenPower(unwiredCfg);
    TEST_ASSERT_FALSE(unwired.hasPin());

    unwired.begin(0);
    TEST_ASSERT_TRUE(unwired.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT(0, gPinModeCalls.size());
    TEST_ASSERT_EQUAL_UINT(0, gDigitalWriteCalls.size());

    ScreenPowerInputs idle;
    unwired.update(600000U, idle);
    TEST_ASSERT_FALSE(unwired.isPoweredOn());
    TEST_ASSERT_TRUE(unwired.isStandby());
    TEST_ASSERT_EQUAL_UINT(0, gDigitalWriteCalls.size());

    unwired.notifyActivity(600500U);
    TEST_ASSERT_TRUE(unwired.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT(0, gDigitalWriteCalls.size());
}

void test_active_low_polarity_inversion(void) {
    ScreenPowerConfig cfg;
    cfg.pin = 18;
    cfg.activeHigh = false;
    cfg.standbyTimeoutMs = 10000;

    ScreenPower sp = makeScreenPower(cfg);
    sp.begin(0);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT(1, gDigitalWriteCalls.size());
    TEST_ASSERT_EQUAL_UINT8(LOW, gDigitalWriteCalls[0].value);
    TEST_ASSERT_EQUAL_UINT8(LOW, sp.getLastWrittenLevel());

    ScreenPowerInputs idle;
    sp.update(10000, idle);
    TEST_ASSERT_TRUE(sp.isStandby());
    TEST_ASSERT_EQUAL_UINT(2, gDigitalWriteCalls.size());
    TEST_ASSERT_EQUAL_UINT8(HIGH, gDigitalWriteCalls[1].value);
    TEST_ASSERT_EQUAL_UINT8(HIGH, sp.getLastWrittenLevel());

    sp.notifyActivity(12000);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT(3, gDigitalWriteCalls.size());
    TEST_ASSERT_EQUAL_UINT8(LOW, gDigitalWriteCalls[2].value);
}

void test_redundant_digital_writes_are_suppressed(void) {
    ScreenPowerConfig cfg;
    cfg.pin = 18;
    cfg.activeHigh = true;
    cfg.standbyTimeoutMs = 600000;

    ScreenPower sp = makeScreenPower(cfg);
    sp.begin(0);
    TEST_ASSERT_EQUAL_UINT(1, gDigitalWriteCalls.size());

    ScreenPowerInputs idle;
    for (uint32_t t = 10; t < 600000; t += 10000) {
        sp.update(t, idle);
    }
    // Still awake -> zero additional writes
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT(1, gDigitalWriteCalls.size());

    // Enter standby -> exactly one write (LOW)
    sp.update(600000, idle);
    TEST_ASSERT_TRUE(sp.isStandby());
    TEST_ASSERT_EQUAL_UINT(2, gDigitalWriteCalls.size());
    TEST_ASSERT_EQUAL_UINT8(LOW, gDigitalWriteCalls[1].value);

    // Stay in standby -> zero additional writes
    sp.update(610000, idle);
    sp.update(700000, idle);
    TEST_ASSERT_EQUAL_UINT(2, gDigitalWriteCalls.size());

    // Wake -> exactly one write (HIGH)
    sp.notifyActivity(705000);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT(3, gDigitalWriteCalls.size());
    TEST_ASSERT_EQUAL_UINT8(HIGH, gDigitalWriteCalls[2].value);

    // Subsequent notifyActivity while already awake -> zero additional writes
    sp.notifyActivity(706000);
    sp.update(706010, idle);
    TEST_ASSERT_EQUAL_UINT(3, gDigitalWriteCalls.size());
}

void test_extended_standby_timeout_independent_of_frame_led_and_zero_always_on(void) {
    ScreenPowerConfig cfg;
    cfg.pin = 18;
    // Default 600000 ms (10 minutes)
    ScreenPower sp = makeScreenPower(cfg);
    sp.begin(0);

    ScreenPowerInputs idle;
    // After 120 s (well past FrameLed's 60 s standby), screen remains ON
    sp.update(120000U, idle);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT8(HIGH, sp.getLastWrittenLevel());

    // Just before 600 s, still ON
    sp.update(599999U, idle);
    TEST_ASSERT_TRUE(sp.isPoweredOn());

    // At 600 s, screen cuts OFF
    sp.update(600000U, idle);
    TEST_ASSERT_FALSE(sp.isPoweredOn());
    TEST_ASSERT_TRUE(sp.isStandby());
    TEST_ASSERT_EQUAL_UINT8(LOW, sp.getLastWrittenLevel());

    // Timeout = 0 disables automatic shutoff
    resetMocks();
    ScreenPowerConfig alwaysOnCfg;
    alwaysOnCfg.pin = 18;
    alwaysOnCfg.standbyTimeoutMs = 0;
    ScreenPower alwaysOn = makeScreenPower(alwaysOnCfg);
    alwaysOn.begin(0);
    alwaysOn.update(600000U, idle);
    alwaysOn.update(3600000U, idle);
    alwaysOn.update(0x7FFFFFFFU, idle);
    TEST_ASSERT_TRUE(alwaysOn.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT(1, gDigitalWriteCalls.size());
}

void test_wake_triggers_via_notify_activity_cadence_streaming_and_ota(void) {
    ScreenPowerConfig cfg;
    cfg.pin = 18;
    cfg.standbyTimeoutMs = 600000;

    ScreenPower sp = makeScreenPower(cfg);
    sp.begin(0);

    ScreenPowerInputs idle;
    // Enter standby at t = 600000
    sp.update(600000U, idle);
    TEST_ASSERT_TRUE(sp.isStandby());

    // Wake via activityDetected (e.g., crank cadence > 0 or Echelon workout streaming)
    ScreenPowerInputs active;
    active.activityDetected = true;
    sp.update(650000U, active);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT8(HIGH, sp.getLastWrittenLevel());

    // Remains powered while activityDetected holds beyond 600 s
    sp.update(1300000U, active);
    TEST_ASSERT_TRUE(sp.isPoweredOn());

    // After activity stops, full 600 s timeout starts from last active tick (1300000)
    sp.update(1899999U, idle);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    sp.update(1900000U, idle);
    TEST_ASSERT_TRUE(sp.isStandby());

    // Wake via otaActive and stay powered while OTA runs past timeout
    ScreenPowerInputs ota;
    ota.otaActive = true;
    sp.update(1950000U, ota);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    sp.update(2600000U, ota);
    TEST_ASSERT_TRUE(sp.isPoweredOn());

    // After OTA finishes, idle for 600 s enters standby again
    sp.update(3200000U, idle);
    TEST_ASSERT_TRUE(sp.isStandby());

    // Wake via notifyActivity (encoder / BLE connect/disconnect / BLE resistance / 0x71 / serial)
    sp.notifyActivity(3250000U);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT8(HIGH, sp.getLastWrittenLevel());
    sp.update(3849999U, idle);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    sp.update(3850000U, idle);
    TEST_ASSERT_TRUE(sp.isStandby());
}

void test_wraparound_safe_32bit_millis_rollover(void) {
    ScreenPowerConfig cfg;
    cfg.pin = 18;
    cfg.standbyTimeoutMs = 600000;

    ScreenPower sp = makeScreenPower(cfg);
    sp.begin(0xFFFFF000U);

    ScreenPowerInputs idle;
    // 0x00001000 - 0xFFFFF000 = 0x2000 = 8192 ms elapsed -> must stay awake
    sp.update(0x00001000U, idle);
    TEST_ASSERT_TRUE(sp.isPoweredOn());
    TEST_ASSERT_EQUAL_UINT8(HIGH, sp.getLastWrittenLevel());

    // Still awake at 599999 ms after 0xFFFFF000
    uint32_t justBefore = 0xFFFFF000U + 599999U;
    sp.update(justBefore, idle);
    TEST_ASSERT_TRUE(sp.isPoweredOn());

    // Enters standby cleanly at exactly 600000 ms after 0xFFFFF000
    uint32_t atTimeout = 0xFFFFF000U + 600000U;
    sp.update(atTimeout, idle);
    TEST_ASSERT_TRUE(sp.isStandby());
    TEST_ASSERT_EQUAL_UINT8(LOW, sp.getLastWrittenLevel());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_init_active_high_and_unwired_noop);
    RUN_TEST(test_active_low_polarity_inversion);
    RUN_TEST(test_redundant_digital_writes_are_suppressed);
    RUN_TEST(test_extended_standby_timeout_independent_of_frame_led_and_zero_always_on);
    RUN_TEST(test_wake_triggers_via_notify_activity_cadence_streaming_and_ota);
    RUN_TEST(test_wraparound_safe_32bit_millis_rollover);
    return UNITY_END();
}
