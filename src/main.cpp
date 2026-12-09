#ifdef ARDUINO
#include <Arduino.h>
#include "ble_server_manager.h"
#include "cadence_sensor.h"
#include "echelon_ble.h"
#include "fitness_ble.h"
#include "frame_led.h"
#include "pins.h"
#include "potentiometer.h"
#include "motor.h"
#include "motion_controller.h"
#include "rotary_encoder.h"
#include "screen_power.h"
#include "serial_log_menu.h"
#include "wake_buzzer.h"
#include "wifi_ota.h"

#ifndef PIO_UNIT_TESTING

#ifdef CONFIG_APP_ROLLBACK_ENABLE
#include <esp_ota_ops.h>

extern "C" bool verifyRollbackLater() {
    return true;
}
#endif

const float MOTOR_SPEED_PERCENT = 80.0f;

// Safe software end-stops so the motor never binds at the ends of the pot
const int MIN_SAFE_ADC = 400;
const int MAX_SAFE_ADC = 1920;

MotionConfig makeMotionConfig() {
    MotionConfig cfg;
    cfg.maxSpeedPercent = MOTOR_SPEED_PERCENT;
    cfg.minSafeAdc = MIN_SAFE_ADC;
    cfg.maxSafeAdc = MAX_SAFE_ADC;
    return cfg;
}

// Wrong-direction and stall safety watchdog thresholds (automatic mode)
const uint32_t MOTOR_WRONG_DIR_GRACE_MS = 400;
const int MOTOR_WRONG_DIR_DELTA_ADC = 100;
const uint32_t MOTOR_STALL_TIMEOUT_MS = 2500;
const int MOTOR_STALL_MIN_PROGRESS_ADC = 15;

FrameLedConfig makeFrameLedConfig() {
    FrameLedConfig cfg;
    cfg.pin = FRAME_LED_PIN;
    return cfg;
}

ScreenPowerConfig makeScreenPowerConfig() {
    ScreenPowerConfig cfg;
    cfg.pin = SCREEN_PWR_PIN;
    return cfg;
}

WakeBuzzerConfig makeWakeBuzzerConfig() {
    WakeBuzzerConfig cfg;
    cfg.pin = BUZZER_PIN;
    return cfg;
}

BleServerManager bleServer("ECHEX-5s-109843");
EchelonBLE bikeBle("ECHEX-5s-109843");
FitnessBLE fitnessBle;
WifiOta wifiOta;
Motor motor(PIN_AIN1, PIN_AIN2, PIN_PWM, 8, PIN_STBY);
MotionController motionController(makeMotionConfig());
Potentiometer pot(POT_PIN, 16, 0, MIN_SAFE_ADC, MAX_SAFE_ADC, 12);
RotaryEncoder encoder(ENC_PIN_A, ENC_PIN_B, ENC_PIN_SW, 1, 32);
CadenceSensor cadence(CADENCE_PIN);
FrameLed frameLed(makeFrameLedConfig());
ScreenPower screenPower(makeScreenPowerConfig());
WakeBuzzer wakeBuzzer(makeWakeBuzzerConfig());

int targetADC = MIN_SAFE_ADC;
bool autoControlEnabled = true;
bool pendingFitnessBleLevel = false;
uint16_t prevBleConnectedCount = 0;
const char* pendingLevelSource = "Encoder";
uint32_t lastPrintMs = 0;
char lastMotorMode = 's';
uint32_t lastMotionPrintMs = 0;
uint32_t lastLoopMs = 0;

bool motorFaultLatched = false;
uint32_t lastFaultLogMs = 0;
MotorDirection trackedDir = MotorDirection::Stopped;
uint32_t moveStartMs = 0;
int moveStartAdc = 0;
uint32_t lastProgressMs = 0;
int bestProgressAdc = 0;

