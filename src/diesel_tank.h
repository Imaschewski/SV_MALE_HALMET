#ifndef HALMET_SRC_DIESEL_TANK_H_
#define HALMET_SRC_DIESEL_TANK_H_

#include "calibrated_tank.h"

namespace halmet {

class DieselTank : public CalibratedTank {
 public:
  explicit DieselTank(
      const String& config_path = "/Tanks/Diesel/Calibration")
      : CalibratedTank(config_path) {}

  const Measurement<float>& diesel_liters() const { return liters(); }
  const Measurement<float>& diesel_percent() const { return percent(); }
};

}  // namespace halmet

#endif
