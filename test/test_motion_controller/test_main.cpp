#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <unity.h>

#include "motion_controller.h"

void setUp(void) {}
void tearDown(void) {}

void test_soft_start_acceleration_to_cruise(void) {
  MotionController ctrl;

  // First active tick from rest starts at minSpeedPercent (35%)
  MotionOutput out = ctrl.update(500, 1500, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Forward), static_cast<int>(out.direction));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::Running), static_cast<int>(ctrl.getState()));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 35.0f, out.speedPercent);

  // Each 10 ms tick ramps +1.8% ((80 - 35) / 250 * 10); after 250 ms reaches 80%
  for (int i = 0; i < 10; i++) {
    out = ctrl.update(500, 1500, 10);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 53.0f, out.speedPercent);

  for (int i = 0; i < 15; i++) {
    out = ctrl.update(500, 1500, 10);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 80.0f, out.speedPercent);

  // Cruise speed stays capped at 80%
  out = ctrl.update(500, 1500, 10);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 80.0f, out.speedPercent);

  // Huge dtMs is clamped to maxStepDtMs (100 ms): from fresh reset, 100 ms step after start = +18%
  ctrl.reset();
  ctrl.update(500, 1500, 10);
  out = ctrl.update(500, 1500, 500);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 53.0f, out.speedPercent);
}

void test_distance_based_and_rate_limited_deceleration(void) {
  MotionController ctrl;

  // Ramp to full 80% cruise
  ctrl.update(500, 1500, 10);
  for (int i = 0; i < 25; i++) {
    ctrl.update(500, 1500, 10);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 80.0f, ctrl.getSpeedPercent());

  // Enter decel window smoothly: dist = 67 -> halfway between 15 and 120 -> ~57.28%
  // Rate limit allows -3.0% per 10 ms tick ((80-35)/150 * 10), so first tick drops 80 -> 77%
  MotionOutput out = ctrl.update(1433, 1500, 10);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 77.0f, out.speedPercent);

  // Continue rate-limited decel toward target
  for (int i = 0; i < 15; i++) {
    out = ctrl.update(1480, 1500, 10); // dist = 20 -> distanceCap ~37.14%
  }
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Forward), static_cast<int>(out.direction));
  TEST_ASSERT_FLOAT_WITHIN(0.2f, 37.14f, out.speedPercent);
  TEST_ASSERT_GREATER_OR_EQUAL_FLOAT(35.0f, out.speedPercent);
}

void test_deadband_hysteresis_and_settle_cooldown(void) {
  MotionController ctrl;

  // Within startDeadbandAdc (30): stays Stopped
  MotionOutput out = ctrl.update(800, 830, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Stopped), static_cast<int>(out.direction));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::Idle), static_cast<int>(ctrl.getState()));

  // Beyond startDeadbandAdc (31): starts Forward
  out = ctrl.update(800, 831, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Forward), static_cast<int>(out.direction));

  // Inside hysteresis band (err = 20, between 15 and 30): keeps running Forward
  out = ctrl.update(811, 831, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Forward), static_cast<int>(out.direction));

  // Enters stopDeadbandAdc (err = 15): stops and enters Settling
  out = ctrl.update(816, 831, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Stopped), static_cast<int>(out.direction));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::Settling), static_cast<int>(ctrl.getState()));

  // During 150 ms settle cooldown, even err = 40 does not restart
  for (int i = 0; i < 14; i++) {
    out = ctrl.update(791, 831, 10); // total 140 ms < 150 ms
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Stopped), static_cast<int>(out.direction));
  }

  // At 150 ms, settling finishes; err = 28 stays Stopped due to startDeadbandAdc = 30
  out = ctrl.update(803, 831, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Stopped), static_cast<int>(out.direction));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::Idle), static_cast<int>(ctrl.getState()));

  // err = 35 restarts from 35%
  out = ctrl.update(796, 831, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Forward), static_cast<int>(out.direction));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 35.0f, out.speedPercent);

  // Stop again into Settling, then verify onTargetChanged() clears cooldown immediately
  out = ctrl.update(820, 831, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::Settling), static_cast<int>(ctrl.getState()));
  ctrl.onTargetChanged();
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::Idle), static_cast<int>(ctrl.getState()));

  out = ctrl.update(820, 900, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Forward), static_cast<int>(out.direction));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 35.0f, out.speedPercent);
}

void test_direction_reversal_zero_crossing_pause(void) {
  MotionController ctrl;

  // Start Forward and ramp up
  ctrl.update(800, 1200, 10);
  for (int i = 0; i < 10; i++) {
    ctrl.update(800, 1200, 10);
  }
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Forward), static_cast<int>(ctrl.getDirection()));

  // Target flips opposite beyond startDeadbandAdc (err = -100) -> ReversingPause for 50 ms
  MotionOutput out = ctrl.update(800, 700, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Stopped), static_cast<int>(out.direction));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.0f, out.speedPercent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::ReversingPause), static_cast<int>(ctrl.getState()));

  for (int i = 0; i < 4; i++) { // 40 ms elapsed < 50 ms
    out = ctrl.update(800, 700, 10);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Stopped), static_cast<int>(out.direction));
  }

  // At 50 ms, transitions to Reverse starting at minSpeedPercent (35%)
  out = ctrl.update(800, 700, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Reverse), static_cast<int>(out.direction));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 35.0f, out.speedPercent);

  // Slight overshoot while moving Forward (err = -20, inside -30..-15) stops into Settling instead of continuing
  ctrl.reset();
  ctrl.update(800, 900, 10);
  out = ctrl.update(920, 900, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Stopped), static_cast<int>(out.direction));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::Settling), static_cast<int>(ctrl.getState()));
}

void test_hard_safe_limits_and_reset(void) {
  MotionController ctrl;

  // Forward stops immediately at maxSafeAdc (1920)
  MotionOutput out = ctrl.update(1800, 1920, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Forward), static_cast<int>(out.direction));
  out = ctrl.update(1920, 1950, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Stopped), static_cast<int>(out.direction));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.0f, out.speedPercent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::Idle), static_cast<int>(ctrl.getState()));

  // Reverse stops immediately at minSafeAdc (400)
  out = ctrl.update(500, 400, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Reverse), static_cast<int>(out.direction));
  out = ctrl.update(400, 350, 10);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Stopped), static_cast<int>(out.direction));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::Idle), static_cast<int>(ctrl.getState()));

  // reset() clears Running, Settling, or ReversingPause back to Idle
  ctrl.update(800, 1200, 10);
  ctrl.reset();
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotionState::Idle), static_cast<int>(ctrl.getState()));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MotorDirection::Stopped), static_cast<int>(ctrl.getDirection()));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.0f, ctrl.getSpeedPercent());
}

int runUnityTests(void) {
  UNITY_BEGIN();
  RUN_TEST(test_soft_start_acceleration_to_cruise);
  RUN_TEST(test_distance_based_and_rate_limited_deceleration);
  RUN_TEST(test_deadband_hysteresis_and_settle_cooldown);
  RUN_TEST(test_direction_reversal_zero_crossing_pause);
  RUN_TEST(test_hard_safe_limits_and_reset);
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
