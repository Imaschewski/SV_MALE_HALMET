#ifndef HALMET_SRC_CALIBRATED_TANK_H_
#define HALMET_SRC_CALIBRATED_TANK_H_

#include <array>
#include <limits>
#include <mutex>

#include "measurement.h"
#include "sensesp/transforms/curveinterpolator.h"

namespace halmet {

struct TankCalibration {
  float capacity_liters = 150;
  std::array<float, 4> raw_points{};
  bool calibrated = false;

  static constexpr bool finite(float value) {
    return value >= -std::numeric_limits<float>::max() &&
           value <= std::numeric_limits<float>::max();
  }

  static constexpr bool valid_capacity(float capacity) {
    return finite(capacity) && capacity > 80 &&
           capacity > capacity - 40 && capacity - 40 > capacity - 80;
  }

  static constexpr bool valid_points(const std::array<float, 4>& points) {
    for (float point : points) {
      if (!finite(point)) {
        return false;
      }
    }
    return (points[0] < points[1] && points[1] < points[2] &&
            points[2] < points[3]) ||
           (points[0] > points[1] && points[1] > points[2] &&
            points[2] > points[3]);
  }
};

struct TankSnapshot {
  Measurement<float> liters;
  Measurement<float> percent;
  uint32_t capacity;
  uint32_t revision;
  uint16_t flags;
  uint64_t configuration_ms;
  bool configuration_ready;
};

class CalibratedTank : public sensesp::FileSystemSaveable {
 public:
  explicit CalibratedTank(const String& config_path);

  float capacity_liters() const {
    return calibration_.capacity_liters;
  }
  bool calibrated() const { return calibration_.calibrated; }
  const std::array<float, 4>& raw_points() const {
    return calibration_.raw_points;
  }
  bool set_capacity_liters(float capacity);
  // Points are real measurements in full, minus 40 l, minus 80 l, empty order.
  bool calibrate(const std::array<float, 4>& raw_points);
  void update(const Measurement<float>& raw, uint64_t now_ms);
  const Measurement<float>& liters() const { return liters_; }
  const Measurement<float>& percent() const { return percent_; }
  bool to_json(JsonObject& root) override;
  bool from_json(const JsonObject& root) override;
  bool save() override;
  bool commit_calibration(uint32_t capacity_centi_liters,
                          const std::array<float, 4>& points,
                          uint32_t expected_revision);
  bool configuration_ready() const { return configuration_ready_; }
  uint32_t configuration_revision() const { return configuration_revision_; }
  uint64_t configuration_time_ms() const { return configuration_time_ms_; }
  uint32_t capacity_centi_liters() const { return capacity_centi_liters_; }
  uint16_t configuration_flags() const {
    return (calibrated() ? 1 : 0) | (default_capacity_ ? 2 : 0);
  }
  TankSnapshot snapshot() const {
    const std::lock_guard<std::recursive_mutex> lock(mutex_);
    return {liters_, percent_, capacity_centi_liters_, configuration_revision_,
            configuration_flags(), configuration_time_ms_, configuration_ready_};
  }

 private:
  bool persist(const TankCalibration& candidate, uint32_t capacity, bool is_default);
  void rebuild_curve();

  TankCalibration calibration_;
  sensesp::CurveInterpolator curve_;
  Measurement<float> liters_{2000};
  Measurement<float> percent_{2000};
  bool configuration_ready_ = false;
  bool default_capacity_ = true;
  bool require_new_sample_ = true;
  uint32_t capacity_centi_liters_ = 15000;
  uint32_t configuration_revision_ = 0;
  uint64_t configuration_time_ms_ = 0;
  mutable std::recursive_mutex mutex_;
};

}  // namespace halmet

#endif
