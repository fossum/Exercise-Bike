#include "motion_controller.h"

#include <cstdlib>

namespace {
float clampFloat(float value, float minVal, float maxVal) {
  if (value < minVal) {
    return minVal;
  }
  if (value > maxVal) {
    return maxVal;
  }
  return value;
}

MotionConfig sanitizeConfig(MotionConfig cfg) {
  cfg.minSpeedPercent = clampFloat(cfg.minSpeedPercent, 0.0f, 100.0f);
  cfg.maxSpeedPercent = clampFloat(cfg.maxSpeedPercent, cfg.minSpeedPercent, 100.0f);
  if (cfg.stopDeadbandAdc < 0) {
    cfg.stopDeadbandAdc = 0;
  }
  if (cfg.startDeadbandAdc < cfg.stopDeadbandAdc) {
    cfg.startDeadbandAdc = cfg.stopDeadbandAdc;
  }
  return cfg;
}
} // namespace

MotionController::MotionController(const MotionConfig& config)
    : config_(sanitizeConfig(config)) {}

void MotionController::reset() {
  state_ = MotionState::Idle;
  direction_ = MotorDirection::Stopped;
  speedPercent_ = 0.0f;
  timerMs_ = 0;
}

void MotionController::onTargetChanged() {
  if (state_ == MotionState::Settling) {
    state_ = MotionState::Idle;
    timerMs_ = 0;
  }
}

MotionState MotionController::getState() const {
  return state_;
}

MotorDirection MotionController::getDirection() const {
  return direction_;
}

float MotionController::getSpeedPercent() const {
  return speedPercent_;
}

const MotionConfig& MotionController::getConfig() const {
  return config_;
}

bool MotionController::canMove(MotorDirection dir, int adc) const {
  if (dir == MotorDirection::Forward) {
    return adc < config_.maxSafeAdc;
  }
  if (dir == MotorDirection::Reverse) {
    return adc > config_.minSafeAdc;
  }
  return false;
}

float MotionController::computeDistanceCap(int dist) const {
  if (dist >= config_.decelWindowAdc || config_.decelWindowAdc <= config_.stopDeadbandAdc) {
    return config_.maxSpeedPercent;
  }
  if (dist <= config_.stopDeadbandAdc) {
    return config_.minSpeedPercent;
  }
  float span = static_cast<float>(config_.decelWindowAdc - config_.stopDeadbandAdc);
  float ratio = static_cast<float>(dist - config_.stopDeadbandAdc) / span;
  return config_.minSpeedPercent + (config_.maxSpeedPercent - config_.minSpeedPercent) * ratio;
}

MotionOutput MotionController::update(int adc, int targetAdc, uint32_t dtMs) {
  uint32_t stepMs = (dtMs > config_.maxStepDtMs) ? config_.maxStepDtMs : dtMs;
  int error = targetAdc - adc;
  int dist = std::abs(error);

  if (state_ == MotionState::Settling) {
    timerMs_ += stepMs;
    if (timerMs_ < config_.settleMs) {
      return {MotorDirection::Stopped, 0.0f};
    }
    state_ = MotionState::Idle;
    timerMs_ = 0;
  } else if (state_ == MotionState::ReversingPause) {
    timerMs_ += stepMs;
    if (timerMs_ < config_.reversalPauseMs) {
      return {MotorDirection::Stopped, 0.0f};
    }
    state_ = MotionState::Idle;
    timerMs_ = 0;
  }

  if (state_ == MotionState::Idle) {
    if (error > config_.startDeadbandAdc && canMove(MotorDirection::Forward, adc)) {
      state_ = MotionState::Running;
      direction_ = MotorDirection::Forward;
      speedPercent_ = config_.minSpeedPercent;
      return {direction_, speedPercent_};
    }
    if (error < -config_.startDeadbandAdc && canMove(MotorDirection::Reverse, adc)) {
      state_ = MotionState::Running;
      direction_ = MotorDirection::Reverse;
      speedPercent_ = config_.minSpeedPercent;
      return {direction_, speedPercent_};
    }
    return {MotorDirection::Stopped, 0.0f};
  }

  // state_ == MotionState::Running
  if (!canMove(direction_, adc)) {
    reset();
    return {MotorDirection::Stopped, 0.0f};
  }

  if ((direction_ == MotorDirection::Forward && error < -config_.startDeadbandAdc) ||
      (direction_ == MotorDirection::Reverse && error > config_.startDeadbandAdc)) {
    state_ = MotionState::ReversingPause;
    direction_ = MotorDirection::Stopped;
    speedPercent_ = 0.0f;
    timerMs_ = 0;
    return {MotorDirection::Stopped, 0.0f};
  }

  if ((direction_ == MotorDirection::Forward && error <= config_.stopDeadbandAdc) ||
      (direction_ == MotorDirection::Reverse && error >= -config_.stopDeadbandAdc)) {
    state_ = MotionState::Settling;
    direction_ = MotorDirection::Stopped;
    speedPercent_ = 0.0f;
    timerMs_ = 0;
    return {MotorDirection::Stopped, 0.0f};
  }

  float span = config_.maxSpeedPercent - config_.minSpeedPercent;
  float distanceCap = computeDistanceCap(dist);
  float accelAllowed = (config_.accelDurationMs > 0)
                           ? (speedPercent_ + span * (static_cast<float>(stepMs) /
                                                      static_cast<float>(config_.accelDurationMs)))
                           : config_.maxSpeedPercent;
  float decelFloor = (config_.decelDurationMs > 0)
                         ? (speedPercent_ - span * (static_cast<float>(stepMs) /
                                                    static_cast<float>(config_.decelDurationMs)))
                         : config_.minSpeedPercent;

  float lowerBound = (decelFloor > config_.minSpeedPercent) ? decelFloor : config_.minSpeedPercent;
  float upperBound = (accelAllowed < config_.maxSpeedPercent) ? accelAllowed : config_.maxSpeedPercent;
  if (lowerBound > upperBound) {
    lowerBound = upperBound;
  }

  float nextSpeed = clampFloat(distanceCap, lowerBound, upperBound);
  speedPercent_ = clampFloat(nextSpeed, config_.minSpeedPercent, config_.maxSpeedPercent);
  return {direction_, speedPercent_};
}
