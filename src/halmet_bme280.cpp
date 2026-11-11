#include "halmet_bme280.h"

#include <Arduino.h>
#include <Wire.h>
#include <bme280.h>
#include "esp_log.h"
#include "esp_timer.h"

namespace halmet {

Bme280::Bme280(TwoWire* wire)
    : wire_(wire), sensor_(std::make_unique<bme280_dev>()) {
  sensor_->intf = BME280_I2C_INTF;
  sensor_->intf_ptr = this;
  sensor_->read = read_register;
  sensor_->write = write_register;
  sensor_->delay_us = wait;
}
Bme280::~Bme280() = default;

int8_t Bme280::read_register(uint8_t address, uint8_t* data, uint32_t size,
                             void* context) {
  auto* wire = static_cast<Bme280*>(context)->wire_;
  if (size == 0 || size > UINT8_MAX) return BME280_E_INVALID_LEN;
  wire->beginTransmission(kAddress);
  const bool written = wire->write(address) == 1;
  const auto status = wire->endTransmission(false);
  if (!written || status != 0 ||
      wire->requestFrom(kAddress, static_cast<uint8_t>(size)) != size ||
      wire->available() != static_cast<int>(size)) return BME280_E_COMM_FAIL;
  for (uint32_t i = 0; i < size; ++i)
    data[i] = static_cast<uint8_t>(wire->read());
  return BME280_OK;
}

int8_t Bme280::write_register(uint8_t address, const uint8_t* data,
                              uint32_t size, void* context) {
  auto* wire = static_cast<Bme280*>(context)->wire_;
  wire->beginTransmission(kAddress);
  const bool written = wire->write(address) == 1 && wire->write(data, size) == size;
  const auto status = wire->endTransmission();
  return written && status == 0 ? BME280_OK : BME280_E_COMM_FAIL;
}

void Bme280::wait(uint32_t microseconds, void*) {
  delay((microseconds + 999) / 1000);
}

bool Bme280::begin() {
  last_attempt_ms_ = esp_timer_get_time() / 1000ULL;
  const bme280_settings settings{BME280_OVERSAMPLING_1X, BME280_OVERSAMPLING_1X,
                                 BME280_OVERSAMPLING_1X, BME280_FILTER_COEFF_OFF, 0};
  initialized_ = bme280_init(sensor_.get()) == BME280_OK &&
      sensor_->calib_data.dig_t1 != 0 && sensor_->calib_data.dig_t1 != UINT16_MAX &&
      sensor_->calib_data.dig_p1 != 0 && sensor_->calib_data.dig_p1 != UINT16_MAX &&
      bme280_set_sensor_settings(BME280_SEL_ALL_SETTINGS, &settings,
                                 sensor_.get()) == BME280_OK;
  return initialized_;
}

bool Bme280::read_sample(double& temperature, double& humidity, double& pressure) {
  uint8_t id;
  if (bme280_get_regs(BME280_REG_CHIP_ID, &id, 1, sensor_.get()) != BME280_OK ||
      id != BME280_CHIP_ID ||
      bme280_set_sensor_mode(BME280_POWERMODE_FORCED, sensor_.get()) != BME280_OK)
    return false;
  const uint64_t started = esp_timer_get_time() / 1000ULL;
  // With 1x oversampling on all channels, a conversion takes at most 9.3 ms.
  delay(10);
  uint8_t status;
  do {
    if (bme280_get_regs(BME280_REG_STATUS, &status, 1, sensor_.get()) != BME280_OK)
      return false;
    if (!(status & 0x09)) break;
    if (esp_timer_get_time() / 1000ULL - started >= 100) return false;
    delay(1);
  } while (true);

  uint8_t control[3];
  if (bme280_get_regs(BME280_REG_CTRL_HUM, control, sizeof(control),
                      sensor_.get()) != BME280_OK ||
      control[0] != BME280_OVERSAMPLING_1X || control[2] != 0x24)
    return false;
  bme280_data data{};
  if (bme280_get_sensor_data(BME280_ALL, &data, sensor_.get()) != BME280_OK)
    return false;
  temperature = data.temperature;
  humidity = data.humidity;
  pressure = data.pressure;
  return true;
}

void Bme280::update() {
  const uint64_t now = esp_timer_get_time() / 1000ULL;
  if (!initialized_ && now - last_attempt_ms_ >= 5000) begin();
  double temperature, humidity, pressure;
  const bool ok = initialized_ && read_sample(temperature, humidity, pressure) &&
      measurements_.update(temperature, humidity, pressure,
                            esp_timer_get_time() / 1000ULL);
  if (!ok) {
    measurements_.unavailable();
    if (available_ || initialized_)
      ESP_LOGW("BME280", "Read/conversion failed at 0x77; local data unavailable");
    if (initialized_) last_attempt_ms_ = esp_timer_get_time() / 1000ULL;
    initialized_ = false;
  }
  available_ = ok;
}

}  // namespace halmet
