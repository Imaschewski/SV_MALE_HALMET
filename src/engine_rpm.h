#ifndef HALMET_SRC_ENGINE_RPM_H_
#define HALMET_SRC_ENGINE_RPM_H_

#include <limits>

#include "measurement.h"

namespace halmet {

class EngineRpm {
 public:
  static constexpr uint64_t kStaleAfterMs = 2000;
  static constexpr uint64_t kCheckpointMs = 60000;

  constexpr void advance(uint64_t now_ms) {
    if (running_ && raw_.last_valid_update_ms()) {
      const uint64_t expiry = *raw_.last_valid_update_ms() + kStaleAfterMs;
      const uint64_t end = now_ms < expiry ? now_ms : expiry;
      if (end > accounted_ms_) {
        total_seconds_ += (end - accounted_ms_) / 1000.0;
      }
    }
    accounted_ms_ = now_ms;
    running_ = calibrated_.quality(now_ms) == MeasurementQuality::VALID &&
               *calibrated_.value() > running_threshold_;
  }

  constexpr void update(float raw_rpm, uint64_t now_ms) {
    advance(now_ms);
    if (!nonnegative_finite(raw_rpm) ||
        !nonnegative_finite(raw_rpm * factor_)) {
      raw_.mark_invalid();
      calibrated_.mark_invalid();
      running_ = false;
      return;
    }
    raw_.update(raw_rpm, now_ms);
    calibrated_.update(raw_rpm * factor_, now_ms);
    running_ = raw_rpm * factor_ > running_threshold_;
  }

  constexpr void unavailable(uint64_t now_ms) {
    advance(now_ms);
    raw_.mark_unavailable();
    calibrated_.mark_unavailable();
    running_ = false;
  }

  constexpr bool set_factor(float factor, uint64_t now_ms) {
    if (!nonnegative_finite(factor) || factor == 0 ||
        (raw_.quality(now_ms) == MeasurementQuality::VALID &&
         !nonnegative_finite(*raw_.value() * factor))) {
      return false;
    }
    advance(now_ms);
    factor_ = factor;
    if (raw_.quality(now_ms) == MeasurementQuality::VALID) {
      // Recalibration is not a new sensor sample: retain its original timestamp.
      calibrated_.update(*raw_.value() * factor_, *raw_.last_valid_update_ms());
    }
    running_ = calibrated_.quality(now_ms) == MeasurementQuality::VALID &&
               *calibrated_.value() > running_threshold_;
    return true;
  }

  constexpr bool calibrate_reference(float reference_rpm, uint64_t now_ms) {
    return nonnegative_finite(reference_rpm) && reference_rpm > 0 &&
           raw_.quality(now_ms) == MeasurementQuality::VALID &&
           *raw_.value() > 0 &&
           set_factor(reference_rpm / *raw_.value(), now_ms);
  }

  constexpr bool set_total_hours(double hours, uint64_t now_ms) {
    if (!(hours >= 0 && hours <= std::numeric_limits<double>::max() / 3600)) {
      return false;
    }
    advance(now_ms);
    total_seconds_ = hours * 3600;
    return true;
  }

  constexpr bool set_running_threshold(float rpm, uint64_t now_ms) {
    if (!nonnegative_finite(rpm)) {
      return false;
    }
    advance(now_ms);
    running_threshold_ = rpm;
    running_ = calibrated_.quality(now_ms) == MeasurementQuality::VALID &&
               *calibrated_.value() > running_threshold_;
    return true;
  }

  constexpr bool running(uint64_t now_ms) const {
    return calibrated_.quality(now_ms) == MeasurementQuality::VALID &&
           *calibrated_.value() > running_threshold_;
  }
  constexpr float factor() const { return factor_; }
  constexpr float running_threshold() const { return running_threshold_; }
  constexpr double total_hours() const { return total_seconds_ / 3600; }
  constexpr const Measurement<float>& raw() const { return raw_; }
  constexpr const Measurement<float>& calibrated() const { return calibrated_; }

 private:
  static constexpr bool nonnegative_finite(float value) {
    return value >= 0 && value <= std::numeric_limits<float>::max();
  }

  Measurement<float> raw_{kStaleAfterMs};
  Measurement<float> calibrated_{kStaleAfterMs};
  float factor_ = 1;
  float running_threshold_ = 0;
  double total_seconds_ = 0;
  uint64_t accounted_ms_ = 0;
  bool running_ = false;
};

}  // namespace halmet

#endif
