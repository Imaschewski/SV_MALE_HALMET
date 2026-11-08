#include "rpm_controller.h"

#include <SPIFFS.h>

#include "esp_timer.h"
#include "modbus_config_store.h"
#include "sensesp_base_app.h"

namespace halmet {

uint64_t RpmController::now_ms() { return esp_timer_get_time() / 1000ULL; }

RpmController::RpmController(const String& config_path)
    : sensesp::FloatTransform(config_path) {
  JsonDocument document;
  const auto stored = load_modbus_config(config_path, document);
  if (stored == ConfigLoad::Loaded) {
    const auto root = document.as<JsonObject>();
    configuration_ready_ = from_json(root);
  } else if (stored == ConfigLoad::Missing && SPIFFS.totalBytes() > 0) {
    String filename;
    configuration_ready_ = find_config_file(config_path, filename) ? load() : save();
  }
  configuration_time_ms_ = now_ms();
  hours_time_ms_ = configuration_time_ms_;
  if (!configuration_ready_) ESP_LOGE("RPM", "Configuration load/init failed");
  last_checkpoint_ms_ = now_ms();
  sensesp::event_loop()->onRepeat(100, [this]() { tick(); });
}

void RpmController::set(const float& pulse_frequency_hz) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  const auto now = now_ms();
  const auto old_hours = state_.total_hours();
  state_.update(pulse_frequency_hz * 60, now);
  dirty_ = dirty_ || old_hours != state_.total_hours();
  if (state_.calibrated().quality(now) == MeasurementQuality::INVALID) {
    ESP_LOGW("RPM", "Invalid frequency or calibrated RPM");
  }
  if (configuration_ready_ &&
      state_.calibrated().quality(now) == MeasurementQuality::VALID) {
    // Preserve the existing producer's revolutions/second units.
    emit(*state_.calibrated().value() / 60);
  }
}

bool RpmController::persist(const EngineRpm& candidate, bool administrative) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!configuration_ready_ ||
      (administrative && configuration_revision_ == UINT32_MAX)) {
    ESP_LOGE("RPM", "Configuration not initialized or revision exhausted");
    return false;
  }
  const auto previous = state_;
  state_ = candidate;
  if (administrative) ++configuration_revision_;
  if (!save()) {
    state_ = previous;
    if (administrative) --configuration_revision_;
    ESP_LOGE("RPM", "Could not persist RPM settings and engine hours");
    return false;
  }
  dirty_ = false;
  last_checkpoint_ms_ = now_ms();
  if (administrative) configuration_time_ms_ = last_checkpoint_ms_;
  hours_time_ms_ = last_checkpoint_ms_;
  return true;
}

bool RpmController::set_factor(float factor) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  auto candidate = state_;
  if (!candidate.set_factor(factor, now_ms())) {
    ESP_LOGW("RPM", "Rejected invalid calibration factor");
    return false;
  }
  return persist(candidate);
}

bool RpmController::calibrate_reference(float reference_rpm) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  auto candidate = state_;
  if (!candidate.calibrate_reference(reference_rpm, now_ms())) {
    ESP_LOGW("RPM", "Rejected reference calibration: invalid reference or raw RPM");
    return false;
  }
  return persist(candidate);
}

bool RpmController::set_total_hours(double hours) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  auto candidate = state_;
  if (!candidate.set_total_hours(hours, now_ms())) {
    ESP_LOGW("RPM", "Rejected invalid engine hours");
    return false;
  }
  return persist(candidate);
}

bool RpmController::set_running_threshold(float rpm) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  auto candidate = state_;
  if (!candidate.set_running_threshold(rpm, now_ms())) {
    ESP_LOGW("RPM", "Rejected invalid running threshold");
    return false;
  }
  return persist(candidate);
}

void RpmController::tick() {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  const auto now = now_ms();
  const auto old_hours = state_.total_hours();
  state_.advance(now);
  dirty_ = dirty_ || old_hours != state_.total_hours();
  if (configuration_ready_) hours_time_ms_ = now;
  if (dirty_ && now - last_checkpoint_ms_ >= EngineRpm::kCheckpointMs) {
    persist(state_, false);
  }
}

bool RpmController::to_json(JsonObject& root) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  root["factor"] = state_.factor();
  root["total_hours"] = state_.total_hours();
  root["running_threshold_rpm"] = state_.running_threshold();
  root["revision"] = configuration_revision_;
  return true;
}

bool RpmController::save() {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  JsonDocument expected;
  auto root = expected.to<JsonObject>();
  to_json(root);
  return save_modbus_config(get_config_path(), expected);
}

bool RpmController::from_json(const JsonObject& root) {
  const std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!root["factor"].is<float>() || !root["total_hours"].is<double>() ||
      !root["running_threshold_rpm"].is<float>()) {
    ESP_LOGE("RPM", "Invalid persisted RPM settings");
    return false;
  }
  auto candidate = state_;
  const auto now = now_ms();
  if (!candidate.set_factor(root["factor"].as<float>(), now) ||
      !candidate.set_total_hours(root["total_hours"].as<double>(), now) ||
      !candidate.set_running_threshold(
          root["running_threshold_rpm"].as<float>(), now)) {
    ESP_LOGE("RPM", "Invalid persisted RPM settings values");
    return false;
  }
  if (!root["revision"].isNull() && !root["revision"].is<uint32_t>()) {
    ESP_LOGE("RPM", "Invalid persisted configuration revision");
    return false;
  }
  if (configuration_ready_) {
    if (!root["revision"].isNull() &&
        root["revision"].as<uint32_t>() != configuration_revision_) {
      ESP_LOGW("RPM", "Rejected concurrent configuration revision");
      return false;
    }
    return persist(candidate);
  }
  state_ = candidate;
  configuration_revision_ = root["revision"].isNull() ? 0 : root["revision"].as<uint32_t>();
  return true;
}

}  // namespace halmet
