#ifndef HALMET_SRC_MEASUREMENT_H_
#define HALMET_SRC_MEASUREMENT_H_

#include <cstdint>
#include <optional>

namespace halmet {

enum class MeasurementQuality { VALID, INVALID, UNAVAILABLE, STALE };

template <typename T>
class Measurement {
 public:
  explicit constexpr Measurement(uint64_t stale_after_ms)
      : stale_after_ms_{stale_after_ms} {}

  // Timestamps use one monotonic millisecond clock, e.g. esp_timer_get_time()/1000.
  constexpr void update(const T& value, uint64_t now_ms) {
    value_ = value;
    last_valid_update_ms_ = now_ms;
    has_valid_update_ = true;
    quality_ = MeasurementQuality::VALID;
  }

  constexpr void mark_invalid() { quality_ = MeasurementQuality::INVALID; }

  constexpr void mark_unavailable() {
    quality_ = MeasurementQuality::UNAVAILABLE;
  }

  constexpr MeasurementQuality quality(uint64_t now_ms) const {
    if (quality_ == MeasurementQuality::VALID &&
        now_ms - last_valid_update_ms_ >= stale_after_ms_) {
      return MeasurementQuality::STALE;
    }
    return quality_;
  }

  // Retains the last valid value; callers must also check quality().
  constexpr const T* value() const {
    return has_valid_update_ ? &value_ : nullptr;
  }

  constexpr std::optional<uint64_t> last_valid_update_ms() const {
    return has_valid_update_ ? std::optional<uint64_t>{last_valid_update_ms_}
                             : std::nullopt;
  }

  constexpr std::optional<uint64_t> age_ms(uint64_t now_ms) const {
    return has_valid_update_
               ? std::optional<uint64_t>{now_ms - last_valid_update_ms_}
               : std::nullopt;
  }

 private:
  T value_{};
  MeasurementQuality quality_ = MeasurementQuality::UNAVAILABLE;
  uint64_t stale_after_ms_;
  uint64_t last_valid_update_ms_ = 0;
  bool has_valid_update_ = false;
};

}  // namespace halmet

#endif  // HALMET_SRC_MEASUREMENT_H_