FrameLedOtaState mapOtaStateForLed(OtaSession::State state) {
    switch (state) {
        case OtaSession::State::ConnectingWifi: return FrameLedOtaState::ConnectingWifi;
        case OtaSession::State::Ready:          return FrameLedOtaState::Ready;
        case OtaSession::State::Updating:       return FrameLedOtaState::Updating;
        case OtaSession::State::Idle:
        case OtaSession::State::Error:
        default:                                return FrameLedOtaState::Idle;
    }
}

void notifyBikeActivity(uint32_t nowMs) {
    frameLed.notifyActivity(nowMs);
    screenPower.notifyActivity(nowMs);
}

void updateStatusOutputs(uint32_t nowMs, bool activityDetected) {
    uint16_t currentBleCount = bleServer.getConnectedCount();
    if (currentBleCount != prevBleConnectedCount) {
        prevBleConnectedCount = currentBleCount;
        frameLed.triggerBlePairing(nowMs);
        screenPower.notifyActivity(nowMs);
    }

    bool wasStandby = (frameLed.getMode() == FrameLedMode::Standby);

    FrameLedInputs ledInputs;
    ledInputs.otaState = mapOtaStateForLed(wifiOta.getState());
    ledInputs.bleConnected = (currentBleCount > 0);
    ledInputs.echelonConnected = bikeBle.isConnected();
    ledInputs.activityDetected = activityDetected;
    frameLed.update(nowMs, ledInputs);

    if (wasStandby && frameLed.getMode() != FrameLedMode::Standby) {
        wakeBuzzer.triggerWake(nowMs);
    }
    wakeBuzzer.update(nowMs);

    ScreenPowerInputs screenInputs;
    screenInputs.activityDetected = activityDetected;
    screenInputs.otaActive = wifiOta.isActive();
    screenPower.update(nowMs, screenInputs);
}

int levelToTargetADC(int level) {
    return map(level, 1, 32, MIN_SAFE_ADC, MAX_SAFE_ADC);
}

int adcToLevel(int rawAdc) {
    int clampedADC = constrain(rawAdc, MIN_SAFE_ADC, MAX_SAFE_ADC);
    return map(clampedADC, MIN_SAFE_ADC, MAX_SAFE_ADC, 1, 32);
}

int syncControllerToCurrentPot() {
    int rawAdc = pot.read().getRaw();
    int clampedADC = constrain(rawAdc, MIN_SAFE_ADC, MAX_SAFE_ADC);
    encoder.setLevel(adcToLevel(rawAdc));
    encoder.hasChanged(); // Clear pending change flag
    targetADC = clampedADC;
    return rawAdc;
}

