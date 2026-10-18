#ifndef __SRC_HALMET_DIGITAL_H__
#define __SRC_HALMET_DIGITAL_H__

#include "sensesp/sensors/sensor.h"
#include "rpm_controller.h"

using namespace sensesp;

halmet::RpmController* ConnectTachoSender(int pin, String name,
                                  bool enable_signalk_output = true);
BoolProducer* ConnectAlarmSender(int pin, String name,
                                 bool enable_signalk_output = true);

#endif
