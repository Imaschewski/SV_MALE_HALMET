#ifndef HALMET_SRC_N2K_TANK_SENDER_H_
#define HALMET_SRC_N2K_TANK_SENDER_H_

#include <algorithm>

#include <N2kMessages.h>

#include "calibrated_tank.h"

namespace halmet {

constexpr uint32_t kTankSendIntervalMs = 2500;

constexpr std::optional<float> tank_level_for_n2k(
    const Measurement<float>& percent, bool calibrated, uint64_t now_ms) {
  if (!calibrated || percent.quality(now_ms) != MeasurementQuality::VALID ||
      !percent.value() || !TankCalibration::finite(*percent.value())) {
    return std::nullopt;
  }
  return std::clamp(*percent.value(), 0.0f, 100.0f);
}

inline bool build_tank_fluid_level(tN2kMsg& msg,
                                  const Measurement<float>& percent,
                                  bool calibrated, bool freshwater,
                                  uint64_t now_ms) {
  const auto level = tank_level_for_n2k(percent, calibrated, now_ms);
  if (!level) {
    return false;
  }
  SetN2kFluidLevel(msg, freshwater ? 1 : 0,
                  freshwater ? N2kft_Water : N2kft_Fuel, *level, 150);
  return true;
}

}  // namespace halmet

#endif
