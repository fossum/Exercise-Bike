#ifndef PINS_H
#define PINS_H

#include <stdint.h>

// Board default pin definitions.
// Any pin below may be overridden at compile time via PlatformIO build_flags
// (e.g., in platformio_override.ini: -DFRAME_LED_PIN=-1 -DSCREEN_PWR_PIN=-1).
#if defined(ARDUINO_XIAO_ESP32S3)
// Target Board: Seeed Studio XIAO ESP32S3 (seeed_xiao_esp32s3, 8MB Flash + 8MB PSRAM)
// Note: D6 (GPIO 43, UART0 TX) is used for the wake piezo buzzer (faint click on cold boot);
//       D7 (GPIO 44, UART0 RX) is high-Z at reset so R7 holds Q2/Q1 safely OFF;
//       GPIO 19/20 (native USB) and GPIO 21 (onboard LED) are internal to the module.

// 1. Resistance Potentiometer
#define DEFAULT_POT_PIN        3   // D2 / A2 (ADC1_CH2) wiper pin

// 2. Resistance Motor Driver (H-bridge)
#define DEFAULT_PIN_AIN1       8   // D9: Forward ('f') increases Pot ADC
#define DEFAULT_PIN_AIN2       7   // D8: Reverse ('r') decreases Pot ADC
#define DEFAULT_PIN_PWM        4   // D3: H-bridge PWM speed control pin (-1 when unwired)
#define DEFAULT_PIN_STBY       9   // D10: H-bridge standby pin (HIGH = enabled, LOW = standby, -1 when unwired)

// 3. Rotary Encoder
#define DEFAULT_ENC_PIN_A      5   // D4: Phase A (CLK)
#define DEFAULT_ENC_PIN_B      6   // D5: Phase B (DT)
#define DEFAULT_ENC_PIN_SW     -1  // Push button (SW), -1 when not wired

// 4. Cadence Sensor
#define DEFAULT_CADENCE_PIN    1   // D0: Reed switch pulse input (active-low with pullup)

// 5. Frame Status LED (single-color PWM)
// Driven via carrier R8 (100 ohm) to J5 Pin 2 (Anode), J5 Pin 1 = GND.
#define DEFAULT_FRAME_LED_PIN  2   // D1: Non-strapping LEDC PWM pin

// 6. Switched 12V Screen Power Output (high-side P-MOSFET Q1 via low-side N-MOSFET Q2)
// Active HIGH turns Q2/Q1 ON (+12V_SCREEN on J4 Pin 1); R7 (100k) pull-down holds OFF at boot.
#define DEFAULT_SCREEN_PWR_PIN 44  // D7: Non-strapping GPIO (UART0 RX, high-Z at boot)

// 7. Wake Piezo Buzzer (passive piezo BZ1 via R9 100 ohm series resistor)
// Set to -1 to disable when unwired. D6 (UART0 TX) may emit a faint click on cold power-on.
#define DEFAULT_BUZZER_PIN     43  // D6: UART0 TX (last free XIAO edge GPIO)

#elif defined(ARDUINO_XIAO_ESP32C6)
// Target Board: Seeed Studio XIAO ESP32C6 (seeed_xiao_esp32c6, pin-compatible drop-in)
// Note: D6 (GPIO 16, UART0 TX) is used for the wake piezo buzzer (faint click on cold boot);
//       D7 (GPIO 17, UART0 RX) is high-Z at reset so R7 holds Q2/Q1 safely OFF;
//       GPIO 12/13 (native USB Serial/JTAG) and GPIO 15 (onboard LED) are reserved.

// 1. Resistance Potentiometer
#define DEFAULT_POT_PIN        2   // D2 / A2 (ADC1_CH2) wiper pin

// 2. Resistance Motor Driver (H-bridge)
#define DEFAULT_PIN_AIN1       20  // D9: Forward ('f') increases Pot ADC
#define DEFAULT_PIN_AIN2       19  // D8: Reverse ('r') decreases Pot ADC
#define DEFAULT_PIN_PWM        21  // D3: H-bridge PWM speed control pin (-1 when unwired)
#define DEFAULT_PIN_STBY       18  // D10: H-bridge standby pin (HIGH = enabled, LOW = standby, -1 when unwired)

// 3. Rotary Encoder
#define DEFAULT_ENC_PIN_A      22  // D4: Phase A (CLK)
#define DEFAULT_ENC_PIN_B      23  // D5: Phase B (DT)
#define DEFAULT_ENC_PIN_SW     -1  // Push button (SW), -1 when not wired

// 4. Cadence Sensor
#define DEFAULT_CADENCE_PIN    0   // D0: Reed switch pulse input (active-low with pullup)

// 5. Frame Status LED (single-color PWM)
// Driven via carrier R8 (100 ohm) to J5 Pin 2 (Anode), J5 Pin 1 = GND.
#define DEFAULT_FRAME_LED_PIN  1   // D1: Non-strapping LEDC PWM pin

// 6. Switched 12V Screen Power Output (high-side P-MOSFET Q1 via low-side N-MOSFET Q2)
// Active HIGH turns Q2/Q1 ON (+12V_SCREEN on J4 Pin 1); R7 (100k) pull-down holds OFF at boot.
#define DEFAULT_SCREEN_PWR_PIN 17  // D7: Non-strapping GPIO (UART0 RX, high-Z at boot)

// 7. Wake Piezo Buzzer (passive piezo BZ1 via R9 100 ohm series resistor)
#define DEFAULT_BUZZER_PIN     16  // D6: UART0 TX (last free XIAO edge GPIO)

