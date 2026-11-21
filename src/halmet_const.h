#ifndef HALMET_CONST_H_
#define HALMET_CONST_H_

#include <Arduino.h>

namespace sensesp {

// I2C pins on HALMET.
const int kSDAPin = 21;
const int kSCLPin = 22;

// ADS1115 I2C address
const int kADS1115Address = 0x4b;

// CAN bus (NMEA 2000) pins on HALMET
const gpio_num_t kCANRxPin = GPIO_NUM_18;
const gpio_num_t kCANTxPin = GPIO_NUM_19;

// HALMET digital input pins
const int kDigitalInputPin1 = GPIO_NUM_23;
const int kDigitalInputPin2 = GPIO_NUM_25;
const int kDigitalInputPin3 = GPIO_NUM_27;
const int kDigitalInputPin4 = GPIO_NUM_26;
const int kFireAlarmPin = GPIO_NUM_34;
const int kBilgeAlarmPin = GPIO_NUM_35;
const int kAlarmAckPin = GPIO_NUM_39;
const int kAlarmHornPin = GPIO_NUM_14;
const int kAlarmAckLightPin = GPIO_NUM_13;

// Isolated Waveshare TTL TO RS485 (C), automatic direction; no RTS/DE pin.
const gpio_num_t kDisplayTxPin = GPIO_NUM_17;
const gpio_num_t kDisplayRxPin = GPIO_NUM_16;
const uint8_t kDisplayModbusAddress = 1;
const uint32_t kDisplayModbusBaud = 19200;



}  // namespace sensesp

#endif /* HALMET_CONST_H_ */
