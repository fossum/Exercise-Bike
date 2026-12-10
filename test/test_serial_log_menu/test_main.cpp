#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <string>
#include <vector>
#include <unity.h>
#include "serial_log_menu.h"

namespace {

struct OutputCapture {
    std::vector<std::string> lines;

    SerialLogMenu::OutputFn fn() {
        return [this](const char* line) {
            if (line != nullptr) {
                lines.emplace_back(line);
            }
        };
    }

    bool contains(const char* needle) const {
        for (const auto& line : lines) {
            if (line.find(needle) != std::string::npos) {
                return true;
            }
        }
        return false;
    }

    void clear() { lines.clear(); }
};

} // namespace

void setUp() {}
void tearDown() {}

void test_boot_defaults_and_always_category() {
    SerialLogMenu menu(SerialLogDefaults{true, false, false});

    TEST_ASSERT_FALSE(menu.isMenuOpen());
    TEST_ASSERT_TRUE(menu.shouldLog(LogCategory::Always));
    TEST_ASSERT_TRUE(menu.shouldLog(LogCategory::Ble));
    TEST_ASSERT_FALSE(menu.shouldLog(LogCategory::BlePolls));
    TEST_ASSERT_FALSE(menu.shouldLog(LogCategory::Motor));

    TEST_ASSERT_TRUE(menu.isEnabled(LogCategory::Always));
    TEST_ASSERT_TRUE(menu.isEnabled(LogCategory::Ble));
    TEST_ASSERT_FALSE(menu.isEnabled(LogCategory::BlePolls));
    TEST_ASSERT_FALSE(menu.isEnabled(LogCategory::Motor));
}

void test_open_menu_pauses_toggleable_logs_only() {
    SerialLogMenu menu(SerialLogDefaults{true, true, true});
    OutputCapture out;

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('m', out.fn())));
    TEST_ASSERT_TRUE(menu.isMenuOpen());
    TEST_ASSERT_TRUE(out.contains("Log Menu"));
    TEST_ASSERT_TRUE(menu.shouldLog(LogCategory::Always));
    TEST_ASSERT_FALSE(menu.shouldLog(LogCategory::Ble));
    TEST_ASSERT_FALSE(menu.shouldLog(LogCategory::BlePolls));
    TEST_ASSERT_FALSE(menu.shouldLog(LogCategory::Motor));
    TEST_ASSERT_TRUE(menu.isEnabled(LogCategory::Ble));

    SerialLogMenu menu2(SerialLogDefaults{true, false, false});
    OutputCapture out2;
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu2.handleChar('?', out2.fn())));
    TEST_ASSERT_TRUE(menu2.isMenuOpen());
    TEST_ASSERT_TRUE(out2.contains("Log Menu"));
    TEST_ASSERT_FALSE(menu2.shouldLog(LogCategory::Ble));
    TEST_ASSERT_TRUE(menu2.shouldLog(LogCategory::Always));
}

void test_toggle_categories_and_mute_all_while_open() {
    SerialLogMenu menu(SerialLogDefaults{true, false, false});
    OutputCapture out;

    menu.handleChar('m', out.fn());
    out.clear();

    // Toggle [1] BLE: ON -> OFF
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('1', out.fn())));
    TEST_ASSERT_FALSE(menu.isEnabled(LogCategory::Ble));
    TEST_ASSERT_TRUE(out.contains("Log Menu"));
    out.clear();

    // Toggle [2] BLE Polls: OFF -> ON
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('2', out.fn())));
    TEST_ASSERT_TRUE(menu.isEnabled(LogCategory::BlePolls));
    TEST_ASSERT_TRUE(out.contains("Log Menu"));
    out.clear();

    // Toggle [3] Motor/Pot: OFF -> ON
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('3', out.fn())));
    TEST_ASSERT_TRUE(menu.isEnabled(LogCategory::Motor));
    TEST_ASSERT_TRUE(out.contains("Log Menu"));
    out.clear();

    // Toggle [1] BLE back ON so all three are ON, then mute all with '0'
    menu.handleChar('1', out.fn());
    TEST_ASSERT_TRUE(menu.isEnabled(LogCategory::Ble));
    out.clear();

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('0', out.fn())));
    TEST_ASSERT_FALSE(menu.isEnabled(LogCategory::Ble));
    TEST_ASSERT_FALSE(menu.isEnabled(LogCategory::BlePolls));
    TEST_ASSERT_FALSE(menu.isEnabled(LogCategory::Motor));
    TEST_ASSERT_TRUE(menu.isMenuOpen());
    TEST_ASSERT_TRUE(out.contains("Log Menu"));
}

