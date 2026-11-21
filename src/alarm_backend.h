#ifndef HALMET_SRC_ALARM_BACKEND_H_
#define HALMET_SRC_ALARM_BACKEND_H_

#include <algorithm>
#include <array>
#include <functional>
#include <mutex>
#include <utility>

#include "display_modbus_state.h"

namespace halmet {
namespace modbus {

enum class AlarmInput { Fire, Oil, Exhaust, EngineTemperature, Bilge };

class AlarmBackend {
 public:
  static constexpr uint64_t kMotorDelayMs = 5000;

  explicit AlarmBackend(std::function<void(bool)> horn_output = {},
                        std::function<void(bool)> ack_light_output = {})
      : horn_output_(std::move(horn_output)),
        ack_light_output_(std::move(ack_light_output)) {
    snapshot_.present = true;
    snapshot_.ack_supported = true;
    if (ack_light_output_) ack_light_output_(snapshot_.horn);
  }

  void input(AlarmInput input, bool active, uint64_t now_ms) {
    const std::lock_guard<std::mutex> lock(mutex_);
    auto& source = inputs_[static_cast<size_t>(input)];
    source.active = active;
    source.available = true;
    source.last_ms = now_ms;
    refresh();
  }

  void unavailable(AlarmInput input) {
    const std::lock_guard<std::mutex> lock(mutex_);
    inputs_[static_cast<size_t>(input)].available = false;
    refresh();
  }

  void motor(bool running, uint64_t now_ms) {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (running) {
      stopped_since_.reset();
      if (!motor_enabled_) {
        if (!running_since_) running_since_ = now_ms;
        if (now_ms - *running_since_ >= kMotorDelayMs) motor_enabled_ = true;
      }
    } else {
      running_since_.reset();
      if (motor_enabled_) {
        if (!stopped_since_) stopped_since_ = now_ms;
        if (now_ms - *stopped_since_ >= kMotorDelayMs) motor_enabled_ = false;
      }
    }
    refresh();
  }

  AlarmSnapshot snapshot(uint64_t now_ms) const {
    const std::lock_guard<std::mutex> lock(mutex_);
    auto result = snapshot_;
    result.age = source_age(now_ms, last_valid_ms_);
    return result;
  }

  Outcome acknowledge(uint32_t mask, uint16_t generation, uint64_t) {
    const std::lock_guard<std::mutex> lock(mutex_);
    return acknowledge_locked(mask, generation);
  }

  Outcome button(bool high, uint64_t) {
    const std::lock_guard<std::mutex> lock(mutex_);
    const bool rising = button_seen_ && !button_high_ && high;
    button_seen_ = true;
    button_high_ = high;
    if (!rising) return {CommandResult::Idle};
    if (snapshot_.quality != Quality::Valid)
      return {CommandResult::DataUnavailable, 2};
    const auto mask = snapshot_.active & snapshot_.quittable &
                      ~snapshot_.acknowledged;
    return mask ? acknowledge_locked(mask, snapshot_.generation)
                : Outcome{CommandResult::NotActive};
  }

 private:
  struct Input {
    bool active = false;
    bool available = false;
    std::optional<uint64_t> last_ms;
  };

  void refresh() {
    auto next = snapshot_;
    uint32_t active = 0;
    bool available = true;
    uint64_t oldest = UINT64_MAX;
    for (size_t i = 0; i < inputs_.size(); ++i) {
      const auto& source = inputs_[i];
      available = available && source.available && source.last_ms.has_value();
      if (source.last_ms) oldest = std::min(oldest, *source.last_ms);
      const bool enabled = i == static_cast<size_t>(AlarmInput::Fire) ||
                           i == static_cast<size_t>(AlarmInput::Bilge) ||
                           motor_enabled_;
      if (source.available && source.active && enabled) active |= 1u << i;
    }
    next.quality = available ? Quality::Valid : Quality::Unavailable;
    if (available) {
      next.active = active;
      next.acknowledged &= active;
      last_valid_ms_ = oldest;
    } else {
      // Unknown sources cannot clear previously known active alarms.
      next.active |= active;
    }
    next.quittable = next.active;
    next.horn = (next.active & ~next.acknowledged) != 0;
    commit(next);
  }

  void commit(AlarmSnapshot next) {
    if (next.active != snapshot_.active ||
        next.acknowledged != snapshot_.acknowledged ||
        next.quittable != snapshot_.quittable ||
        next.horn != snapshot_.horn || next.quality != snapshot_.quality) {
      ++next.generation;
    }
    if (next.horn != snapshot_.horn && horn_output_) horn_output_(next.horn);
    if (next.horn != snapshot_.horn && ack_light_output_)
      ack_light_output_(next.horn);
    snapshot_ = next;
  }

  Outcome acknowledge_locked(uint32_t mask, uint16_t generation) {
    if (!mask || (mask & ~kSupportedAlarms))
      return {CommandResult::InvalidArgument, 1};
    if (snapshot_.quality != Quality::Valid)
      return {CommandResult::DataUnavailable, 2};
    if (generation != snapshot_.generation) return {CommandResult::Conflict, 5};
    if (!(mask & snapshot_.active)) return {CommandResult::NotActive};
    const auto eligible = mask & snapshot_.active & snapshot_.quittable &
                          ~snapshot_.acknowledged;
    if (!eligible && (mask & ~snapshot_.acknowledged))
      return {CommandResult::Rejected};
    auto next = snapshot_;
    next.acknowledged |= eligible;
    next.horn = (next.active & ~next.acknowledged) != 0;
    commit(next);
    return {CommandResult::Ok, 0, eligible};
  }

  mutable std::mutex mutex_;
  std::array<Input, 5> inputs_{};
  AlarmSnapshot snapshot_;
  std::optional<uint64_t> last_valid_ms_;
  std::optional<uint64_t> running_since_;
  std::optional<uint64_t> stopped_since_;
  bool motor_enabled_ = false;
  bool button_seen_ = false;
  bool button_high_ = false;
  std::function<void(bool)> horn_output_;
  std::function<void(bool)> ack_light_output_;
};

}  // namespace modbus
}  // namespace halmet

#endif
