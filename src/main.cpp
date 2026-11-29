#ifdef ARDUINO
#include <Arduino.h>
#include "cadence_sensor.h"
#include "echelon_ble.h"
#include "pins.h"
#include "potentiometer.h"
#include "motor.h"
#include "rotary_encoder.h"

#ifndef PIO_UNIT_TESTING

// Set to 1 to enable potentiometer & motor Serial log output (including the 200ms status line).
// Set to 0 to silence pot/motor Serial logs so BLE TX/RX logs are easy to read.
#ifndef ENABLE_POT_MOTOR_LOGS
#define ENABLE_POT_MOTOR_LOGS 0
#endif

const float MOTOR_SPEED_PERCENT = 80.0f;

// Safe software end-stops so the motor never binds at the ends of the pot
const int MIN_SAFE_ADC = 400;
const int MAX_SAFE_ADC = 1920;
const int ADC_DEADBAND = 25; // Tolerance window to prevent motor hunting/oscillation

EchelonBLE bikeBle("ECHEX-5s-109843");
Motor motor(PIN_AIN1, PIN_AIN2, PIN_PWM, 8, PIN_STBY);
Potentiometer pot(POT_PIN, 16, 0, MIN_SAFE_ADC, MAX_SAFE_ADC, 12);
RotaryEncoder encoder(ENC_PIN_A, ENC_PIN_B, ENC_PIN_SW, 1, 32);
CadenceSensor cadence(CADENCE_PIN);

int targetADC = MIN_SAFE_ADC;
bool autoControlEnabled = true;
#if ENABLE_POT_MOTOR_LOGS
uint32_t lastPrintMs = 0;
#endif

int levelToTargetADC(int level) {
    return map(level, 1, 32, MIN_SAFE_ADC, MAX_SAFE_ADC);
}

void setup() {
    Serial.begin(115200);

    pot.begin();
    motor.begin();
    encoder.begin();
    cadence.begin();

    // Sync initial encoder level to the current physical potentiometer position.
    // Set targetADC to clampedADC on boot so integer map() quantization does not
    // move the motor until the user actually turns the encoder.
    int initialADC = pot.read().getRaw();
    int clampedADC = constrain(initialADC, MIN_SAFE_ADC, MAX_SAFE_ADC);
    int initialLevel = map(clampedADC, MIN_SAFE_ADC, MAX_SAFE_ADC, 1, 32);
    encoder.setLevel(initialLevel);
    encoder.hasChanged(); // Clear initial change flag
    targetADC = clampedADC;

    bikeBle.onTargetResistanceChanged([](int newLevel) {
        encoder.setLevel(newLevel); // Sync encoder state & trigger motor move in loop()
    });
    bikeBle.begin();

    Serial.println("\n--- Exercise Bike Resistance Controller ---");
#if ENABLE_POT_MOTOR_LOGS
    Serial.printf("Initial Level: %2d / 32  |  Pot ADC: %4d  |  Target ADC: %4d\n",
                  initialLevel, initialADC, targetADC);
    Serial.println("Turn encoder to set level (1-32), or send 'f', 'r', 's' for manual override.");
#else
    Serial.printf("[Config] Pot & motor logs DISABLED (ENABLE_POT_MOTOR_LOGS=0). Initial Level: %2d / 32\n",
                  initialLevel);
#endif
}

void loop() {
    PotentiometerReading reading = pot.read();
    int adc = reading.getRaw();

    // 1. Process incoming BLE commands and push telemetry updates first
    //    so any tablet-commanded resistance change sets encoder level before step 2.
    bikeBle.update(encoder.getLevel(), cadence.getRpm(), cadence.getRevolutions());

    // 2. Check for Rotary Encoder or BLE-commanded level changes
    if (encoder.hasChanged()) {
        int level = encoder.getLevel();
        targetADC = levelToTargetADC(level);
        autoControlEnabled = true;

#if ENABLE_POT_MOTOR_LOGS
        Serial.printf("Resistance Level: %2d / 32  |  Target ADC: %4d\n", level, targetADC);
#endif
    }

    // 2. Check for Serial commands ('f', 'r', 's') for manual override
    if (Serial.available() > 0) {
        char c = static_cast<char>(Serial.read());
        if (c == 'f' || c == 'r' || c == 's') {
            autoControlEnabled = false;
            motor.setModeChar(c, MOTOR_SPEED_PERCENT);
#if ENABLE_POT_MOTOR_LOGS
            Serial.printf("Manual override: '%c'\n", c);
#endif
        }
    }

    // 3. Hard safety cutoff near the ends of the potentiometer track
    if (motor.getDirection() == MotorDirection::Forward && adc >= MAX_SAFE_ADC) {
#if ENABLE_POT_MOTOR_LOGS
        Serial.println("Reached MAX safe limit! Stopping.");
#endif
        motor.stop();
    } else if (motor.getDirection() == MotorDirection::Reverse && adc <= MIN_SAFE_ADC) {
#if ENABLE_POT_MOTOR_LOGS
        Serial.println("Reached MIN safe limit! Stopping.");
#endif
        motor.stop();
    }

    // 4. Closed-loop position control when in automatic (encoder) mode
    if (autoControlEnabled) {
        int error = targetADC - adc;
        if (abs(error) <= ADC_DEADBAND) {
            motor.stop();
        } else if (error > 0 && adc < MAX_SAFE_ADC) {
            motor.forward(MOTOR_SPEED_PERCENT);
        } else if (error < 0 && adc > MIN_SAFE_ADC) {
            motor.reverse(MOTOR_SPEED_PERCENT);
        } else {
            motor.stop();
        }
    }

#if ENABLE_POT_MOTOR_LOGS
    // 5. Periodic status print (every 200ms) while running a fast 10ms control loop
    uint32_t now = millis();
    if (now - lastPrintMs >= 200) {
        lastPrintMs = now;
        Serial.printf("Level: %2d/32  |  Target ADC: %4d  |  Pot ADC: %4d  |  Mode: %c\n",
                      encoder.getLevel(), targetADC, adc, motor.getModeChar());
    }
#endif

    delay(10);
}

#endif // PIO_UNIT_TESTING
#else // !ARDUINO

#ifndef PIO_UNIT_TESTING
int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    return 0;
}
#endif // PIO_UNIT_TESTING

#endif // ARDUINO
