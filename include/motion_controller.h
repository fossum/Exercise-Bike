#ifndef MOTION_CONTROLLER_H
#define MOTION_CONTROLLER_H

#include <cstdint>
#include "motor.h"

enum class MotionState {
  Idle,
  Running,
  ReversingPause,
  Settling
};

struct MotionConfig {
  float minSpeedPercent = 35.0f;
  float maxSpeedPercent = 80.0f;
  uint32_t accelDurationMs = 250;
  uint32_t decelDurationMs = 150;
  int decelWindowAdc = 120;
  int startDeadbandAdc = 30;
  int stopDeadbandAdc = 15;
  uint32_t settleMs = 150;
  uint32_t reversalPauseMs = 50;
  int minSafeAdc = 400;
  int maxSafeAdc = 1920;
  uint32_t maxStepDtMs = 100;
};

struct MotionOutput {
  MotorDirection direction = MotorDirection::Stopped;
  float speedPercent = 0.0f;
};

class MotionController {
public:
  explicit MotionController(const MotionConfig& config = MotionConfig{});

  MotionOutput update(int adc, int targetAdc, uint32_t dtMs);
  void onTargetChanged();
  void reset();

  MotionState getState() const;
  MotorDirection getDirection() const;
  float getSpeedPercent() const;
  const MotionConfig& getConfig() const;

private:
  bool canMove(MotorDirection dir, int adc) const;
  float computeDistanceCap(int dist) const;

  MotionConfig config_;
  MotionState state_ = MotionState::Idle;
  MotorDirection direction_ = MotorDirection::Stopped;
  float speedPercent_ = 0.0f;
  uint32_t timerMs_ = 0;
};

#endif // MOTION_CONTROLLER_H
