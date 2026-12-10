#pragma once

#include <cstdint>
#include <functional>

#ifndef ENABLE_BLE_PACKET_LOGS
#define ENABLE_BLE_PACKET_LOGS 1
#endif

#ifndef ENABLE_BLE_POLL_LOGS
#define ENABLE_BLE_POLL_LOGS 0
#endif

#ifndef ENABLE_POT_MOTOR_LOGS
#define ENABLE_POT_MOTOR_LOGS 0
#endif

enum class LogCategory : uint8_t {
    Always,
    Ble,
    BlePolls,
    Motor
};

enum class SerialKeyAction : uint8_t {
    Consumed,
    MotorForward,
    MotorReverse,
    MotorStop,
    Ignored
};

struct SerialLogDefaults {
    bool ble;
    bool blePolls;
    bool motor;
};

// Platform-independent modal Serial log filter and menu state machine.
class SerialLogMenu {
public:
    using OutputFn = std::function<void(const char* line)>;

    static SerialLogDefaults makeCompileTimeDefaults() {
        return SerialLogDefaults{
            ENABLE_BLE_PACKET_LOGS != 0,
            ENABLE_BLE_POLL_LOGS != 0,
            ENABLE_POT_MOTOR_LOGS != 0
        };
    }

    explicit SerialLogMenu(SerialLogDefaults defaults = makeCompileTimeDefaults());

    bool shouldLog(LogCategory category) const;
    bool isEnabled(LogCategory category) const;
    bool isMenuOpen() const { return _menuOpen; }

    SerialKeyAction handleChar(char c, const OutputFn& out = nullptr);
    void printMenu(const OutputFn& out) const;
    void printSummary(const OutputFn& out) const;

private:
    bool _bleEnabled = true;
    bool _blePollsEnabled = false;
    bool _motorEnabled = false;
    bool _menuOpen = false;
    bool _ignoreNextLf = false;

    static const char* onOff(bool enabled) { return enabled ? "ON" : "OFF"; }
    static void emit(const OutputFn& out, const char* line);
};

SerialLogMenu& serialLogMenu();
