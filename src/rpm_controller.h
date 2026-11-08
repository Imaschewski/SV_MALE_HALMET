#ifndef HALMET_SRC_RPM_CONTROLLER_H_
#define HALMET_SRC_RPM_CONTROLLER_H_

#include "engine_rpm.h"
#include <mutex>
#include "sensesp/transforms/transform.h"

namespace halmet {

struct RpmSnapshot {
  EngineRpm engine;
  bool configuration_ready;
  uint32_t revision;
  uint64_t configuration_ms;
  uint64_t hours_ms;
};

class RpmController : public sensesp::FloatTransform {
 public:
  explicit RpmController(const String& config_path);
  void set(const float& pulse_frequency_hz) override;
  bool set_factor(float factor);
  bool calibrate_reference(float reference_rpm);
  bool set_total_hours(double hours);
  bool set_running_threshold(float rpm);
  const EngineRpm& state() const { return state_; }
  bool to_json(JsonObject& root) override;
  bool from_json(const JsonObject& root) override;
  bool save() override;
  bool configuration_ready() const { return configuration_ready_; }
  uint32_t configuration_revision() const { return configuration_revision_; }
  uint64_t configuration_time_ms() const { return configuration_time_ms_; }
  uint64_t hours_time_ms() const { return hours_time_ms_; }
  RpmSnapshot snapshot() const {
    const std::lock_guard<std::recursive_mutex> lock(mutex_);
    return {state_, configuration_ready_, configuration_revision_,
            configuration_time_ms_, hours_time_ms_};
  }

 private:
  static uint64_t now_ms();
  bool persist(const EngineRpm& candidate, bool administrative = true);
  void tick();

  EngineRpm state_;
  uint64_t last_checkpoint_ms_ = 0;
  bool dirty_ = false;
  bool configuration_ready_ = false;
  uint32_t configuration_revision_ = 0;
  uint64_t configuration_time_ms_ = 0;
  uint64_t hours_time_ms_ = 0;
  mutable std::recursive_mutex mutex_;
};

}  // namespace halmet

#endif
