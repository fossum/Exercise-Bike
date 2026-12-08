#ifndef PINS_H
#define PINS_H

#include <stdint.h>

#if defined(ARDUINO_XIAO_ESP32S3)
// Target Board: Seeed Studio XIAO ESP32S3 (seeed_xiao_esp32s3, 8MB Flash + 8MB PSRAM)
// Note: D6 (GPIO 43, UART0 TX) is left unconnected to avoid boot-log glitches;
//       D7 (GPIO 44, UART0 RX) is high-Z at reset so R7 holds Q2/Q1 safely OFF;
//       GPIO 19/20 (native USB) and GPIO 21 (onboard LED) are internal to the module.

// 1. Resistance Potentiometer
constexpr uint8_t POT_PIN = 3;      // D2 / A2 (ADC1_CH2) wiper pin

// 2. Resistance Motor Driver (H-bridge)
constexpr uint8_t PIN_AIN1 = 8;     // D9: Forward ('f') increases Pot ADC
constexpr uint8_t PIN_AIN2 = 7;     // D8: Reverse ('r') decreases Pot ADC
constexpr uint8_t PIN_PWM  = 4;     // D3: H-bridge PWM speed control pin
constexpr uint8_t PIN_STBY = 9;     // D10: H-bridge standby pin (HIGH = enabled, LOW = standby)

// 3. Rotary Encoder
constexpr uint8_t ENC_PIN_A = 5;    // D4: Phase A (CLK)
constexpr uint8_t ENC_PIN_B = 6;    // D5: Phase B (DT)
constexpr int ENC_PIN_SW = -1;      // Push button (SW), -1 when not wired

// 4. Cadence Sensor
constexpr uint8_t CADENCE_PIN = 1;  // D0: Reed switch pulse input (active-low with pullup)

// 5. Frame Status LED (single-color PWM)
// Driven via carrier R8 (100 ohm) to J5 Pin 2 (Anode), J5 Pin 1 = GND.
constexpr int FRAME_LED_PIN = 2;    // D1: Non-strapping LEDC PWM pin

// 6. Switched 12V Screen Power Output (high-side P-MOSFET Q1 via low-side N-MOSFET Q2)
// Active HIGH turns Q2/Q1 ON (+12V_SCREEN on J4 Pin 1); R7 (100k) pull-down holds OFF at boot.
constexpr int SCREEN_PWR_PIN = 44;  // D7: Non-strapping GPIO (UART0 RX, high-Z at boot)

// 7. Wake Piezo Buzzer (passive piezo BZ1 via R9 100 ohm series resistor)
// Set to -1 to disable when unwired. D6 (UART0 TX) may emit a faint click on cold power-on.
constexpr int BUZZER_PIN = 43;      // D6: UART0 TX (last free XIAO edge GPIO)

#elif defined(ARDUINO_XIAO_ESP32C6)
// Target Board: Seeed Studio XIAO ESP32C6 (seeed_xiao_esp32c6, pin-compatible drop-in)
// Note: D6 (GPIO 16, UART0 TX) is used for the wake piezo buzzer (faint click on cold boot);
//       D7 (GPIO 17, UART0 RX) is high-Z at reset so R7 holds Q2/Q1 safely OFF;
//       GPIO 12/13 (native USB Serial/JTAG) and GPIO 15 (onboard LED) are reserved.

// 1. Resistance Potentiometer
constexpr uint8_t POT_PIN = 2;      // D2 / A2 (ADC1_CH2) wiper pin

// 2. Resistance Motor Driver (H-bridge)
constexpr uint8_t PIN_AIN1 = 20;    // D9: Forward ('f') increases Pot ADC
constexpr uint8_t PIN_AIN2 = 19;    // D8: Reverse ('r') decreases Pot ADC
constexpr uint8_t PIN_PWM  = 21;    // D3: H-bridge PWM speed control pin
constexpr uint8_t PIN_STBY = 18;    // D10: H-bridge standby pin (HIGH = enabled, LOW = standby)

// 3. Rotary Encoder
constexpr uint8_t ENC_PIN_A = 22;   // D4: Phase A (CLK)
constexpr uint8_t ENC_PIN_B = 23;   // D5: Phase B (DT)
constexpr int ENC_PIN_SW = -1;      // Push button (SW), -1 when not wired

// 4. Cadence Sensor
constexpr uint8_t CADENCE_PIN = 0;  // D0: Reed switch pulse input (active-low with pullup)

// 5. Frame Status LED (single-color PWM)
// Driven via carrier R8 (100 ohm) to J5 Pin 2 (Anode), J5 Pin 1 = GND.
constexpr int FRAME_LED_PIN = 1;    // D1: Non-strapping LEDC PWM pin

// 6. Switched 12V Screen Power Output (high-side P-MOSFET Q1 via low-side N-MOSFET Q2)
// Active HIGH turns Q2/Q1 ON (+12V_SCREEN on J4 Pin 1); R7 (100k) pull-down holds OFF at boot.
constexpr int SCREEN_PWR_PIN = 17;  // D7: Non-strapping GPIO (UART0 RX, high-Z at boot)

// 7. Wake Piezo Buzzer (passive piezo BZ1 via R9 100 ohm series resistor)
constexpr int BUZZER_PIN = 16;      // D6: UART0 TX (last free XIAO edge GPIO)

#else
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

// 7. Wake Piezo Buzzer (passive piezo driven via tone())
constexpr int BUZZER_PIN = 11;
#endif

#endif // PINS_H
