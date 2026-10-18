#ifndef HALMET_SRC_CALIBRATED_TANK_H_
#define HALMET_SRC_CALIBRATED_TANK_H_

#include <array>
#include <limits>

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

 private:
  bool persist(const TankCalibration& candidate);
  void rebuild_curve();

  TankCalibration calibration_;
  sensesp::CurveInterpolator curve_;
  Measurement<float> liters_{2000};
  Measurement<float> percent_{2000};
};

}  // namespace halmet

#endif