void test_close_menu_keys_and_crlf() {
    const char closeKeys[] = {'m', '\r', '\n', '\x1b'};
    for (char key : closeKeys) {
        SerialLogMenu menu(SerialLogDefaults{false, true, true});
        OutputCapture out;

        menu.handleChar('m', out.fn());
        out.clear();

        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                                static_cast<uint8_t>(menu.handleChar(key, out.fn())));
        TEST_ASSERT_FALSE(menu.isMenuOpen());
        TEST_ASSERT_FALSE(menu.shouldLog(LogCategory::Ble));
        TEST_ASSERT_TRUE(menu.shouldLog(LogCategory::BlePolls));
        TEST_ASSERT_TRUE(menu.shouldLog(LogCategory::Motor));
        TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(out.lines.size()));
        TEST_ASSERT_TRUE(out.contains("[Logs]"));
    }

    // CRLF pair: '\r' closes and prints summary once; trailing '\n' emits nothing
    SerialLogMenu menu(SerialLogDefaults{true, false, false});
    OutputCapture out;
    menu.handleChar('m', out.fn());
    out.clear();

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('\r', out.fn())));
    TEST_ASSERT_FALSE(menu.isMenuOpen());
    TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(out.lines.size()));

    SerialKeyAction lfAction = menu.handleChar('\n', out.fn());
    TEST_ASSERT_TRUE(lfAction == SerialKeyAction::Consumed || lfAction == SerialKeyAction::Ignored);
    TEST_ASSERT_FALSE(menu.isMenuOpen());
    TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(out.lines.size()));
}

void test_motor_commands_when_closed_and_open() {
    SerialLogMenu menu(SerialLogDefaults{true, false, false});
    OutputCapture out;

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::MotorForward),
                            static_cast<uint8_t>(menu.handleChar('f', out.fn())));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::MotorReverse),
                            static_cast<uint8_t>(menu.handleChar('r', out.fn())));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::MotorStop),
                            static_cast<uint8_t>(menu.handleChar('s', out.fn())));

    menu.handleChar('m', out.fn());
    TEST_ASSERT_TRUE(menu.isMenuOpen());

    // While open, 's' passes through immediately for safety; 'f' and 'r' are suppressed
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::MotorStop),
                            static_cast<uint8_t>(menu.handleChar('s', out.fn())));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('f', out.fn())));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('r', out.fn())));
    TEST_ASSERT_TRUE(menu.isMenuOpen());
}

void test_digits_ignored_when_menu_closed() {
    SerialLogMenu menu(SerialLogDefaults{true, false, false});
    OutputCapture out;

    const char digits[] = {'1', '2', '3', '0'};
    for (char d : digits) {
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Ignored),
                                static_cast<uint8_t>(menu.handleChar(d, out.fn())));
    }

    TEST_ASSERT_FALSE(menu.isMenuOpen());
    TEST_ASSERT_TRUE(menu.isEnabled(LogCategory::Ble));
    TEST_ASSERT_FALSE(menu.isEnabled(LogCategory::BlePolls));
    TEST_ASSERT_FALSE(menu.isEnabled(LogCategory::Motor));
    TEST_ASSERT_EQUAL_UINT32(0U, static_cast<uint32_t>(out.lines.size()));
}

void test_unexpected_chars_and_null_output() {
    SerialLogMenu menu(SerialLogDefaults{true, false, false});

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Ignored),
                            static_cast<uint8_t>(menu.handleChar('x', nullptr)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Ignored),
                            static_cast<uint8_t>(menu.handleChar('\0', nullptr)));
    TEST_ASSERT_FALSE(menu.isMenuOpen());

    // Open, toggle, unexpected chars, and close with nullptr output callback
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('m', nullptr)));
    TEST_ASSERT_TRUE(menu.isMenuOpen());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('x', nullptr)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('\0', nullptr)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('3', nullptr)));
    TEST_ASSERT_TRUE(menu.isEnabled(LogCategory::Motor));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SerialKeyAction::Consumed),
                            static_cast<uint8_t>(menu.handleChar('\r', nullptr)));
    TEST_ASSERT_FALSE(menu.isMenuOpen());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_boot_defaults_and_always_category);
    RUN_TEST(test_open_menu_pauses_toggleable_logs_only);
    RUN_TEST(test_toggle_categories_and_mute_all_while_open);
    RUN_TEST(test_close_menu_keys_and_crlf);
    RUN_TEST(test_motor_commands_when_closed_and_open);
    RUN_TEST(test_digits_ignored_when_menu_closed);
    RUN_TEST(test_unexpected_chars_and_null_output);
    return UNITY_END();
}