#else
// Target Board: ESP32-C6-DevKitC-1 (esp32-c6-devkitc-1)
// Note: Avoid GPIO 8 (onboard RGB LED) and GPIO 12/13 (native USB Serial/JTAG).

// 1. Resistance Potentiometer
#define DEFAULT_POT_PIN        2   // Working potentiometer ADC1 wiper pin

// 2. Resistance Motor Driver (H-bridge)
#define DEFAULT_PIN_AIN1       20  // Forward ('f') increases Pot ADC
#define DEFAULT_PIN_AIN2       19  // Reverse ('r') decreases Pot ADC
#define DEFAULT_PIN_PWM        21  // H-bridge PWM speed control pin (-1 when unwired)
#define DEFAULT_PIN_STBY       7   // H-bridge standby pin (HIGH = enabled, LOW = standby, -1 when unwired)

// 3. Rotary Encoder
#define DEFAULT_ENC_PIN_A      6   // Phase A (CLK)
#define DEFAULT_ENC_PIN_B      5   // Phase B (DT)
#define DEFAULT_ENC_PIN_SW     -1  // Push button (SW), -1 when not wired

// 4. Cadence Sensor
#define DEFAULT_CADENCE_PIN    4   // Reed switch pulse input (active-low with pullup)

// 5. Frame Status LED (single-color PWM)
// Note: Set to -1 to disable when unwired. An external current-limiting resistor
// (e.g., 100-220 ohm from 3.3V GPIO) or low-side transistor driver is required;
// see docs/frame-led.md for hardware specifications.
#define DEFAULT_FRAME_LED_PIN  10

// 6. Switched 12V Screen Power Output (high-side P-MOSFET via low-side N-MOSFET gate driver)
// Note: Set to -1 to disable when unwired. Active HIGH turns Q2/Q1 ON (+12V_SCREEN on J4 Pin 1);
// external 100k pull-down on Q2 gate keeps output OFF during MCU reset/boot.
#define DEFAULT_SCREEN_PWR_PIN 18

// 7. Wake Piezo Buzzer (passive piezo driven via tone())
#define DEFAULT_BUZZER_PIN     11
#endif

// Override-aware pin definitions: pass -D<PIN_NAME>=<value> in platformio_override.ini
// or PLATFORMIO_BUILD_FLAGS to override any board default above.
#ifndef POT_PIN
constexpr uint8_t POT_PIN = DEFAULT_POT_PIN;
#endif
#ifndef PIN_AIN1
constexpr uint8_t PIN_AIN1 = DEFAULT_PIN_AIN1;
#endif
#ifndef PIN_AIN2
constexpr uint8_t PIN_AIN2 = DEFAULT_PIN_AIN2;
#endif
#ifndef PIN_PWM
constexpr int PIN_PWM = DEFAULT_PIN_PWM;
#endif
#ifndef PIN_STBY
constexpr int PIN_STBY = DEFAULT_PIN_STBY;
#endif
#ifndef ENC_PIN_A
constexpr uint8_t ENC_PIN_A = DEFAULT_ENC_PIN_A;
#endif
#ifndef ENC_PIN_B
constexpr uint8_t ENC_PIN_B = DEFAULT_ENC_PIN_B;
#endif
#ifndef ENC_PIN_SW
constexpr int ENC_PIN_SW = DEFAULT_ENC_PIN_SW;
#endif
#ifndef CADENCE_PIN
constexpr uint8_t CADENCE_PIN = DEFAULT_CADENCE_PIN;
#endif
#ifndef FRAME_LED_PIN
constexpr int FRAME_LED_PIN = DEFAULT_FRAME_LED_PIN;
#endif
#ifndef SCREEN_PWR_PIN
constexpr int SCREEN_PWR_PIN = DEFAULT_SCREEN_PWR_PIN;
#endif
#ifndef BUZZER_PIN
constexpr int BUZZER_PIN = DEFAULT_BUZZER_PIN;
#endif

// Compile-time validation of required (>= 0) and optional (>= -1) pin assignments.
constexpr bool isValidRequiredPin(int pin) { return pin >= 0; }
constexpr bool isValidOptionalPin(int pin) { return pin >= -1; }

static_assert(isValidRequiredPin(POT_PIN), "POT_PIN must be a non-negative GPIO number");
static_assert(isValidRequiredPin(PIN_AIN1), "PIN_AIN1 must be a non-negative GPIO number");
static_assert(isValidRequiredPin(PIN_AIN2), "PIN_AIN2 must be a non-negative GPIO number");
static_assert(isValidOptionalPin(PIN_PWM), "PIN_PWM must be >= -1 (-1 disables PWM)");
static_assert(isValidOptionalPin(PIN_STBY), "PIN_STBY must be >= -1 (-1 disables standby)");
static_assert(isValidRequiredPin(ENC_PIN_A), "ENC_PIN_A must be a non-negative GPIO number");
static_assert(isValidRequiredPin(ENC_PIN_B), "ENC_PIN_B must be a non-negative GPIO number");
static_assert(isValidOptionalPin(ENC_PIN_SW), "ENC_PIN_SW must be >= -1 (-1 disables switch)");
static_assert(isValidRequiredPin(CADENCE_PIN), "CADENCE_PIN must be a non-negative GPIO number");
static_assert(isValidOptionalPin(FRAME_LED_PIN), "FRAME_LED_PIN must be >= -1 (-1 disables frame LED)");
static_assert(isValidOptionalPin(SCREEN_PWR_PIN), "SCREEN_PWR_PIN must be >= -1 (-1 disables screen power)");
static_assert(isValidOptionalPin(BUZZER_PIN), "BUZZER_PIN must be >= -1 (-1 disables wake buzzer)");

#endif // PINS_H
