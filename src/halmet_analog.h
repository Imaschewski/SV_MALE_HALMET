#ifndef HALMET_ANALOG_H_
#define HALMET_ANALOG_H_

#include <Adafruit_ADS1X15.h>
#include <functional>

#include "measurement.h"
#include "sensesp/sensors/sensor.h"
#include "sensesp_base_app.h"

namespace halmet {

// HALMET voltage divider scale factor
const float kVoltageDividerScale = 33.3 / 3.3;
using AnalogSampleCallback =
    std::function<void(const Measurement<float>&)>;

bool ReadCheckedADS1115(Adafruit_ADS1115* ads, TwoWire* wire,
                       int channel, int16_t& result);

sensesp::FloatProducer* ConnectTankSender(Adafruit_ADS1115* ads1115,
                                          int channel, const String& name,
                                          const String& sk_id, int sort_order,
                                          bool enable_signalk_output = true,
                                          AnalogSampleCallback raw_sample = {},
                                          TwoWire* wire = &Wire,
                                          bool initialized = true);

class ADS1115VoltageInput : public sensesp::FloatSensor {
 public:
  ADS1115VoltageInput(Adafruit_ADS1115* ads1115, int channel,
                      const String& config_path,
                      unsigned int read_interval = 500,
                      float calibration_factor = 1.0,
                      AnalogSampleCallback raw_sample = {},
                      TwoWire* wire = &Wire, bool initialized = true)
      : sensesp::FloatSensor(config_path),
        ads1115_{ads1115},
        channel_{channel},
        read_interval_{read_interval},
        calibration_factor_{calibration_factor},
        raw_sample_{raw_sample}, wire_{wire}, initialized_{initialized} {
    if (!config_path.isEmpty()) load();

    repeat_event_ = set_repeat_event(read_interval_);
  }

  void update();

  virtual bool to_json(JsonObject& root) override {
    root["calibration_factor"] = calibration_factor_;
    return true;
  };

  virtual bool from_json(const JsonObject& config) override {
    if (config["calibration_factor"].is<float>()) {
      calibration_factor_ = config["calibration_factor"];
      return true;
    }
    return false;
  }

 protected:
  reactesp::RepeatEvent* repeat_event_ = nullptr;

  reactesp::RepeatEvent* set_repeat_event(unsigned int read_interval) {
    if (repeat_event_ != nullptr) {
      repeat_event_->remove(sensesp::event_loop());
    }

    repeat_event_ = sensesp::event_loop()->onRepeat(
        read_interval, [this]() { this->update(); });
    return repeat_event_;
  }

 private:
  Adafruit_ADS1115* ads1115_;
  int channel_;
  unsigned int read_interval_;
  float calibration_factor_;
  AnalogSampleCallback raw_sample_;
  TwoWire* wire_;
  bool initialized_;
  Measurement<float> measurement_{2000};
};

inline const String ConfigSchema(const ADS1115VoltageInput& obj) {
  const char SCHEMA[] = R"###({
      "type": "object",
      "properties": {
          "calibration_factor": { "title": "Calibration factor", "type": "number", "description": "Multiplier to apply to the raw input value" }
      }
    })###";

  return SCHEMA;
}

inline const bool ConfigRequiresRestart(const ADS1115VoltageInput& obj) {
  return true;
}

}  // namespace halmet

#endif
