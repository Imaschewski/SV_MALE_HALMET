#include "halmet_analog.h"

#include <cmath>
#include "esp_timer.h"
#include "halmet_const.h"
#include "sensesp/sensors/sensor.h"
#include "sensesp/signalk/signalk_output.h"
#include "sensesp/system/valueproducer.h"
#include "sensesp/transforms/curveinterpolator.h"
#include "sensesp/transforms/linear.h"
#include "sensesp/ui/config_item.h"

namespace halmet {

namespace {
bool read_register(TwoWire* wire, uint8_t reg, uint16_t& value) {
  wire->beginTransmission(sensesp::kADS1115Address);
  wire->write(reg);
  if (wire->endTransmission(false) != 0 ||
      wire->requestFrom(static_cast<uint8_t>(sensesp::kADS1115Address),
                        static_cast<uint8_t>(2)) != 2 ||
      wire->available() != 2) return false;
  value = (uint16_t{static_cast<uint8_t>(wire->read())} << 8) |
          static_cast<uint8_t>(wire->read());
  return true;
}
bool write_register(TwoWire* wire, uint8_t reg, uint16_t value) {
  wire->beginTransmission(sensesp::kADS1115Address);
  wire->write(reg);
  wire->write(static_cast<uint8_t>(value >> 8));
  wire->write(static_cast<uint8_t>(value));
  return wire->endTransmission() == 0;
}
}  // namespace

bool ReadCheckedADS1115(Adafruit_ADS1115* ads, TwoWire* wire,
                       int channel, int16_t& result) {
  if (!ads || !wire || channel < 0 || channel > 3) return false;
  const auto old_timeout = wire->getTimeOut();
  wire->setTimeOut(10);
  const auto restore = [wire, old_timeout](bool ok) {
    wire->setTimeOut(old_timeout);
    return ok;
  };
  ads->startADCReading(MUX_BY_CHANNEL[channel], false);
  uint16_t config;
  const uint16_t expected = MUX_BY_CHANNEL[channel] | ads->getGain() |
      ads->getDataRate() | ADS1X15_REG_CONFIG_MODE_SINGLE;
  const uint16_t mask = ADS1X15_REG_CONFIG_MUX_MASK |
      ADS1X15_REG_CONFIG_PGA_MASK | ADS1X15_REG_CONFIG_RATE_MASK |
      ADS1X15_REG_CONFIG_MODE_MASK;
  if (!read_register(wire, ADS1X15_REG_POINTER_CONFIG, config) ||
      (config & mask) != expected) return restore(false);
  const uint64_t initial_started = esp_timer_get_time() / 1000ULL;
  while (!(config & ADS1X15_REG_CONFIG_OS_MASK)) {
    if (esp_timer_get_time() / 1000ULL - initial_started >= 200)
      return restore(false);
    delay(1);
    if (!read_register(wire, ADS1X15_REG_POINTER_CONFIG, config) ||
        (config & mask) != expected) return restore(false);
  }
  // The driver's writes return void. An acknowledged re-trigger and a full
  // conversion interval prevent accepting a previous conversion (including 0).
  if (!write_register(wire, ADS1X15_REG_POINTER_CONFIG,
                      config | ADS1X15_REG_CONFIG_OS_SINGLE)) return restore(false);
  constexpr uint16_t rates[] = {8, 16, 32, 64, 128, 250, 475, 860};
  const uint64_t started = esp_timer_get_time() / 1000ULL;
  const uint64_t minimum_ms = (1000 + rates[(ads->getDataRate() >> 5) & 7] - 1) /
      rates[(ads->getDataRate() >> 5) & 7];
  while (esp_timer_get_time() / 1000ULL - started < 200) {
    if (!read_register(wire, ADS1X15_REG_POINTER_CONFIG, config) ||
        (config & mask) != expected) return restore(false);
    if ((config & ADS1X15_REG_CONFIG_OS_MASK) &&
        esp_timer_get_time() / 1000ULL - started >= minimum_ms) {
      uint16_t bits;
      if (!read_register(wire, ADS1X15_REG_POINTER_CONVERT, bits))
        return restore(false);
      result = static_cast<int16_t>(bits);
      return restore(result >= 0 && result < INT16_MAX);
    }
    delay(1);
  }
  return restore(false);
}

void ADS1115VoltageInput::update() {
  int16_t adc_output;
  if (!initialized_) {
    measurement_.mark_unavailable();
  } else if (!ReadCheckedADS1115(ads1115_, wire_, channel_, adc_output)) {
    measurement_.mark_invalid();
    ESP_LOGW("Analog", "ADS1115 channel %d read/conversion failed", channel_);
  } else {
    const float volts = kVoltageDividerScale * ads1115_->computeVolts(adc_output);
    if (std::isfinite(volts) && std::isfinite(calibration_factor_ * volts)) {
      measurement_.update(volts, esp_timer_get_time() / 1000ULL);
    } else {
      measurement_.mark_invalid();
    }
  }
  if (raw_sample_) raw_sample_(measurement_);
  if (measurement_.quality(esp_timer_get_time() / 1000ULL) ==
      MeasurementQuality::VALID)
    emit(calibration_factor_ * *measurement_.value());
}

// HALMET constant measurement current (A)
const float kMeasurementCurrent = 0.01;

// Default fuel tank size, in m3
const float kTankDefaultSize = 120. / 1000;

sensesp::FloatProducer* ConnectTankSender(Adafruit_ADS1115* ads1115,
                                          int channel, const String& name,
                                          const String& sk_id, int sort_order,
                                          bool enable_signalk_output,
                                          AnalogSampleCallback raw_sample,
                                          TwoWire* wire, bool initialized) {
  const uint ads_read_delay = 500;  // ms

  // Configure the sender resistance sensor

  auto sender_resistance = new ADS1115VoltageInput(
      ads1115, channel, "", ads_read_delay, 1.0f / kMeasurementCurrent,
      [raw_sample](const Measurement<float>& volts) {
        if (!raw_sample) return;
        auto ohms = volts;
        if (volts.value())
          ohms.update(*volts.value() / kMeasurementCurrent,
                      *volts.last_valid_update_ms());
        if (volts.quality(esp_timer_get_time() / 1000ULL) ==
            MeasurementQuality::INVALID) ohms.mark_invalid();
        if (volts.quality(esp_timer_get_time() / 1000ULL) ==
            MeasurementQuality::UNAVAILABLE) ohms.mark_unavailable();
        raw_sample(ohms);
      }, wire, initialized);

  if (enable_signalk_output) {
    char resistance_sk_config_path[80];
    snprintf(resistance_sk_config_path, sizeof(resistance_sk_config_path),
             "/Tanks/%s/Resistance/SK Path", name.c_str());
    char resistance_title[80];
    snprintf(resistance_title, sizeof(resistance_title),
             "%s Tank Sender Resistance SK Path", name.c_str());
    char resistance_description[80];
    snprintf(resistance_description, sizeof(resistance_description),
             "Signal K path for the sender resistance of the %s tank",
             name.c_str());
    char resistance_sk_path[80];
    snprintf(resistance_sk_path, sizeof(resistance_sk_path),
             "tanks.%s.senderResistance", sk_id.c_str());
    char resistance_meta_display_name[80];
    snprintf(resistance_meta_display_name, sizeof(resistance_meta_display_name),
             "Resistance %s", name.c_str());
    char resistance_meta_description[80];
    snprintf(resistance_meta_description, sizeof(resistance_meta_description),
             "Measured tank %s sender resistance", name.c_str());

    auto sender_resistance_sk_output = new sensesp::SKOutputFloat(
        resistance_sk_path, resistance_sk_config_path,
        new sensesp::SKMetadata("ohm", resistance_meta_display_name,
                                resistance_meta_description));

    ConfigItem(sender_resistance_sk_output)
        ->set_title(resistance_title)
        ->set_description(resistance_description)
        ->set_sort_order(sort_order);

    sender_resistance->connect_to(sender_resistance_sk_output);
  }

  // Configure the piecewise linear interpolator for the tank level (ratio)

  char curve_config_path[80];
  snprintf(curve_config_path, sizeof(curve_config_path),
           "/Tanks/%s/Level Curve", name.c_str());
  char curve_title[80];
  snprintf(curve_title, sizeof(curve_title), "%s Tank Level Curve",
           name.c_str());
  char curve_description[80];
  snprintf(curve_description, sizeof(curve_description),
           "Piecewise linear curve for the %s tank level", name.c_str());

  auto tank_level = (new sensesp::CurveInterpolator(nullptr, curve_config_path))
                        ->set_input_title("Sender Resistance (ohms)")
                        ->set_output_title("Fuel Level (ratio)");

  ConfigItem(tank_level)
      ->set_title(curve_title)
      ->set_description(curve_description)
      ->set_sort_order(sort_order + 1);

  if (tank_level->get_samples().empty()) {
    // If there's no prior configuration, provide a default curve
    tank_level->clear_samples();
    tank_level->add_sample(sensesp::CurveInterpolator::Sample(0, 0));
    tank_level->add_sample(sensesp::CurveInterpolator::Sample(180., 1));
    tank_level->add_sample(sensesp::CurveInterpolator::Sample(1000., 1));
  }

  sender_resistance->connect_to(tank_level);

  if (enable_signalk_output) {
    char level_config_path[80];
    snprintf(level_config_path, sizeof(level_config_path),
             "/Tanks/%s/Current Level SK Path", name.c_str());
    char level_title[80];
    snprintf(level_title, sizeof(level_title), "%s Tank Level SK Path",
             name.c_str());
    char level_description[80];
    snprintf(level_description, sizeof(level_description),
             "Signal K path for the %s tank level", name.c_str());
    char level_sk_path[80];
    snprintf(level_sk_path, sizeof(level_sk_path), "tanks.%s.currentLevel",
             sk_id.c_str());
    char level_meta_display_name[80];
    snprintf(level_meta_display_name, sizeof(level_meta_display_name),
             "Tank %s level", name.c_str());
    char level_meta_description[80];
    snprintf(level_meta_description, sizeof(level_meta_description),
             "Tank %s level", name.c_str());

    auto tank_level_sk_output = new sensesp::SKOutputFloat(
        level_sk_path, level_config_path,
        new sensesp::SKMetadata("ratio", level_meta_display_name,
                                level_meta_description));

    ConfigItem(tank_level_sk_output)
        ->set_title(level_title)
        ->set_description(level_description)
        ->set_sort_order(sort_order + 2);

    tank_level->connect_to(tank_level_sk_output);
  }

  // Configure the linear transform for the tank volume

  char volume_config_path[80];
  snprintf(volume_config_path, sizeof(volume_config_path),
           "/Tanks/%s/Total Volume", name.c_str());
  char volume_title[80];
  snprintf(volume_title, sizeof(volume_title), "%s Tank Total Volume",
           name.c_str());
  char volume_description[80];
  snprintf(volume_description, sizeof(volume_description),
           "Calculated total volume of the %s tank", name.c_str());
  auto tank_volume =
      new sensesp::Linear(kTankDefaultSize, 0, volume_config_path);

  ConfigItem(tank_volume)
      ->set_title(volume_title)
      ->set_description(volume_description)
      ->set_sort_order(sort_order + 3);

  tank_level->connect_to(tank_volume);

  if (enable_signalk_output) {
    char volume_sk_config_path[80];
    snprintf(volume_sk_config_path, sizeof(volume_sk_config_path),
             "/Tanks/%s/Current Volume SK Path", name.c_str());
    char volume_title[80];
    snprintf(volume_title, sizeof(volume_title), "%s Tank Volume SK Path",
             name.c_str());
    char volume_description[80];
    snprintf(volume_description, sizeof(volume_description),
             "Signal K path for the %s tank volume", name.c_str());
    char volume_sk_path[80];
    snprintf(volume_sk_path, sizeof(volume_sk_path), "tanks.%s.currentVolume",
             sk_id.c_str());
    char volume_meta_display_name[80];
    snprintf(volume_meta_display_name, sizeof(volume_meta_display_name),
             "Tank %s volume", name.c_str());
    char volume_meta_description[80];
    snprintf(volume_meta_description, sizeof(volume_meta_description),
             "Calculated tank %s remaining volume", name.c_str());

    auto tank_volume_sk_output = new sensesp::SKOutputFloat(
        volume_sk_path, volume_sk_config_path,
        new sensesp::SKMetadata("m3", volume_meta_display_name,
                                volume_meta_description));

    ConfigItem(tank_volume_sk_output)
        ->set_title(volume_title)
        ->set_description(volume_description)
        ->set_sort_order(sort_order + 4);

    tank_volume->connect_to(tank_volume_sk_output);
  }

  return tank_level;
}

}  // namespace halmet
