# Spec Delta

## ADDED Requirements

### Requirement: Motor safety lockdown during OTA mode
While Wi-Fi OTA mode is active (`ConnectingWifi`, `Ready`, or `Updating`), the resistance controller SHALL immediately stop the motor, disable automatic resistance control, cancel active FTMS ERG/Simulation mode, and ignore rotary encoder, BLE resistance, and serial motor drive commands, resynchronizing to the physical potentiometer position upon exiting OTA mode.

#### Scenario: Entering OTA mode stops the motor and cancels ERG or simulation control
- **WHEN** OTA mode becomes active while the motor is running or automatic/FTMS ERG/Simulation control is enabled
- **THEN** the controller immediately stops the motor, disables automatic control, and cancels active FTMS ERG/Simulation mode

#### Scenario: Ignoring motor and resistance inputs while OTA mode is active
- **WHEN** a rotary encoder movement, Echelon `0xB1` command, FTMS Control Point resistance command (`0x04`, `0x05`, `0x11`), or serial `'f'`/`'r'` command arrives while OTA mode is active
- **THEN** the motor remains stopped and no motor drive or target resistance movement occurs

#### Scenario: Resynchronizing physical position upon exiting OTA mode without reboot
- **WHEN** OTA mode exits to `Idle` due to cancel, Wi-Fi timeout, inactivity timeout, or OTA error
- **THEN** the controller reads the current potentiometer ADC, clamps it to `400..1920`, updates the encoder level and `targetADC` to that clamped physical position, clears any pending encoder change event, and keeps the motor stationary until a new control command is received
