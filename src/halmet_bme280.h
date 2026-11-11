#ifndef HALMET_SRC_HALMET_BME280_H_
#define HALMET_SRC_HALMET_BME280_H_

#include <cmath>
#include <memory>

#include "measurement.h"

struct bme280_dev;
class TwoWire;

namespace halmet {

struct EnvironmentMeasurements {
  static constexpr uint64_t kTimeoutMs = 3000;
  Measurement<double> temperature_c{kTimeoutMs};
  Measurement<double> humidity_percent{kTimeoutMs};
  Measurement<double> pressure_pa{kTimeoutMs};

  void unavailable() {
    temperature_c.mark_unavailable();
    humidity_percent.mark_unavailable();
    pressure_pa.mark_unavailable();
  }

  bool update(double temperature, double humidity, double pressure, uint64_t now) {
    if (!std::isfinite(temperature) || temperature < -40 || temperature > 85 ||
        !std::isfinite(humidity) || humidity < 0 || humidity > 100 ||
        !std::isfinite(pressure) || pressure < 30000 || pressure > 110000) {
      unavailable();
      return false;
    }
    temperature_c.update(temperature, now);
    humidity_percent.update(humidity, now);
    pressure_pa.update(pressure, now);
    return true;
  }
};

class Bme280 {
 public:
  static constexpr uint8_t kAddress = 0x77;
  static constexpr uint32_t kIntervalMs = 1000;

  explicit Bme280(TwoWire* wire);
  ~Bme280();
  bool begin();
  void update();
  const EnvironmentMeasurements& measurements() const { return measurements_; }

 private:
  static int8_t read_register(uint8_t address, uint8_t* data, uint32_t size,
                              void* context);
  static int8_t write_register(uint8_t address, const uint8_t* data,
                               uint32_t size, void* context);
  static void wait(uint32_t microseconds, void* context);
  bool read_sample(double& temperature, double& humidity, double& pressure);
  TwoWire* wire_;
  std::unique_ptr<bme280_dev> sensor_;
  EnvironmentMeasurements measurements_;
  bool initialized_ = false;
  bool available_ = false;
  uint64_t last_attempt_ms_ = 0;
};

}  // namespace halmet

#endif
