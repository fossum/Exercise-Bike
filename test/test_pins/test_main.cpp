#include <stdint.h>
#include <unity.h>

namespace devkit_defaults {
#include "pins.h"
} // namespace devkit_defaults

#undef PINS_H
#undef DEFAULT_POT_PIN
#undef DEFAULT_PIN_AIN1
#undef DEFAULT_PIN_AIN2
#undef DEFAULT_PIN_PWM
#undef DEFAULT_PIN_STBY
#undef DEFAULT_ENC_PIN_A
#undef DEFAULT_ENC_PIN_B
#undef DEFAULT_ENC_PIN_SW
#undef DEFAULT_CADENCE_PIN
#undef DEFAULT_FRAME_LED_PIN
#undef DEFAULT_SCREEN_PWR_PIN
#undef DEFAULT_BUZZER_PIN

namespace xiao_s3_defaults {
#define ARDUINO_XIAO_ESP32S3
#include "pins.h"
#undef ARDUINO_XIAO_ESP32S3
} // namespace xiao_s3_defaults

#undef PINS_H
#undef DEFAULT_POT_PIN
#undef DEFAULT_PIN_AIN1
#undef DEFAULT_PIN_AIN2
#undef DEFAULT_PIN_PWM
#undef DEFAULT_PIN_STBY
#undef DEFAULT_ENC_PIN_A
#undef DEFAULT_ENC_PIN_B
#undef DEFAULT_ENC_PIN_SW
#undef DEFAULT_CADENCE_PIN
#undef DEFAULT_FRAME_LED_PIN
#undef DEFAULT_SCREEN_PWR_PIN
#undef DEFAULT_BUZZER_PIN

namespace xiao_c6_defaults {
#define ARDUINO_XIAO_ESP32C6
#include "pins.h"
#undef ARDUINO_XIAO_ESP32C6
} // namespace xiao_c6_defaults

#undef PINS_H
#undef DEFAULT_POT_PIN
#undef DEFAULT_PIN_AIN1
#undef DEFAULT_PIN_AIN2
#undef DEFAULT_PIN_PWM
#undef DEFAULT_PIN_STBY
#undef DEFAULT_ENC_PIN_A
#undef DEFAULT_ENC_PIN_B
#undef DEFAULT_ENC_PIN_SW
#undef DEFAULT_CADENCE_PIN
#undef DEFAULT_FRAME_LED_PIN
#undef DEFAULT_SCREEN_PWR_PIN
#undef DEFAULT_BUZZER_PIN

namespace overridden_pins {
#define POT_PIN 9
#define CADENCE_PIN 14
#define PIN_PWM -1
#define PIN_STBY -1
#define FRAME_LED_PIN -1
#define SCREEN_PWR_PIN -1
#define BUZZER_PIN -1
#include "pins.h"

constexpr int kPotPin = POT_PIN;
constexpr int kCadencePin = CADENCE_PIN;
constexpr int kPinAin1 = PIN_AIN1;
constexpr int kPinAin2 = PIN_AIN2;
constexpr int kPinPwm = PIN_PWM;
constexpr int kPinStby = PIN_STBY;
constexpr int kEncPinA = ENC_PIN_A;
constexpr int kEncPinB = ENC_PIN_B;
constexpr int kEncPinSw = ENC_PIN_SW;
constexpr int kFrameLedPin = FRAME_LED_PIN;
constexpr int kScreenPwrPin = SCREEN_PWR_PIN;
constexpr int kBuzzerPin = BUZZER_PIN;

#undef POT_PIN
#undef CADENCE_PIN
#undef PIN_PWM
#undef PIN_STBY
#undef FRAME_LED_PIN
#undef SCREEN_PWR_PIN
#undef BUZZER_PIN
} // namespace overridden_pins

void setUp() {}
void tearDown() {}

void test_devkit_c6_defaults() {
    TEST_ASSERT_EQUAL_INT(2, devkit_defaults::POT_PIN);
    TEST_ASSERT_EQUAL_INT(20, devkit_defaults::PIN_AIN1);
    TEST_ASSERT_EQUAL_INT(19, devkit_defaults::PIN_AIN2);
    TEST_ASSERT_EQUAL_INT(21, devkit_defaults::PIN_PWM);
    TEST_ASSERT_EQUAL_INT(7, devkit_defaults::PIN_STBY);
    TEST_ASSERT_EQUAL_INT(6, devkit_defaults::ENC_PIN_A);
    TEST_ASSERT_EQUAL_INT(5, devkit_defaults::ENC_PIN_B);
    TEST_ASSERT_EQUAL_INT(-1, devkit_defaults::ENC_PIN_SW);
    TEST_ASSERT_EQUAL_INT(4, devkit_defaults::CADENCE_PIN);
    TEST_ASSERT_EQUAL_INT(10, devkit_defaults::FRAME_LED_PIN);
    TEST_ASSERT_EQUAL_INT(18, devkit_defaults::SCREEN_PWR_PIN);
    TEST_ASSERT_EQUAL_INT(11, devkit_defaults::BUZZER_PIN);
}

