#include "rpm_controller.h"

#include <SPIFFS.h>

#include "esp_timer.h"
#include "sensesp_base_app.h"

namespace halmet {

uint64_t RpmController::now_ms() { return esp_timer_get_time() / 1000ULL; }

RpmController::RpmController(const String& config_path)
    : sensesp::FloatTransform(config_path) {
  load();
  last_checkpoint_ms_ = now_ms();
  sensesp::event_loop()->onRepeat(100, [this]() { tick(); });
}

void RpmController::set(const float& pulse_frequency_hz) {
  const auto now = now_ms();
  const auto old_hours = state_.total_hours();
  state_.update(pulse_frequency_hz * 60, now);
  dirty_ = dirty_ || old_hours != state_.total_hours();
  if (state_.calibrated().quality(now) == MeasurementQuality::INVALID) {
    ESP_LOGW("RPM", "Invalid frequency or calibrated RPM");
  }
  if (state_.calibrated().quality(now) == MeasurementQuality::VALID) {
    // Preserve the existing producer's revolutions/second units.
    emit(*state_.calibrated().value() / 60);
  }
}

bool RpmController::persist(const EngineRpm& candidate) {
  const auto previous = state_;
  state_ = candidate;
  if (!save()) {
    state_ = previous;
    ESP_LOGE("RPM", "Could not persist RPM settings and engine hours");
    return false;
  }
  dirty_ = false;
  last_checkpoint_ms_ = now_ms();
  return true;
}

bool RpmController::set_factor(float factor) {
  auto candidate = state_;
  if (!candidate.set_factor(factor, now_ms())) {
    ESP_LOGW("RPM", "Rejected invalid calibration factor");
    return false;
  }
  return persist(candidate);
}

bool RpmController::calibrate_reference(float reference_rpm) {
  auto candidate = state_;
  if (!candidate.calibrate_reference(reference_rpm, now_ms())) {
    ESP_LOGW("RPM", "Rejected reference calibration: invalid reference or raw RPM");
    return false;
  }
  return persist(candidate);
}

bool RpmController::set_total_hours(double hours) {
  auto candidate = state_;
  if (!candidate.set_total_hours(hours, now_ms())) {
    ESP_LOGW("RPM", "Rejected invalid engine hours");
    return false;
  }
  return persist(candidate);
}

bool RpmController::set_running_threshold(float rpm) {
  auto candidate = state_;
  if (!candidate.set_running_threshold(rpm, now_ms())) {
    ESP_LOGW("RPM", "Rejected invalid running threshold");
    return false;
  }
  return persist(candidate);
}

void RpmController::tick() {
  const auto now = now_ms();
  const auto old_hours = state_.total_hours();
  state_.advance(now);
  dirty_ = dirty_ || old_hours != state_.total_hours();
  if (dirty_ && now - last_checkpoint_ms_ >= EngineRpm::kCheckpointMs) {
    persist(state_);
  }
}

bool RpmController::to_json(JsonObject& root) {
  root["factor"] = state_.factor();
  root["total_hours"] = state_.total_hours();
  root["running_threshold_rpm"] = state_.running_threshold();
  return true;
}

bool RpmController::save() {
  // SensESP's filesystem save does not check the underlying write result.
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

bool RpmController::from_json(const JsonObject& root) {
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
  state_ = candidate;
  return true;
}

}  // namespace halmet
