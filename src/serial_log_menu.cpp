#include "serial_log_menu.h"

#include <cstdio>

SerialLogMenu::SerialLogMenu(SerialLogDefaults defaults)
    : _bleEnabled(defaults.ble),
      _blePollsEnabled(defaults.blePolls),
      _motorEnabled(defaults.motor) {}

bool SerialLogMenu::shouldLog(LogCategory category) const {
    if (category == LogCategory::Always) {
        return true;
    }
    if (_menuOpen) {
        return false;
    }
    return isEnabled(category);
}

bool SerialLogMenu::isEnabled(LogCategory category) const {
    switch (category) {
        case LogCategory::Always:   return true;
        case LogCategory::Ble:      return _bleEnabled;
        case LogCategory::BlePolls: return _blePollsEnabled;
        case LogCategory::Motor:    return _motorEnabled;
        default:                    return false;
    }
}

void SerialLogMenu::emit(const OutputFn& out, const char* line) {
    if (out && line != nullptr) {
        out(line);
    }
}

void SerialLogMenu::printMenu(const OutputFn& out) const {
    if (!out) {
        return;
    }
    char line[96];
    emit(out, "");
    emit(out, "--- Log Menu (press 'm' anytime) ---");
    std::snprintf(line, sizeof(line), "  [1] BLE (connect, FTMS/CPS/CSC, packets) : %s", onOff(_bleEnabled));
    emit(out, line);
    std::snprintf(line, sizeof(line), "  [2] BLE Polls (0xA0 heartbeat)           : %s", onOff(_blePollsEnabled));
    emit(out, line);
    std::snprintf(line, sizeof(line), "  [3] Motor/Pot (5Hz status & moves)       : %s", onOff(_motorEnabled));
    emit(out, line);
    emit(out, "  [0] Mute all toggleable logs");
    emit(out, "  (Safety cutoffs & [OTA] alerts stay always ON)");
    emit(out, "  Press 1/2/3/0 to toggle, Enter/Esc/'m' to resume (s = motor stop)");
}

void SerialLogMenu::printSummary(const OutputFn& out) const {
    if (!out) {
        return;
    }
    char line[96];
    std::snprintf(line, sizeof(line), "[Logs] BLE: %s | BLE Polls: %s | Motor/Pot: %s",
                  onOff(_bleEnabled), onOff(_blePollsEnabled), onOff(_motorEnabled));
    emit(out, line);
}

SerialKeyAction SerialLogMenu::handleChar(char c, const OutputFn& out) {
    if (_ignoreNextLf) {
        _ignoreNextLf = false;
        if (c == '\n') {
            return SerialKeyAction::Consumed;
        }
    }

    if (!_menuOpen) {
        switch (c) {
            case 'm':
            case '?':
                _menuOpen = true;
                printMenu(out);
                return SerialKeyAction::Consumed;
            case 'f':
                return SerialKeyAction::MotorForward;
            case 'r':
                return SerialKeyAction::MotorReverse;
            case 's':
                return SerialKeyAction::MotorStop;
            default:
                return SerialKeyAction::Ignored;
        }
    }

    switch (c) {
        case '1':
            _bleEnabled = !_bleEnabled;
            printMenu(out);
            return SerialKeyAction::Consumed;
        case '2':
            _blePollsEnabled = !_blePollsEnabled;
            printMenu(out);
            return SerialKeyAction::Consumed;
        case '3':
            _motorEnabled = !_motorEnabled;
            printMenu(out);
            return SerialKeyAction::Consumed;
        case '0':
            _bleEnabled = false;
            _blePollsEnabled = false;
            _motorEnabled = false;
            printMenu(out);
            return SerialKeyAction::Consumed;
        case 'm':
        case '\r':
        case '\n':
        case '\x1b':
            _menuOpen = false;
            if (c == '\r') {
                _ignoreNextLf = true;
            }
            printSummary(out);
            return SerialKeyAction::Consumed;
        case 's':
            return SerialKeyAction::MotorStop;
        default:
            return SerialKeyAction::Consumed;
    }
}

SerialLogMenu& serialLogMenu() {
    static SerialLogMenu instance(SerialLogMenu::makeCompileTimeDefaults());
    return instance;
}
