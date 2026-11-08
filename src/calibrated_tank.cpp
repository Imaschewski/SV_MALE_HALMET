#include "calibrated_tank.h"

#include <algorithm>
#include <cmath>

#include <SPIFFS.h>
#include "esp_timer.h"
#include "modbus_config_store.h"

namespace halmet {

CalibratedTank::CalibratedTank(const String& config_path)
    : sensesp::FileSystemSaveable(config_path) {
  JsonDocument document;
  const auto stored = load_modbus_config(config_path, document);
  if (stored == ConfigLoad::Loaded) {
    const auto root = document.as<JsonObject>();
    configuration_ready_ = from_json(root);
  } else if (stored == ConfigLoad::Missing && SPIFFS.totalBytes() > 0) {
    String filename;
    configuration_ready_ = find_config_file(config_path, filename) ? load() : save();
  }
  configuration_time_ms_ = esp_timer_get_time() / 1000ULL;
  if (!configuration_ready_) ESP_LOGE("Tank", "Configuration unavailable: %s", config_path.c_str());
}

bool CalibratedTank::set_capacity_liters(float capacity) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!TankCalibration::valid_capacity(capacity)) {
    ESP_LOGW("Tank", "Rejected capacity: requires finite C > 80 liters");
    return false;
  }
  auto candidate = calibration_;
  candidate.capacity_liters = capacity;
  const double centi = std::round(static_cast<double>(capacity) * 100);
  if (centi > 4294967294.0) {
    ESP_LOGW("Tank", "Capacity exceeds Modbus measurement range");
    return false;
  }
  return persist(candidate, static_cast<uint32_t>(centi), false);
}

bool CalibratedTank::calibrate(const std::array<float, 4>& raw_points) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!TankCalibration::valid_points(raw_points)) {
    ESP_LOGW("Tank", "Rejected calibration: raw points not strictly monotonic");
    return false;
  }
  auto candidate = calibration_;
  candidate.raw_points = raw_points;
  candidate.calibrated = true;
  return persist(candidate, capacity_centi_liters_, default_capacity_);
}

bool CalibratedTank::commit_calibration(uint32_t capacity,
                                        const std::array<float, 4>& points,
                                        uint32_t expected_revision) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (expected_revision != configuration_revision_ || capacity == UINT32_MAX ||
      !TankCalibration::valid_capacity(capacity / 100.0f) ||
      !TankCalibration::valid_points(points)) {
    ESP_LOGW("Tank", "Rejected complete calibration dataset");
    return false;
  }
  auto candidate = calibration_;
  candidate.capacity_liters = capacity / 100.0f;
  candidate.raw_points = points;
  candidate.calibrated = true;
  return persist(candidate, capacity, false);
}
bool CalibratedTank::persist(const TankCalibration& candidate, uint32_t capacity,
                             bool is_default) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!configuration_ready_ || configuration_revision_ == UINT32_MAX) {
    ESP_LOGE("Tank", "Configuration not initialized or revision exhausted");
    return false;
  }
  const auto previous = calibration_;
  const auto old_capacity = capacity_centi_liters_;
  const auto old_default = default_capacity_;
  calibration_ = candidate;
  capacity_centi_liters_ = capacity;
  default_capacity_ = is_default;
  ++configuration_revision_;
  if (!save()) {
    calibration_ = previous;
    capacity_centi_liters_ = old_capacity;
    default_capacity_ = old_default;
    --configuration_revision_;
    ESP_LOGE("Tank", "Could not save tank calibration");
    return false;
  }
  configuration_time_ms_ = esp_timer_get_time() / 1000ULL;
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
  require_new_sample_ = true;
}

void CalibratedTank::update(const Measurement<float>& raw, uint64_t now_ms) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!configuration_ready_ || !calibrated() ||
      (require_new_sample_ && (!raw.last_valid_update_ms() ||
       *raw.last_valid_update_ms() <= configuration_time_ms_))) {
    liters_.mark_unavailable();
    percent_.mark_unavailable();
    return;
  }
  require_new_sample_ = false;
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
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  root["capacity_liters"] = static_cast<double>(capacity_liters());
  root["calibrated"] = calibrated();
  root["capacity_centi_liters"] = capacity_centi_liters_;
  root["default_capacity"] = default_capacity_;
  root["revision"] = configuration_revision_;
  if (calibrated()) {
    auto points = root["raw_points"].to<JsonArray>();
    for (float point : calibration_.raw_points) {
      points.add(static_cast<double>(point));
    }
  }
  return true;
}

bool CalibratedTank::save() {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  JsonDocument expected;
  auto root = expected.to<JsonObject>();
  to_json(root);
  return save_modbus_config(get_config_path(), expected);
}

bool CalibratedTank::from_json(const JsonObject& root) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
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
  const double centi = std::round(static_cast<double>(candidate.capacity_liters) * 100);
  if (centi > 4294967294.0 ||
      (root["revision"].isNull() == false && !root["revision"].is<uint32_t>()) ||
      (root["default_capacity"].isNull() == false && !root["default_capacity"].is<bool>()) ||
      (root["capacity_centi_liters"].isNull() == false &&
       (!root["capacity_centi_liters"].is<uint32_t>() ||
        root["capacity_centi_liters"].as<uint32_t>() <= 8000 ||
        root["capacity_centi_liters"].as<uint32_t>() == UINT32_MAX))) {
    ESP_LOGE("Tank", "Invalid persisted configuration metadata");
    return false;
  }
  const auto capacity = root["capacity_centi_liters"].isNull()
      ? static_cast<uint32_t>(centi) : root["capacity_centi_liters"].as<uint32_t>();
  if (candidate.capacity_liters != capacity / 100.0f && centi != capacity) {
    ESP_LOGE("Tank", "Persisted nominal and curve capacity disagree");
    return false;
  }
  if (configuration_ready_) {
    if (!root["revision"].isNull() &&
        root["revision"].as<uint32_t>() != configuration_revision_) {
      ESP_LOGW("Tank", "Rejected concurrent configuration revision");
      return false;
    }
    return persist(candidate, capacity, false);
  }
  calibration_ = candidate;
  capacity_centi_liters_ = capacity;
  default_capacity_ = root["default_capacity"].isNull()
      ? false : root["default_capacity"].as<bool>();
  configuration_revision_ = root["revision"].isNull() ? 0 : root["revision"].as<uint32_t>();
  rebuild_curve();
  return true;
}

}  // namespace halmet