void setup() {
    Serial.begin(115200);

    pot.begin();
    motor.begin();
    encoder.begin();
    cadence.begin();
    uint32_t bootMs = millis();
    frameLed.begin(bootMs);
    screenPower.begin(bootMs);
    wakeBuzzer.begin(bootMs);

    // Sync initial encoder level to the current physical potentiometer position.
    // Set targetADC to clampedADC on boot so integer map() quantization does not
    // move the motor until the user actually turns the encoder or BLE commands a level.
    int initialADC = syncControllerToCurrentPot();
    int initialLevel = encoder.getLevel();

    bleServer.begin();

    bikeBle.onTargetResistanceChanged([](int newLevel) {
        if (wifiOta.isActive()) {
            return;
        }
        if (motorFaultLatched) {
            uint32_t now = millis();
            if (lastFaultLogMs == 0 || (now - lastFaultLogMs) >= 5000) {
                lastFaultLogMs = now;
                Serial.printf("[SAFETY] Ignoring BLE target level %d while motor fault is latched; send 's' or turn encoder to clear.\n",
                              newLevel);
            }
            fitnessBle.onExternalResistanceOverride();
            pendingFitnessBleLevel = false;
            return;
        }
        notifyBikeActivity(millis());
        fitnessBle.onExternalResistanceOverride();
        pendingFitnessBleLevel = false;
        pendingLevelSource = "Echelon";
        encoder.setLevel(newLevel); // Sync encoder state & trigger motor move in loop()
    });
    bikeBle.onLedCommand([](const uint8_t* payload, size_t payloadLen) {
        uint32_t nowMs = millis();
        frameLed.setEchelonOverride(payload, payloadLen, nowMs);
        screenPower.notifyActivity(nowMs);
    });
    bikeBle.onLedReset([]() {
        frameLed.clearEchelonOverride();
    });
    bikeBle.begin(bleServer);

    fitnessBle.onTargetResistanceChanged([](int newLevel) {
        if (wifiOta.isActive()) {
            fitnessBle.onExternalResistanceOverride();
            return;
        }
        if (motorFaultLatched) {
            uint32_t now = millis();
            if (lastFaultLogMs == 0 || (now - lastFaultLogMs) >= 5000) {
                lastFaultLogMs = now;
                Serial.printf("[SAFETY] Ignoring BLE target level %d while motor fault is latched; send 's' or turn encoder to clear.\n",
                              newLevel);
            }
            fitnessBle.onExternalResistanceOverride();
            pendingFitnessBleLevel = false;
            return;
        }
        notifyBikeActivity(millis());
        pendingFitnessBleLevel = true;
        pendingLevelSource = "FTMS";
        encoder.setLevel(newLevel); // Sync encoder state & trigger motor move in loop()
    });
    fitnessBle.begin(bleServer);

    wifiOta.onEnterOta([]() {
        motor.stop();
        motionController.reset();
        autoControlEnabled = false;
        fitnessBle.onExternalResistanceOverride();
        pendingFitnessBleLevel = false;
        trackedDir = MotorDirection::Stopped;
        lastMotorMode = motor.getModeChar();
        Serial.println("[OTA] Motor locked down while OTA mode is active.");
    });
    wifiOta.onExitOta([]() {
        motor.stop();
        motionController.reset();
        autoControlEnabled = false;
        fitnessBle.onExternalResistanceOverride();
        pendingFitnessBleLevel = false;
        trackedDir = MotorDirection::Stopped;
        lastMotorMode = motor.getModeChar();
        lastLoopMs = 0;
        syncControllerToCurrentPot();
        if (wifiOta.getLastError()[0] != '\0') {
            uint32_t nowMs = millis();
            frameLed.triggerOtaError(nowMs);
            screenPower.notifyActivity(nowMs);
        }
        Serial.printf("[OTA] Exited OTA mode; resynced Level: %2d / 32  |  Target ADC: %4d\n",
                      encoder.getLevel(), targetADC);
    });
    wifiOta.onOtaProgress([]() {
        updateStatusOutputs(millis(), true);
    });
    wifiOta.begin(bleServer);

    bleServer.startAdvertising();

    Serial.println("\n--- Exercise Bike Resistance Controller ---");
    Serial.printf("Initial Level: %2d / 32  |  Pot ADC: %4d  |  Target ADC: %4d\n",
                  initialLevel, initialADC, targetADC);
    Serial.println("Turn encoder to set level (1-32), send 'f'/'r'/'s' (manual), 'm' (log menu), or '?' (status).");
    if (wifiOta.isEnabled()) {
        Serial.printf("[OTA] Wi-Fi OTA enabled (%s.local:%u, triggered via BLE)\n",
                      OTA_HOSTNAME, static_cast<unsigned>(OTA_PORT));
    } else {
        Serial.println("[OTA] Wi-Fi OTA disabled (compile-time credentials not configured).");
    }
    serialLogMenu().printSummary([](const char* line) { Serial.println(line); });

#ifdef CONFIG_APP_ROLLBACK_ENABLE
    {
        const esp_partition_t* running = esp_ota_get_running_partition();
        esp_ota_img_states_t otaState;
        if (running != nullptr &&
            esp_ota_get_state_partition(running, &otaState) == ESP_OK &&
            otaState == ESP_OTA_IMG_PENDING_VERIFY) {
            esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
            if (err == ESP_OK) {
                Serial.println("[OTA] Firmware image verified; bootloader rollback cancelled.");
            } else {
                Serial.printf("[OTA] Warning: failed to confirm OTA image (err=%d)\n",
                              static_cast<int>(err));
            }
        }
    }
#endif
}

