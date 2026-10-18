#include "../../src/engine_rpm.h"

using halmet::EngineRpm;
using halmet::MeasurementQuality;

constexpr bool TestCalibration() {
  EngineRpm rpm;
  rpm.update(100, 0);
  if (*rpm.calibrated().value() != 100 || rpm.factor() != 1 ||
      !rpm.set_factor(2, 100) || *rpm.calibrated().value() != 200 ||
      !rpm.calibrate_reference(300, 200) || rpm.factor() != 3 ||
      *rpm.raw().value() != 100 ||
      rpm.calibrated().last_valid_update_ms() != 0) {
    return false;
  }
  rpm.update(0, 300);
  return !rpm.calibrate_reference(300, 300) && rpm.factor() == 3 &&
         rpm.calibrated().quality(300) == MeasurementQuality::VALID &&
         *rpm.calibrated().value() == 0 && !rpm.running(300) &&
         !rpm.set_factor(0, 300) && !rpm.set_factor(-1, 300) &&
         rpm.set_factor(100000, 300);
}

constexpr bool TestHours() {
  EngineRpm rpm;
  if (!rpm.set_total_hours(10, 0)) {
    return false;
  }
  rpm.update(100, 0);
  rpm.update(100, 1000);
  rpm.update(0, 2000);
  const double stopped_hours = rpm.total_hours();
  if (rpm.raw().quality(2000) != MeasurementQuality::VALID ||
      rpm.calibrated().quality(2000) != MeasurementQuality::VALID ||
      *rpm.raw().value() != 0 || *rpm.calibrated().value() != 0 ||
      rpm.running(2000)) {
    return false;
  }
  rpm.update(0, 2500);
  if (rpm.calibrated().quality(2500) != MeasurementQuality::VALID ||
      rpm.total_hours() != stopped_hours) {
    return false;
  }
  rpm.advance(100000);
  return !rpm.running(100000) && stopped_hours > 10 &&
         stopped_hours < 10.001 && rpm.total_hours() == stopped_hours &&
         !rpm.set_total_hours(-1, 100000);
}

constexpr bool TestQuality() {
  EngineRpm rpm;
  if (rpm.calibrated().quality(0) != MeasurementQuality::UNAVAILABLE) {
    return false;
  }
  rpm.update(100, 0);
  if (!rpm.running(0) ||
      rpm.calibrated().quality(2000) != MeasurementQuality::STALE ||
      rpm.calibrate_reference(100, 2000) || rpm.running(2000)) {
    return false;
  }
  rpm.advance(5000);
  const double expired_hours = rpm.total_hours();
  rpm.advance(10000);
  if (expired_hours != rpm.total_hours() || expired_hours > 0.000556) {
    return false;
  }
  rpm.update(100, 10000);
  rpm.unavailable(11000);
  if (rpm.calibrated().quality(11000) != MeasurementQuality::UNAVAILABLE ||
      rpm.running(11000)) {
    return false;
  }
  rpm.update(-1, 12000);
  if (rpm.calibrated().quality(12000) != MeasurementQuality::INVALID ||
      rpm.running(12000)) {
    return false;
  }
  rpm.update(100, 13000);
  return rpm.calibrated().quality(13000) == MeasurementQuality::VALID &&
         rpm.running(13000) && rpm.set_running_threshold(100, 13000) &&
         !rpm.running(13000);
}

static_assert(TestCalibration(), "Factor and reference calibration must work");
static_assert(TestHours(), "Hours must increase only during valid running");
static_assert(TestQuality(), "Quality must gate calibration and engine hours");
