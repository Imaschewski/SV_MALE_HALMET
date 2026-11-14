#ifndef HALMET_SRC_N2K_BME280_SENDER_H_
#define HALMET_SRC_N2K_BME280_SENDER_H_

#include <N2kMessages.h>

#include "halmet_bme280.h"

namespace halmet {

class Bme280N2kSender {
 public:
  static constexpr uint32_t kIntervalMs = 1000;
  static constexpr uint8_t kInstance = 0;
  static constexpr unsigned long kTransmitPGNs[] = {130316, 130313, 130314, 0};

  explicit Bme280N2kSender(const EnvironmentMeasurements& local) : local_(local) {}

  template <typename SendMessage>
  void send(uint64_t now_ms, SendMessage send_message) {
    if (!valid(local_.temperature_c, now_ms) ||
        !valid(local_.humidity_percent, now_ms) ||
        !valid(local_.pressure_pa, now_ms)) {
      return;
    }

    tN2kMsg msg;
    SetN2kTemperatureExt(msg, sid_, kInstance, N2kts_OutsideTemperature,
                        CToKelvin(*local_.temperature_c.value()));
    send_message(msg);
    SetN2kHumidity(msg, sid_, kInstance, N2khs_OutsideHumidity,
                   *local_.humidity_percent.value());
    send_message(msg);
    SetN2kPressure(msg, sid_, kInstance, N2kps_Atmospheric,
                   *local_.pressure_pa.value());
    send_message(msg);
    sid_ = sid_ == 252 ? 0 : sid_ + 1;
  }

 private:
  static bool valid(const Measurement<double>& measurement, uint64_t now_ms) {
    return measurement.quality(now_ms) == MeasurementQuality::VALID &&
           measurement.value() && std::isfinite(*measurement.value());
  }

  const EnvironmentMeasurements& local_;
  uint8_t sid_ = 0;
};

}  // namespace halmet

#endif