void loop() {
    PotentiometerReading reading = pot.read();
    int adc = reading.getRaw();

    // 1. Hard safety cutoff near the ends of the potentiometer track (evaluated FIRST
    //    before any BLE processing or Serial logging can introduce latency).
    if (motor.getDirection() == MotorDirection::Forward && adc >= MAX_SAFE_ADC) {
        Serial.printf("Reached MAX safe limit! Stopping (Pot ADC: %4d >= %d, Target ADC: %4d).\n",
                      adc, MAX_SAFE_ADC, targetADC);
        motor.stop();
        motionController.reset();
    } else if (motor.getDirection() == MotorDirection::Reverse && adc <= MIN_SAFE_ADC) {
        Serial.printf("Reached MIN safe limit! Stopping (Pot ADC: %4d <= %d, Target ADC: %4d).\n",
                      adc, MIN_SAFE_ADC, targetADC);
        motor.stop();
        motionController.reset();
    }

    uint32_t now = millis();
    uint32_t dtMs = (lastLoopMs == 0) ? 10U : (now - lastLoopMs);
    if (lastLoopMs != 0 && dtMs > 100) {
        Serial.printf("[WARN] Control loop stalled for %lu ms (Pot ADC: %4d, Target ADC: %4d, Mode: %c)\n",
                      static_cast<unsigned long>(dtMs), adc, targetADC, motor.getModeChar());
    }
    lastLoopMs = now;

    // 2. Service BLE connection restarts and on-demand Wi-Fi OTA state transitions
    bleServer.update();
    wifiOta.update();

    // 3. Process incoming BLE commands and push telemetry updates using an atomic
    //    cadence snapshot and true physical resistance during manual override or OTA lockdown.
    CadenceSensor::Snapshot cadenceSnap = cadence.getSnapshot();
    int reportedLevel = (autoControlEnabled && !wifiOta.isActive()) ? encoder.getLevel() : adcToLevel(adc);
    bikeBle.update(reportedLevel, cadenceSnap.rpm, cadenceSnap.revolutions);
    fitnessBle.update(reportedLevel, cadenceSnap);

    // 4. Enforce motor safety lockdown while OTA mode is active
    if (wifiOta.isActive()) {
        motor.stop();
        motionController.reset();
        encoder.hasChanged();
        trackedDir = MotorDirection::Stopped;
        lastMotorMode = motor.getModeChar();
        lastLoopMs = 0;
        while (Serial.available() > 0) {
            Serial.read();
        }
        updateStatusOutputs(millis(), false);
        delay(10);
        return;
    }

    // 5. Check for Rotary Encoder or BLE-commanded level changes
    if (encoder.hasChanged()) {
        const char* src = pendingLevelSource;
        pendingLevelSource = "Encoder";
        int level = encoder.getLevel();
        bool isPhysicalEncoder = (strcmp(src, "Encoder") == 0);
        if (isPhysicalEncoder) {
            motorFaultLatched = false;
        }
        if (!pendingFitnessBleLevel) {
            if (isPhysicalEncoder) {
                fitnessBle.onPhysicalResistanceChanged(level);
            } else {
                fitnessBle.onExternalResistanceOverride();
            }
        }
        pendingFitnessBleLevel = false;
        targetADC = levelToTargetADC(level);
        motionController.onTargetChanged();
        autoControlEnabled = true;
        notifyBikeActivity(millis());

        if (serialLogMenu().shouldLog(LogCategory::Motor)) {
            Serial.printf("Resistance Level: %2d / 32  |  Pot ADC: %4d  |  Target ADC: %4d  |  Err: %+5d  |  Src: %s\n",
                          level, adc, targetADC, targetADC - adc, src);
        }
    }

    // 6. Check for Serial commands ('m' log menu, '?' status, 'f'/'r'/'s' manual override)
    while (Serial.available() > 0) {
        char c = static_cast<char>(Serial.read());
        SerialKeyAction action = serialLogMenu().handleChar(
            c, [](const char* line) { Serial.println(line); });
        char motorCmd = '\0';
        if (action == SerialKeyAction::MotorForward) {
            motorCmd = 'f';
        } else if (action == SerialKeyAction::MotorReverse) {
            motorCmd = 'r';
        } else if (action == SerialKeyAction::MotorStop) {
            motorCmd = 's';
        }
        if (motorCmd != '\0') {
            autoControlEnabled = false;
            motorFaultLatched = false;
            motionController.reset();
            fitnessBle.onExternalResistanceOverride();
            pendingFitnessBleLevel = false;
            notifyBikeActivity(millis());
            motor.setModeChar(motorCmd, MOTOR_SPEED_PERCENT);
            if (motorCmd == 's') {
                // Keep encoder level aligned with new physical stopped position without re-enabling auto mode
                encoder.setLevel(adcToLevel(adc));
                encoder.hasChanged();
                targetADC = constrain(adc, MIN_SAFE_ADC, MAX_SAFE_ADC);
            }
            Serial.printf("Manual override: '%c'  |  Pot ADC: %4d  |  Target ADC: %4d\n",
                          motorCmd, adc, targetADC);
        } else if (action == SerialKeyAction::Ignored && c == '?') {
            int dispLevel = autoControlEnabled ? encoder.getLevel() : adcToLevel(adc);
            Serial.printf("[%lu ms] Status  |  Level: %2d/32  |  Pot ADC: %4d (%4d mV)  |  Target ADC: %4d  |  Err: %+5d  |  Mode: %c  |  Speed: %4.1f%%  |  Auto: %s  |  Fault: %s\n",
                          static_cast<unsigned long>(now), dispLevel, adc, reading.getMilliVolts(),
                          targetADC, targetADC - adc, motor.getModeChar(), motor.getSpeedPercent(),
                          autoControlEnabled ? "ON" : "OFF",
                          motorFaultLatched ? "LATCHED" : "OK");
        }
    }

    // 7. Closed-loop position control with ramped acceleration/deceleration in automatic mode
    if (autoControlEnabled) {
        MotionOutput out = motionController.update(adc, targetADC, dtMs);
        if (out.direction == MotorDirection::Forward && adc < MAX_SAFE_ADC) {
            motor.forward(out.speedPercent);
        } else if (out.direction == MotorDirection::Reverse && adc > MIN_SAFE_ADC) {
            motor.reverse(out.speedPercent);
        } else {
            motor.stop();
        }
    }

    // 8. Wrong-direction & stall safety watchdog (automatic mode only)
    if (autoControlEnabled && motor.isRunning()) {
        MotorDirection dir = motor.getDirection();
        if (dir != trackedDir) {
            trackedDir = dir;
            moveStartMs = now;
            moveStartAdc = adc;
            lastProgressMs = now;
            bestProgressAdc = adc;
        } else if (dir == MotorDirection::Forward) {
            if (adc >= bestProgressAdc + MOTOR_STALL_MIN_PROGRESS_ADC) {
                bestProgressAdc = adc;
                lastProgressMs = now;
            } else if (adc > bestProgressAdc) {
                bestProgressAdc = adc;
            }
            if ((now - moveStartMs) >= MOTOR_WRONG_DIR_GRACE_MS &&
                adc <= bestProgressAdc - MOTOR_WRONG_DIR_DELTA_ADC) {
                motor.stop();
                motionController.reset();
                autoControlEnabled = false;
                motorFaultLatched = true;
                trackedDir = MotorDirection::Stopped;
                fitnessBle.onExternalResistanceOverride();
                pendingFitnessBleLevel = false;
                Serial.printf("[SAFETY] Motor moving WRONG WAY during Forward! Start ADC: %4d, Peak: %4d, Now: %4d, Target: %4d. Stopped & latched fault.\n",
                              moveStartAdc, bestProgressAdc, adc, targetADC);
            }
        } else if (dir == MotorDirection::Reverse) {
            if (adc <= bestProgressAdc - MOTOR_STALL_MIN_PROGRESS_ADC) {
                bestProgressAdc = adc;
                lastProgressMs = now;
            } else if (adc < bestProgressAdc) {
                bestProgressAdc = adc;
            }
            if ((now - moveStartMs) >= MOTOR_WRONG_DIR_GRACE_MS &&
                adc >= bestProgressAdc + MOTOR_WRONG_DIR_DELTA_ADC) {
                motor.stop();
                motionController.reset();
                autoControlEnabled = false;
                motorFaultLatched = true;
                trackedDir = MotorDirection::Stopped;
                fitnessBle.onExternalResistanceOverride();
                pendingFitnessBleLevel = false;
                Serial.printf("[SAFETY] Motor moving WRONG WAY during Reverse! Start ADC: %4d, Min: %4d, Now: %4d, Target: %4d. Stopped & latched fault.\n",
                              moveStartAdc, bestProgressAdc, adc, targetADC);
            }
        }

        if (!motorFaultLatched && motor.isRunning() &&
            (now - lastProgressMs) >= MOTOR_STALL_TIMEOUT_MS) {
            motor.stop();
            motionController.reset();
            autoControlEnabled = false;
            motorFaultLatched = true;
            trackedDir = MotorDirection::Stopped;
            fitnessBle.onExternalResistanceOverride();
            pendingFitnessBleLevel = false;
            Serial.printf("[SAFETY] Motor stall/no-progress (%lu ms)! Mode: %c, Start ADC: %4d, Best: %4d, Now: %4d, Target: %4d. Stopped & latched fault.\n",
                          static_cast<unsigned long>(now - lastProgressMs),
                          motor.getModeChar(), moveStartAdc, bestProgressAdc, adc, targetADC);
        }
    } else {
        trackedDir = MotorDirection::Stopped;
    }

    // 9. Motor state-transition and periodic status logging (gated by SerialLogMenu)
    char curMode = motor.getModeChar();
    if (curMode != lastMotorMode) {
        if (serialLogMenu().shouldLog(LogCategory::Motor)) {
            Serial.printf("[%lu ms] [Motor] %c -> %c  |  Speed: %4.1f%%  |  Level: %2d/32  |  Pot ADC: %4d  |  Target ADC: %4d  |  Err: %+5d\n",
                          static_cast<unsigned long>(now), lastMotorMode, curMode,
                          motor.getSpeedPercent(),
                          autoControlEnabled ? encoder.getLevel() : adcToLevel(adc),
                          adc, targetADC, targetADC - adc);
        }
        lastMotorMode = curMode;
        lastMotionPrintMs = now;
    } else if (serialLogMenu().shouldLog(LogCategory::Motor)) {
        if (now - lastPrintMs >= 200) {
            lastPrintMs = now;
            Serial.printf("Level: %2d/32  |  Target ADC: %4d  |  Pot ADC: %4d  |  Mode: %c  |  Speed: %4.1f%%\n",
                          autoControlEnabled ? encoder.getLevel() : adcToLevel(adc),
                          targetADC, adc, motor.getModeChar(), motor.getSpeedPercent());
        }
    }

    // 10. Update frame status LED pattern and switched 12V screen power state
    updateStatusOutputs(millis(), (cadenceSnap.rpm > 0) || bikeBle.isStreamingEnabled());

    delay(10);
}

#endif // PIO_UNIT_TESTING
#endif // ARDUINO
