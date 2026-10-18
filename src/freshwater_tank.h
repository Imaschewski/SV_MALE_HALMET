#ifndef HALMET_SRC_FRESHWATER_TANK_H_
#define HALMET_SRC_FRESHWATER_TANK_H_

#include "calibrated_tank.h"

namespace halmet {

using FreshwaterCalibration = TankCalibration;

class FreshwaterTank : public CalibratedTank {
 public:
  explicit FreshwaterTank(
      const String& config_path = "/Tanks/Freshwater/Calibration")
      : CalibratedTank(config_path) {}
  const Measurement<float>& freshwater_liters() const { return liters(); }
  const Measurement<float>& freshwater_percent() const { return percent(); }
};

}  // namespace halmet

#endif
