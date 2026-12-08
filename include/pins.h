#ifndef PINS_H
#define PINS_H

#include <stdint.h>

// Target Board: ESP32-C6-DevKitC-1 (esp32-c6-devkitc-1)
// Note: Avoid GPIO 8 (onboard RGB LED) and GPIO 12/13 (native USB Serial/JTAG).

// 1. Resistance Potentiometer
constexpr uint8_t POT_PIN = 2; // Working potentiometer ADC1 wiper pin

// 2. Resistance Motor Driver (H-bridge)
constexpr uint8_t PIN_AIN1 = 20; // Forward ('f') increases Pot ADC
constexpr uint8_t PIN_AIN2 = 19; // Reverse ('r') decreases Pot ADC
constexpr uint8_t PIN_PWM  = 21; // H-bridge PWM speed control pin
constexpr uint8_t PIN_STBY = 7;  // H-bridge standby pin (HIGH = enabled, LOW = standby)

// 3. Rotary Encoder
constexpr uint8_t ENC_PIN_A = 6; // Phase A (CLK)
constexpr uint8_t ENC_PIN_B = 5; // Phase B (DT)
constexpr int ENC_PIN_SW = -1;   // Push button (SW), -1 when not wired

// 4. Cadence Sensor
constexpr uint8_t CADENCE_PIN = 4; // Reed switch pulse input (active-low with pullup)

// 5. Frame Status LED (single-color PWM)
// Note: Set to -1 to disable when unwired. An external current-limiting resistor
// (e.g., 100-220 ohm from 3.3V GPIO) or low-side transistor driver is required;
// see docs/frame-led.md for hardware specifications.
constexpr int FRAME_LED_PIN = 10;

// 6. Switched 12V Screen Power Output (high-side P-MOSFET via low-side N-MOSFET gate driver)
// Note: Set to -1 to disable when unwired. Active HIGH turns Q2/Q1 ON (+12V_SCREEN on J4 Pin 1);
// external 100k pull-down on Q2 gate keeps output OFF during MCU reset/boot.
constexpr int SCREEN_PWR_PIN = 18;

#endif // PINS_H
