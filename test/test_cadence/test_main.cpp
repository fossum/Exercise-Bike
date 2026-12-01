#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <unity.h>
#include "cadence_sensor.h"
#include "pins.h"

namespace {
uint32_t fakeNowMs = 0;
uint32_t readFakeMillis() {
    return fakeNowMs;
}
} // namespace

void setUp(void) {
    fakeNowMs = 0;
}

void tearDown(void) {}

void test_cadence_initial_and_first_pulse_priming(void) {
    CadenceSensor sensor(CADENCE_PIN);
    TEST_ASSERT_EQUAL_UINT16(0, sensor.getRpm(0));
    TEST_ASSERT_EQUAL_UINT32(0, sensor.getRevolutions());

    // First pulse at t == 0 (millis() == 0 boot edge case) primes state without bogus RPM
    sensor.recordPulseMs(0);
    CadenceSensor::Snapshot snap = sensor.getSnapshot(0);
    TEST_ASSERT_EQUAL_UINT16(0, snap.rpm);
    TEST_ASSERT_EQUAL_UINT32(1, snap.revolutions);

    // Second pulse 1000ms later => 60 RPM
    sensor.recordPulseMs(1000);
    snap = sensor.getSnapshot(1000);
    TEST_ASSERT_EQUAL_UINT16(60, snap.rpm);
    TEST_ASSERT_EQUAL_UINT32(2, snap.revolutions);
}

void test_cadence_debounce_and_max_rpm_alignment(void) {
    CadenceSensor sensor(CADENCE_PIN); // default 240ms debounce, 3000ms timeout
    sensor.recordPulseMs(1000);
    sensor.recordPulseMs(2000); // 60 RPM
    TEST_ASSERT_EQUAL_UINT16(60, sensor.getRpm(2000));
    TEST_ASSERT_EQUAL_UINT32(2, sensor.getRevolutions());

    // Reed-switch release bounce at +180ms (< 240ms default debounce) must be ignored
    sensor.recordPulseMs(2180);
    TEST_ASSERT_EQUAL_UINT16(60, sensor.getRpm(2180));
    TEST_ASSERT_EQUAL_UINT32(2, sensor.getRevolutions());

    // Valid fast pedal stroke at +240ms => 250 RPM ceiling
    sensor.recordPulseMs(2240);
    TEST_ASSERT_EQUAL_UINT16(250, sensor.getRpm(2240));
    TEST_ASSERT_EQUAL_UINT32(3, sensor.getRevolutions());

    // Even with custom 0ms debounce, dtMs == 0 same-millisecond pulse is ignored safely
    CadenceSensor zeroDebounce(CADENCE_PIN, 0, 3000);
    zeroDebounce.recordPulseMs(500);
    zeroDebounce.recordPulseMs(1100); // 600ms => 100 RPM
    TEST_ASSERT_EQUAL_UINT16(100, zeroDebounce.getRpm(1100));
    zeroDebounce.recordPulseMs(1100); // dtMs == 0 must not zero RPM or double-count
    TEST_ASSERT_EQUAL_UINT16(100, zeroDebounce.getRpm(1100));
    TEST_ASSERT_EQUAL_UINT32(2, zeroDebounce.getRevolutions());

    // Custom low debounce (100ms => 600 RPM) still clamps at kMaxRpm (250)
    CadenceSensor lowDebounce(CADENCE_PIN, 100, 3000);
    lowDebounce.recordPulseMs(1000);
    lowDebounce.recordPulseMs(1150);
    TEST_ASSERT_EQUAL_UINT16(250, lowDebounce.getRpm(1150));
}

void test_cadence_isr_preemption_backward_skew_does_not_underflow(void) {
    CadenceSensor sensor(CADENCE_PIN);
    sensor.recordPulseMs(1000);
    sensor.recordPulseMs(1750); // 750ms => 80 RPM

    // Simulate caller sampling nowMs = 1749 right before ISR updates _lastPulseMs = 1750:
    // previously (1749U - 1750U) underflowed uint32_t to 0xFFFFFFFF > 3000 and returned 0 RPM!
    TEST_ASSERT_EQUAL_UINT16(80, sensor.getRpm(1749));
}

