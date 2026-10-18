#include "calibrated_tank.h"

#include <algorithm>

#include <SPIFFS.h>

namespace halmet {

CalibratedTank::CalibratedTank(const String& config_path)
    : sensesp::FileSystemSaveable(config_path) {
  load();
}

bool CalibratedTank::set_capacity_liters(float capacity) {
  if (!TankCalibration::valid_capacity(capacity)) {
    ESP_LOGW("Tank", "Rejected capacity: requires finite C > 80 liters");
    return false;
  }
  auto candidate = calibration_;
  candidate.capacity_liters = capacity;
  return persist(candidate);
}

bool CalibratedTank::calibrate(const std::array<float, 4>& raw_points) {
  if (!TankCalibration::valid_points(raw_points)) {
    ESP_LOGW("Tank", "Rejected calibration: raw points not strictly monotonic");
    return false;
  }
  auto candidate = calibration_;
  candidate.raw_points = raw_points;
  candidate.calibrated = true;
  return persist(candidate);
}

bool CalibratedTank::persist(const TankCalibration& candidate) {
  const auto previous = calibration_;
  calibration_ = candidate;
  if (!save()) {
    calibration_ = previous;
    ESP_LOGE("Tank", "Could not save tank calibration");
    return false;
  }
  rebuild_curve();
  return true;
}

void CalibratedTank::rebuild_curve() {
  curve_.clear_samples();
  if (calibration_.calibrated) {
    const float capacity = capacity_liters();
    const std::array<float, 4> liters{capacity, capacity - 40, capacity - 80, 0};
    for (size_t i = 0; i < liters.size(); ++i) {
      curve_.add_sample({calibration_.raw_points[i], liters[i]});
    }
  }
  // A configuration change is not a new real sensor measurement.
  liters_.mark_unavailable();
  percent_.mark_unavailable();
}

void CalibratedTank::update(const Measurement<float>& raw, uint64_t now_ms) {
  if (!calibrated()) {
    liters_.mark_unavailable();
    percent_.mark_unavailable();
    return;
  }
  const auto quality = raw.quality(now_ms);
  if (quality == MeasurementQuality::UNAVAILABLE) {
    liters_.mark_unavailable();
    percent_.mark_unavailable();
    return;
  }
  if (quality == MeasurementQuality::INVALID ||
      (raw.value() && !TankCalibration::finite(*raw.value()))) {
    liters_.mark_invalid();
    percent_.mark_invalid();
    if (quality != MeasurementQuality::INVALID) {
      ESP_LOGW("Tank", "Non-finite raw tank measurement");
    }
    return;
  }

  const auto& points = calibration_.raw_points;
  const auto bounds = std::minmax(points.front(), points.back());
  curve_.set(std::clamp(*raw.value(), bounds.first, bounds.second));
  const float interpolated = curve_.get();
  if (!TankCalibration::finite(interpolated)) {
    liters_.mark_invalid();
    percent_.mark_invalid();
    ESP_LOGE("Tank", "Non-finite tank interpolation result");
    return;
  }
  const float liters = std::clamp(interpolated, 0.0f, capacity_liters());
  // Copy the source timeout and timestamp, including an already stale sample.
  liters_ = raw;
  percent_ = raw;
  liters_.update(liters, *raw.last_valid_update_ms());
  percent_.update(
      std::clamp(liters / capacity_liters() * 100, 0.0f, 100.0f),
      *raw.last_valid_update_ms());
}

bool CalibratedTank::to_json(JsonObject& root) {
  root["capacity_liters"] = static_cast<double>(capacity_liters());
  root["calibrated"] = calibrated();
  if (calibrated()) {
    auto points = root["raw_points"].to<JsonArray>();
    for (float point : calibration_.raw_points) {
      points.add(static_cast<double>(point));
    }
  }
  return true;
}

bool CalibratedTank::save() {
  if (!sensesp::FileSystemSaveable::save()) {
    return false;
  }
  String filename;
  if (!find_config_file(get_config_path(), filename)) {
    return false;
  }
  auto file = SPIFFS.open(filename, "r");
  if (!file) {
    return false;
  }
  const String stored = file.readString();
  file.close();
  JsonDocument expected;
  auto root = expected.to<JsonObject>();
  to_json(root);
  String serialized;
  serializeJson(expected, serialized);
  return stored == serialized;
}

bool CalibratedTank::from_json(const JsonObject& root) {
  TankCalibration candidate;
  if (!root["capacity_liters"].is<float>() ||
      !root["calibrated"].is<bool>()) {
    ESP_LOGE("Tank", "Missing or invalid persisted tank configuration");
    return false;
  }
  candidate.capacity_liters = root["capacity_liters"].as<float>();
  candidate.calibrated = root["calibrated"].as<bool>();
  if (!TankCalibration::valid_capacity(candidate.capacity_liters)) {
    ESP_LOGE("Tank", "Invalid persisted tank capacity");
    return false;
  }
  if (candidate.calibrated) {
    const auto points = root["raw_points"].as<JsonArrayConst>();
    if (points.size() != candidate.raw_points.size()) {
      ESP_LOGE("Tank", "Persisted calibration requires four raw points");
      return false;
    }
    for (size_t i = 0; i < candidate.raw_points.size(); ++i) {
      if (!points[i].is<float>()) {
        ESP_LOGE("Tank", "Invalid persisted raw calibration point");
        return false;
      }
      candidate.raw_points[i] = points[i].as<float>();
    }
    if (!TankCalibration::valid_points(candidate.raw_points)) {
      ESP_LOGE("Tank", "Persisted raw points are not strictly monotonic");
      return false;
    }
  }
  calibration_ = candidate;
  rebuild_curve();
  return true;
}

}  // namespace halmet
