#include <unity.h>
#include <vector>

#include "wake_buzzer.h"

namespace {
struct ToneCall {
    uint8_t pin;
    unsigned int freqHz;
};

struct DigitalCall {
    uint8_t pin;
    uint8_t value;
};

std::vector<ToneCall> gToneCalls;
std::vector<uint8_t> gNoToneCalls;
std::vector<DigitalCall> gDigitalCalls;
std::vector<uint8_t> gPinModePins;

void mockTone(uint8_t pin, unsigned int freqHz) {
    gToneCalls.push_back({pin, freqHz});
}

void mockNoTone(uint8_t pin) {
    gNoToneCalls.push_back(pin);
}

void mockPinMode(uint8_t pin, uint8_t mode) {
    (void)mode;
    gPinModePins.push_back(pin);
}

void mockDigitalWrite(uint8_t pin, uint8_t value) {
    gDigitalCalls.push_back({pin, value});
}

void resetMocks() {
    gToneCalls.clear();
    gNoToneCalls.clear();
    gDigitalCalls.clear();
    gPinModePins.clear();
}
} // namespace

void setUp() {
    resetMocks();
}

void tearDown() {}

void test_unwired_pin_is_noop() {
    WakeBuzzerConfig cfg;
    cfg.pin = WakeBuzzer::kNoPin;
    WakeBuzzer buzzer(cfg);
    buzzer.setHardwareWriters(mockTone, mockNoTone, mockPinMode, mockDigitalWrite);

    buzzer.begin(0, true);
    buzzer.triggerWake(100);
    buzzer.update(200);

    TEST_ASSERT_FALSE(buzzer.hasPin());
    TEST_ASSERT_FALSE(buzzer.isPlaying());
    TEST_ASSERT_EQUAL_UINT32(0, gToneCalls.size());
    TEST_ASSERT_EQUAL_UINT32(0, gNoToneCalls.size());
    TEST_ASSERT_EQUAL_UINT32(0, gPinModePins.size());
}

void test_boot_chime_plays_two_notes_and_stops_cleanly() {
    WakeBuzzerConfig cfg;
    cfg.pin = 43;
    cfg.note1FreqHz = 2000;
    cfg.note1DurationMs = 70;
    cfg.note2FreqHz = 2600;
    cfg.note2DurationMs = 90;

    WakeBuzzer buzzer(cfg);
    buzzer.setHardwareWriters(mockTone, mockNoTone, mockPinMode, mockDigitalWrite);

    buzzer.begin(1000, true);
    TEST_ASSERT_TRUE(buzzer.hasPin());
    TEST_ASSERT_TRUE(buzzer.isPlaying());
    TEST_ASSERT_EQUAL_UINT16(2000, buzzer.getCurrentFreqHz());
    TEST_ASSERT_EQUAL_UINT32(1, gPinModePins.size());
    TEST_ASSERT_EQUAL_UINT32(1, gToneCalls.size());

    // Still in note 1 before 70 ms
    buzzer.update(1069);
    TEST_ASSERT_EQUAL_UINT16(2000, buzzer.getCurrentFreqHz());
    TEST_ASSERT_EQUAL_UINT32(1, gToneCalls.size());

    // Advance to note 2 at 1070 ms
    buzzer.update(1070);
    TEST_ASSERT_TRUE(buzzer.isPlaying());
    TEST_ASSERT_EQUAL_UINT16(2600, buzzer.getCurrentFreqHz());
    TEST_ASSERT_EQUAL_UINT32(2, gToneCalls.size());

    // Still in note 2 before 1070 + 90 = 1160 ms
    buzzer.update(1159);
    TEST_ASSERT_TRUE(buzzer.isPlaying());
    TEST_ASSERT_EQUAL_UINT32(0, gNoToneCalls.size());

    // Finish at 1160 ms
    buzzer.update(1160);
    TEST_ASSERT_FALSE(buzzer.isPlaying());
    TEST_ASSERT_EQUAL_UINT16(0, buzzer.getCurrentFreqHz());
    TEST_ASSERT_EQUAL_UINT32(1, gNoToneCalls.size());
    TEST_ASSERT_EQUAL_UINT8(43, gNoToneCalls[0]);
    TEST_ASSERT_EQUAL_UINT8(LOW, gDigitalCalls.back().value);
}

void test_silent_boot_then_trigger_wake_and_rollover() {
    WakeBuzzerConfig cfg;
    cfg.pin = 43;
    cfg.note1FreqHz = 1800;
    cfg.note1DurationMs = 50;
    cfg.note2FreqHz = 2400;
    cfg.note2DurationMs = 50;

    WakeBuzzer buzzer(cfg);
    buzzer.setHardwareWriters(mockTone, mockNoTone, mockPinMode, mockDigitalWrite);

    buzzer.begin(0, false);
    TEST_ASSERT_FALSE(buzzer.isPlaying());
    TEST_ASSERT_EQUAL_UINT32(0, gToneCalls.size());

    // Trigger across 32-bit millis() rollover
    buzzer.triggerWake(0xFFFFFFE0U);
    TEST_ASSERT_TRUE(buzzer.isPlaying());
    TEST_ASSERT_EQUAL_UINT16(1800, buzzer.getCurrentFreqHz());

    buzzer.update(0x00000012U); // +50 ms
    TEST_ASSERT_TRUE(buzzer.isPlaying());
    TEST_ASSERT_EQUAL_UINT16(2400, buzzer.getCurrentFreqHz());

    buzzer.update(0x00000044U); // +50 ms
    TEST_ASSERT_FALSE(buzzer.isPlaying());
    TEST_ASSERT_EQUAL_UINT32(1, gNoToneCalls.size());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_unwired_pin_is_noop);
    RUN_TEST(test_boot_chime_plays_two_notes_and_stops_cleanly);
    RUN_TEST(test_silent_boot_then_trigger_wake_and_rollover);
    return UNITY_END();
}
