#ifdef ARDUINO
#include <Arduino.h>
#include "ble_server_manager.h"
#include "cadence_sensor.h"
#include "echelon_ble.h"
#include "fitness_ble.h"
#include "pins.h"
#include "potentiometer.h"
#include "motor.h"
#include "rotary_encoder.h"

#ifndef PIO_UNIT_TESTING

// Set to 1 to enable the 200ms periodic potentiometer & motor status stream on Serial.
// Set to 0 (default) to silence periodic 5Hz status lines while keeping startup,
// manual-override, level-change, and hard end-stop safety warnings active.
#ifndef ENABLE_POT_MOTOR_LOGS
#define ENABLE_POT_MOTOR_LOGS 0
#endif

const float MOTOR_SPEED_PERCENT = 80.0f;

// Safe software end-stops so the motor never binds at the ends of the pot
const int MIN_SAFE_ADC = 400;
const int MAX_SAFE_ADC = 1920;
const int ADC_DEADBAND = 25; // Tolerance window to prevent motor hunting/oscillation

BleServerManager bleServer("ECHEX-5s-109843");
EchelonBLE bikeBle("ECHEX-5s-109843");
FitnessBLE fitnessBle;
Motor motor(PIN_AIN1, PIN_AIN2, PIN_PWM, 8, PIN_STBY);
Potentiometer pot(POT_PIN, 16, 0, MIN_SAFE_ADC, MAX_SAFE_ADC, 12);
RotaryEncoder encoder(ENC_PIN_A, ENC_PIN_B, ENC_PIN_SW, 1, 32);
CadenceSensor cadence(CADENCE_PIN);

int targetADC = MIN_SAFE_ADC;
bool autoControlEnabled = true;
bool pendingFitnessBleLevel = false;
#if ENABLE_POT_MOTOR_LOGS
uint32_t lastPrintMs = 0;
#endif

int levelToTargetADC(int level) {
    return map(level, 1, 32, MIN_SAFE_ADC, MAX_SAFE_ADC);
}

int adcToLevel(int rawAdc) {
    int clampedADC = constrain(rawAdc, MIN_SAFE_ADC, MAX_SAFE_ADC);
    return map(clampedADC, MIN_SAFE_ADC, MAX_SAFE_ADC, 1, 32);
}

void setup() {
    Serial.begin(115200);

    pot.begin();
    motor.begin();
    encoder.begin();
    cadence.begin();

    // Sync initial encoder level to the current physical potentiometer position.
    // Set targetADC to clampedADC on boot so integer map() quantization does not
    // move the motor until the user actually turns the encoder or BLE commands a level.
    int initialADC = pot.read().getRaw();
    int clampedADC = constrain(initialADC, MIN_SAFE_ADC, MAX_SAFE_ADC);
    int initialLevel = adcToLevel(initialADC);
    encoder.setLevel(initialLevel);
    encoder.hasChanged(); // Clear initial change flag
    targetADC = clampedADC;

    bleServer.begin();

    bikeBle.onTargetResistanceChanged([](int newLevel) {
        fitnessBle.onExternalResistanceOverride();
        pendingFitnessBleLevel = false;
        encoder.setLevel(newLevel); // Sync encoder state & trigger motor move in loop()
    });
    bikeBle.begin(bleServer);

    fitnessBle.onTargetResistanceChanged([](int newLevel) {
        pendingFitnessBleLevel = true;
        encoder.setLevel(newLevel); // Sync encoder state & trigger motor move in loop()
    });
    fitnessBle.begin(bleServer);

    bleServer.startAdvertising();

    Serial.println("\n--- Exercise Bike Resistance Controller ---");
    Serial.printf("Initial Level: %2d / 32  |  Pot ADC: %4d  |  Target ADC: %4d\n",
                  initialLevel, initialADC, targetADC);
    Serial.println("Turn encoder to set level (1-32), or send 'f', 'r', 's' for manual override.");
#if !ENABLE_POT_MOTOR_LOGS
    Serial.println("[Config] Periodic 200ms pot/motor status stream muted (ENABLE_POT_MOTOR_LOGS=0).");
#endif
}

void loop() {
    PotentiometerReading reading = pot.read();
    int adc = reading.getRaw();

    // 1. Hard safety cutoff near the ends of the potentiometer track (evaluated FIRST
    //    before any BLE processing or Serial logging can introduce latency).
    if (motor.getDirection() == MotorDirection::Forward && adc >= MAX_SAFE_ADC) {
        Serial.println("Reached MAX safe limit! Stopping.");
        motor.stop();
    } else if (motor.getDirection() == MotorDirection::Reverse && adc <= MIN_SAFE_ADC) {
        Serial.println("Reached MIN safe limit! Stopping.");
        motor.stop();
    }

    // 2. Process incoming BLE commands and push telemetry updates using an atomic
    //    cadence snapshot and true physical resistance during manual override.
    bleServer.update();
    CadenceSensor::Snapshot cadenceSnap = cadence.getSnapshot();
    int reportedLevel = autoControlEnabled ? encoder.getLevel() : adcToLevel(adc);
    bikeBle.update(reportedLevel, cadenceSnap.rpm, cadenceSnap.revolutions);
    fitnessBle.update(reportedLevel, cadenceSnap);

    // 3. Check for Rotary Encoder or BLE-commanded level changes
    if (encoder.hasChanged()) {
        if (!pendingFitnessBleLevel) {
            fitnessBle.onExternalResistanceOverride();
        }
        pendingFitnessBleLevel = false;
        int level = encoder.getLevel();
        targetADC = levelToTargetADC(level);
        autoControlEnabled = true;

        Serial.printf("Resistance Level: %2d / 32  |  Target ADC: %4d\n", level, targetADC);
    }

    // 4. Check for Serial commands ('f', 'r', 's') for manual override
    if (Serial.available() > 0) {
        char c = static_cast<char>(Serial.read());
        if (c == 'f' || c == 'r' || c == 's') {
            autoControlEnabled = false;
            fitnessBle.onExternalResistanceOverride();
            pendingFitnessBleLevel = false;
            motor.setModeChar(c, MOTOR_SPEED_PERCENT);
            if (c == 's') {
                // Keep encoder level aligned with new physical stopped position without re-enabling auto mode
                encoder.setLevel(adcToLevel(adc));
                encoder.hasChanged();
                targetADC = constrain(adc, MIN_SAFE_ADC, MAX_SAFE_ADC);
            }
            Serial.printf("Manual override: '%c'\n", c);
        }
    }

    // 5. Closed-loop position control when in automatic (encoder / BLE) mode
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
    // 6. Periodic status print (every 200ms) while running a fast 10ms control loop
    uint32_t now = millis();
    if (now - lastPrintMs >= 200) {
        lastPrintMs = now;
        Serial.printf("Level: %2d/32  |  Target ADC: %4d  |  Pot ADC: %4d  |  Mode: %c\n",
                      autoControlEnabled ? encoder.getLevel() : adcToLevel(adc),
                      targetADC, adc, motor.getModeChar());
    }
#endif

    delay(10);
}

#endif // PIO_UNIT_TESTING
#endif // ARDUINO