void test_cadence_stop_timeout_latches_against_rollover(void) {
    CadenceSensor sensor(CADENCE_PIN);
    sensor.setMillisReader(readFakeMillis);

    fakeNowMs = 1000;
    sensor.recordPulseMs(fakeNowMs);
    fakeNowMs = 1600; // 600ms => 100 RPM
    sensor.recordPulseMs(fakeNowMs);
    TEST_ASSERT_EQUAL_UINT16(100, sensor.getRpm());

    // Exactly at 3000ms stopTimeoutMs boundary: still active
    fakeNowMs = 4600;
    TEST_ASSERT_EQUAL_UINT16(100, sensor.getRpm());

    // At 3001ms: drops to 0 RPM and latches stopped state
    fakeNowMs = 4601;
    TEST_ASSERT_EQUAL_UINT16(0, sensor.getRpm());

    // When uint32_t millis() wraps back to 1700 (~49.7 days later), latched stop state
    // prevents phantom 100 RPM replay and treats the next pulse as a fresh priming pulse.
    fakeNowMs = 1700;
    TEST_ASSERT_EQUAL_UINT16(0, sensor.getRpm());
    sensor.recordPulseMs(1700);
    TEST_ASSERT_EQUAL_UINT16(0, sensor.getRpm());
    TEST_ASSERT_EQUAL_UINT32(3, sensor.getRevolutions());

    fakeNowMs = 2700;
    sensor.recordPulseMs(2700);
    TEST_ASSERT_EQUAL_UINT16(60, sensor.getRpm());
    TEST_ASSERT_EQUAL_UINT32(4, sensor.getRevolutions());

    sensor.resetRevolutions();
    TEST_ASSERT_EQUAL_UINT32(0, sensor.getRevolutions());
}

void test_cadence_snapshot_exposes_last_pulse_and_has_pulse(void) {
    CadenceSensor sensor(CADENCE_PIN);

    // Before first pulse
    CadenceSensor::Snapshot snap = sensor.getSnapshot(0);
    TEST_ASSERT_EQUAL_UINT16(0, snap.rpm);
    TEST_ASSERT_EQUAL_UINT32(0, snap.revolutions);
    TEST_ASSERT_EQUAL_UINT32(0, snap.lastPulseMs);
    TEST_ASSERT_FALSE(snap.hasPulse);

    // After priming pulse
    sensor.recordPulseMs(3000);
    snap = sensor.getSnapshot(3000);
    TEST_ASSERT_EQUAL_UINT16(0, snap.rpm);
    TEST_ASSERT_EQUAL_UINT32(1, snap.revolutions);
    TEST_ASSERT_EQUAL_UINT32(3000, snap.lastPulseMs);
    TEST_ASSERT_TRUE(snap.hasPulse);

    // After second pulse at t = 4000ms => 60 RPM
    sensor.recordPulseMs(4000);
    snap = sensor.getSnapshot(4000);
    TEST_ASSERT_EQUAL_UINT16(60, snap.rpm);
    TEST_ASSERT_EQUAL_UINT32(2, snap.revolutions);
    TEST_ASSERT_EQUAL_UINT32(4000, snap.lastPulseMs);
    TEST_ASSERT_TRUE(snap.hasPulse);

    // Sub-second backward ISR skew preserves lastPulseMs and hasPulse == true
    snap = sensor.getSnapshot(3999);
    TEST_ASSERT_EQUAL_UINT16(60, snap.rpm);
    TEST_ASSERT_EQUAL_UINT32(2, snap.revolutions);
    TEST_ASSERT_EQUAL_UINT32(4000, snap.lastPulseMs);
    TEST_ASSERT_TRUE(snap.hasPulse);

    // After stop timeout (> 3000ms), rpm drops to 0, hasPulse latches false, lastPulseMs preserved
    snap = sensor.getSnapshot(8000);
    TEST_ASSERT_EQUAL_UINT16(0, snap.rpm);
    TEST_ASSERT_EQUAL_UINT32(2, snap.revolutions);
    TEST_ASSERT_EQUAL_UINT32(4000, snap.lastPulseMs);
    TEST_ASSERT_FALSE(snap.hasPulse);

    // Subsequent stationary reads keep lastPulseMs stable
    snap = sensor.getSnapshot(15000);
    TEST_ASSERT_EQUAL_UINT16(0, snap.rpm);
    TEST_ASSERT_EQUAL_UINT32(2, snap.revolutions);
    TEST_ASSERT_EQUAL_UINT32(4000, snap.lastPulseMs);
    TEST_ASSERT_FALSE(snap.hasPulse);
}

int runUnityTests(void) {
    UNITY_BEGIN();
    RUN_TEST(test_cadence_initial_and_first_pulse_priming);
    RUN_TEST(test_cadence_debounce_and_max_rpm_alignment);
    RUN_TEST(test_cadence_isr_preemption_backward_skew_does_not_underflow);
    RUN_TEST(test_cadence_stop_timeout_latches_against_rollover);
    RUN_TEST(test_cadence_snapshot_exposes_last_pulse_and_has_pulse);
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
