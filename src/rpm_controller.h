#ifndef HALMET_SRC_RPM_CONTROLLER_H_
#define HALMET_SRC_RPM_CONTROLLER_H_

#include "engine_rpm.h"
#include "sensesp/transforms/transform.h"

namespace halmet {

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

 private:
  static uint64_t now_ms();
  bool persist(const EngineRpm& candidate);
  void tick();

  EngineRpm state_;
  uint64_t last_checkpoint_ms_ = 0;
  bool dirty_ = false;
};

}  // namespace halmet

#endif
