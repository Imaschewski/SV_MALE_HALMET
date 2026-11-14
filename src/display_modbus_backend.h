#ifndef HALMET_DISPLAY_MODBUS_BACKEND_H_
#define HALMET_DISPLAY_MODBUS_BACKEND_H_

#include <algorithm>
#include <cmath>
#include <deque>
#include "alarm_backend.h"
#include "halmet_bme280.h"
#include "display_modbus_state.h"
#include "measurement.h"

namespace halmet {
class RpmController;
class CalibratedTank;
class N2kReceiver;
class SeaStateCalculator;

namespace modbus {
inline void environment_register(RegisterImage& image, uint16_t address,
                                 bool sign, double scale,
                                 const Measurement<double>& local,
                                 uint64_t now) {
  image.scalar(address, 1, sign,
      local.value() ? std::optional<double>{*local.value()} : std::nullopt,
      scale, local.quality(now) == MeasurementQuality::VALID
          ? Quality::Valid : Quality::Unavailable,
      address + 1, address + 2,
      source_age(now, local.last_valid_update_ms()));
}

struct GustSample {
  std::optional<double> value;
  Quality quality = Quality::Unavailable;
  std::optional<uint64_t> last_valid_ms;
};

inline double normalized_wind_degrees(double degrees) {
  degrees = std::fmod(degrees, 360.0);
  if (degrees < 0) degrees += 360.0;
  return std::fmod(std::round(degrees * 10), 3600.0) / 10;
}

class TrueWindGust {
 public:
  const GustSample& update(double knots, Quality quality,
                          std::optional<uint64_t> sample_ms, uint64_t now_ms) {
    if (quality != Quality::Valid || !sample_ms || *sample_ms > now_ms ||
        !std::isfinite(knots) || knots < 0) {
      samples_.clear();
      result_.quality = quality == Quality::Valid ? Quality::Invalid : quality;
      return result_;
    }
    if (now_ms - *sample_ms > 1000) {
      samples_.clear();
      result_.quality = Quality::Unavailable;
      return result_;
    }
    if (!samples_.empty() && *sample_ms < samples_.back().time) {
      samples_.clear();
      result_.quality = Quality::Invalid;
      return result_;
    }
    if (!samples_.empty() && *sample_ms == samples_.back().time) {
      if (samples_.back().knots == knots) return result_;
      samples_.back().knots = knots;
    } else {
      if (!samples_.empty() && *sample_ms - samples_.back().time > 1000)
        samples_.clear();
      samples_.push_back({*sample_ms, knots});
    }
    result_.quality = Quality::Unavailable;
    if (*sample_ms < 3000) return result_;
    const auto begin = *sample_ms - 3000;
    while (samples_.size() > 2 && samples_[1].time <= begin)
      samples_.pop_front();
    if (samples_.front().time > begin) return result_;
    double area = 0;
    for (size_t i = 1; i < samples_.size(); ++i) {
      const auto& left = samples_[i - 1];
      const auto& right = samples_[i];
      const auto start = std::max(begin, left.time);
      if (right.time <= start) continue;
      const double interpolated = left.knots + (right.knots - left.knots) *
          double(start - left.time) / double(right.time - left.time);
      area += (interpolated + right.knots) * 0.5 * (right.time - start);
    }
    result_.value = area / 3000.0;
    result_.quality = Quality::Valid;
    result_.last_valid_ms = *sample_ms;
    return result_;
  }
  const GustSample& sample() const { return result_; }
 private:
  struct Point { uint64_t time; double knots; };
  std::deque<Point> samples_;
  GustSample result_;
};

class RuntimeBackend : public CommandBackend {
 public:
  void bind(RpmController* rpm, CalibratedTank* diesel, CalibratedTank* water,
            N2kReceiver* receiver, SeaStateCalculator* sea);
  void analog(uint16_t target, const Measurement<float>& raw, bool present = true);
  void n2k_message(uint64_t now_ms);
  void bind_environment(const EnvironmentMeasurements* environment) {
    environment_ = environment;
  }
  void bind_alarms(AlarmBackend* alarms) { alarms_ = alarms; }
  RegisterImage capture(uint64_t now_ms);
  AlarmSnapshot alarms(uint64_t now_ms) const override {
    return alarms_ ? alarms_->snapshot(now_ms) : AlarmSnapshot{};
  }
  Outcome acknowledge(uint32_t mask, uint16_t generation, uint64_t now_ms) override {
    return alarms_ ? alarms_->acknowledge(mask, generation, now_ms)
                   : Outcome{CommandResult::Rejected, 2};
  }
  Outcome rpm_command(uint16_t code, uint32_t argument, uint64_t now_ms) override;
  RawTank raw_tank(uint16_t target, uint64_t now_ms) const override;
  uint32_t tank_revision(uint16_t target) const override;
  uint16_t tank_flags(uint16_t target) const override;
  Outcome commit_tank(uint16_t target, uint32_t capacity,
                      const std::array<float, 4>& points,
                      uint32_t expected_revision, uint64_t now_ms) override;
 private:
  CalibratedTank* tank(uint16_t target) const;
  void observe_wind(uint64_t now_ms);
  RpmController* rpm_ = nullptr;
  CalibratedTank* diesel_ = nullptr;
  CalibratedTank* water_ = nullptr;
  N2kReceiver* receiver_ = nullptr;
  SeaStateCalculator* sea_ = nullptr;
  const EnvironmentMeasurements* environment_ = nullptr;
  AlarmBackend* alarms_ = nullptr;
  Measurement<float> diesel_raw_{2000};
  Measurement<float> water_raw_{2000};
  bool diesel_source_ = false;
  bool water_source_ = false;
  uint32_t diesel_revision_ = 0;
  uint32_t water_revision_ = 0;
  uint16_t diesel_flags_ = 0;
  uint16_t water_flags_ = 0;
  std::optional<uint64_t> last_n2k_ms_;
  TrueWindGust gust_;
  RegisterImage image_;
};
}  // namespace modbus
}  // namespace halmet

#endif