void test_xiao_esp32s3_defaults() {
    TEST_ASSERT_EQUAL_INT(3, xiao_s3_defaults::POT_PIN);
    TEST_ASSERT_EQUAL_INT(8, xiao_s3_defaults::PIN_AIN1);
    TEST_ASSERT_EQUAL_INT(7, xiao_s3_defaults::PIN_AIN2);
    TEST_ASSERT_EQUAL_INT(4, xiao_s3_defaults::PIN_PWM);
    TEST_ASSERT_EQUAL_INT(9, xiao_s3_defaults::PIN_STBY);
    TEST_ASSERT_EQUAL_INT(5, xiao_s3_defaults::ENC_PIN_A);
    TEST_ASSERT_EQUAL_INT(6, xiao_s3_defaults::ENC_PIN_B);
    TEST_ASSERT_EQUAL_INT(-1, xiao_s3_defaults::ENC_PIN_SW);
    TEST_ASSERT_EQUAL_INT(1, xiao_s3_defaults::CADENCE_PIN);
    TEST_ASSERT_EQUAL_INT(2, xiao_s3_defaults::FRAME_LED_PIN);
    TEST_ASSERT_EQUAL_INT(44, xiao_s3_defaults::SCREEN_PWR_PIN);
    TEST_ASSERT_EQUAL_INT(43, xiao_s3_defaults::BUZZER_PIN);
}

void test_xiao_esp32c6_defaults() {
    TEST_ASSERT_EQUAL_INT(2, xiao_c6_defaults::POT_PIN);
    TEST_ASSERT_EQUAL_INT(20, xiao_c6_defaults::PIN_AIN1);
    TEST_ASSERT_EQUAL_INT(19, xiao_c6_defaults::PIN_AIN2);
    TEST_ASSERT_EQUAL_INT(21, xiao_c6_defaults::PIN_PWM);
    TEST_ASSERT_EQUAL_INT(18, xiao_c6_defaults::PIN_STBY);
    TEST_ASSERT_EQUAL_INT(22, xiao_c6_defaults::ENC_PIN_A);
    TEST_ASSERT_EQUAL_INT(23, xiao_c6_defaults::ENC_PIN_B);
    TEST_ASSERT_EQUAL_INT(-1, xiao_c6_defaults::ENC_PIN_SW);
    TEST_ASSERT_EQUAL_INT(0, xiao_c6_defaults::CADENCE_PIN);
    TEST_ASSERT_EQUAL_INT(1, xiao_c6_defaults::FRAME_LED_PIN);
    TEST_ASSERT_EQUAL_INT(17, xiao_c6_defaults::SCREEN_PWR_PIN);
    TEST_ASSERT_EQUAL_INT(16, xiao_c6_defaults::BUZZER_PIN);
}

void test_compile_time_pin_overrides_and_partial_defaults() {
    // Overridden required pins
    TEST_ASSERT_EQUAL_INT(9, overridden_pins::kPotPin);
    TEST_ASSERT_EQUAL_INT(14, overridden_pins::kCadencePin);

    // Overridden optional pins disabled with -1
    TEST_ASSERT_EQUAL_INT(-1, overridden_pins::kPinPwm);
    TEST_ASSERT_EQUAL_INT(-1, overridden_pins::kPinStby);
    TEST_ASSERT_EQUAL_INT(-1, overridden_pins::kFrameLedPin);
    TEST_ASSERT_EQUAL_INT(-1, overridden_pins::kScreenPwrPin);
    TEST_ASSERT_EQUAL_INT(-1, overridden_pins::kBuzzerPin);

    // Non-overridden pins retain DevKitC-1 defaults
    TEST_ASSERT_EQUAL_INT(20, overridden_pins::kPinAin1);
    TEST_ASSERT_EQUAL_INT(19, overridden_pins::kPinAin2);
    TEST_ASSERT_EQUAL_INT(6, overridden_pins::kEncPinA);
    TEST_ASSERT_EQUAL_INT(5, overridden_pins::kEncPinB);
    TEST_ASSERT_EQUAL_INT(-1, overridden_pins::kEncPinSw);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_devkit_c6_defaults);
    RUN_TEST(test_xiao_esp32s3_defaults);
    RUN_TEST(test_xiao_esp32c6_defaults);
    RUN_TEST(test_compile_time_pin_overrides_and_partial_defaults);
    return UNITY_END();
}
