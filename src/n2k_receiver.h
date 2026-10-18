#ifndef HALMET_SRC_N2K_RECEIVER_H_
#define HALMET_SRC_N2K_RECEIVER_H_

#include <N2kMessages.h>

#include "measurement.h"

namespace halmet {

class N2kReceiver {
 public:
  static constexpr uint64_t kNavigationTimeoutMs = 5000;
  static constexpr uint64_t kWindTimeoutMs = 5000;
  static constexpr uint64_t kEnvironmentTimeoutMs = 60000;
  static constexpr uint64_t kMotionTimeoutMs = 2000;
  static constexpr uint64_t kOffsetTimeoutMs = 60000;

  void receive(const tN2kMsg& msg, uint64_t now_ms);

  Measurement<double> latitude_degrees{kNavigationTimeoutMs};
  Measurement<double> longitude_degrees{kNavigationTimeoutMs};
  Measurement<uint16_t> utc_days_since_1970{kNavigationTimeoutMs};
  Measurement<double> utc_seconds_since_midnight{kNavigationTimeoutMs};
  Measurement<int16_t> utc_offset_minutes{kOffsetTimeoutMs};
  Measurement<double> wind_speed_mps{kWindTimeoutMs};
  Measurement<double> wind_degrees{kWindTimeoutMs};
  Measurement<tN2kWindReference> wind_reference{kWindTimeoutMs};
  Measurement<double> pressure_pa{kEnvironmentTimeoutMs};
  Measurement<double> outside_temperature_c{kEnvironmentTimeoutMs};
  Measurement<double> outside_humidity_percent{kEnvironmentTimeoutMs};
  Measurement<double> roll_degrees{kMotionTimeoutMs};
  Measurement<double> pitch_degrees{kMotionTimeoutMs};
  Measurement<double> yaw_degrees{kMotionTimeoutMs};
  Measurement<double> heave_m{kMotionTimeoutMs};

  bool position_valid(uint64_t now_ms) const;
  bool utc_valid(uint64_t now_ms) const;

 private:
  struct Source {
    std::optional<uint8_t> address;
    std::optional<uint32_t> channel;
    bool accepts(uint8_t source, uint32_t stream, bool valid);
    bool matches(uint8_t source) const;
  };

  void position(double latitude, double longitude, bool valid,
                uint8_t source, uint64_t now_ms);
  void utc(uint16_t days, double seconds, uint8_t source, uint64_t now_ms);
  void environment(Measurement<double>& output, Source& binding,
                   double value, bool valid, uint8_t source, uint32_t channel,
                   uint64_t now_ms);

  Source position_source_;
  Source utc_source_;
  Source offset_source_;
  Source wind_source_;
  Source pressure_source_;
  Source temperature_source_;
  Source humidity_source_;
  Source motion_source_;
  std::optional<bool> gnss_fix_;
};

}  // namespace halmet

#endif
