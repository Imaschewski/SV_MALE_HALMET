#include "../../src/n2k_receiver.h"

#include <cassert>
#include <cmath>

using halmet::MeasurementQuality;
using halmet::N2kReceiver;

namespace {

constexpr double kRadians = 3.14159265358979323846 / 180;

void close(double actual, double expected, double tolerance = 0.01) {
  assert(std::abs(actual - expected) < tolerance);
}

void navigation() {
  N2kReceiver receiver;
  assert(!receiver.position_valid(0) && !receiver.utc_valid(0));
  assert(receiver.latitude_degrees.quality(0) == MeasurementQuality::UNAVAILABLE);
  assert(receiver.utc_offset_minutes.quality(0) ==
         MeasurementQuality::UNAVAILABLE);
  tN2kMsg msg;
  SetN2kPGN129025(msg, 0, 0);
  msg.Source = 10;
  receiver.receive(msg, 100);
  assert(receiver.position_valid(100));
  close(*receiver.latitude_degrees.value(), 0);
  close(*receiver.longitude_degrees.value(), 0);
  SetN2kPGN129025(msg, N2kDoubleNA, 20);
  receiver.receive(msg, 200);
  assert(!receiver.position_valid(200));
  assert(receiver.latitude_degrees.quality(200) == MeasurementQuality::INVALID);
  SetN2kPGN129025(msg, 60, 24);
  receiver.receive(msg, 300);
  close(*receiver.latitude_degrees.value(), 60);
  assert(receiver.latitude_degrees.quality(5300) == MeasurementQuality::STALE);
  receiver.receive(msg, 5400);
  assert(receiver.position_valid(5400));
  msg.Source = 11;
  SetN2kPGN129025(msg, 10, 10);
  receiver.receive(msg, 5500);
  close(*receiver.latitude_degrees.value(), 60);

  SetN2kSystemTime(msg, 1, 20000, 0);
  msg.Source = 10;
  receiver.receive(msg, 100);
  assert(receiver.utc_valid(100));
  assert(*receiver.utc_days_since_1970.value() == 20000);
  close(*receiver.utc_seconds_since_midnight.value(), 0);
  SetN2kSystemTime(msg, 1, N2kUInt16NA, N2kDoubleNA);
  receiver.receive(msg, 200);
  assert(!receiver.utc_valid(200));
  assert(receiver.utc_seconds_since_midnight.quality(200) ==
         MeasurementQuality::INVALID);
  SetN2kLocalOffset(msg, 20000, 3600, 120);
  receiver.receive(msg, 300);
  assert(receiver.utc_valid(300));
  assert(*receiver.utc_offset_minutes.value() == 120);
  assert(receiver.utc_offset_minutes.quality(60300) == MeasurementQuality::STALE);
  SetN2kLocalOffset(msg, 20000, 3600, N2kInt16NA);
  receiver.receive(msg, 400);
  assert(receiver.utc_offset_minutes.quality(400) == MeasurementQuality::INVALID);

  N2kReceiver gnss;
  SetN2kGNSS(msg, 1, 20000, 100, 60, 24, 0, N2kGNSSt_GPS,
              N2kGNSSm_GNSSfix, 8, 1);
  gnss.receive(msg, 0);
  assert(gnss.position_valid(0) && gnss.utc_valid(0));
  SetN2kGNSS(msg, 1, 20000, 101, 60, 24, 0, N2kGNSSt_GPS,
              N2kGNSSm_noGNSS, 0, 1);
  gnss.receive(msg, 100);
  assert(!gnss.position_valid(100));
  SetN2kPGN129025(msg, 60, 24);
  gnss.receive(msg, 200);
  assert(!gnss.position_valid(200));

  SetN2kGNSS(msg, 1, 20000, 102, 60, 24, 0, N2kGNSSt_GPS,
              N2kGNSSm_GNSSfix, 8, 1);
  msg.Data[32] = 0xfe;  // Unsafe GNSS integrity.
  gnss.receive(msg, 300);
  assert(!gnss.position_valid(300));
  SetN2kGNSS(msg, 1, 20000, 103, 60, 24, 0, N2kGNSSt_GPS,
              N2kGNSSm_GNSSfix, 8, 1);
  gnss.receive(msg, 400);
  assert(gnss.position_valid(400));
  msg.DataLen = 10;
  gnss.receive(msg, 500);
  assert(!gnss.position_valid(500));
  SetN2kPGN129025(msg, 60, 24);
  gnss.receive(msg, 600);
  assert(!gnss.position_valid(600));
}

void wind() {
  N2kReceiver receiver;
  tN2kMsg msg;
  SetN2kWindSpeed(msg, 1, 5.5, 359 * kRadians, N2kWind_Apparent);
  msg.Source = 20;
  receiver.receive(msg, 0);
  close(*receiver.wind_speed_mps.value(), 5.5);
  close(*receiver.wind_degrees.value(), 359);
  assert(*receiver.wind_reference.value() == N2kWind_Apparent);
  SetN2kWindSpeed(msg, 1, 0, 1 * kRadians, N2kWind_Apparent);
  receiver.receive(msg, 500);
  close(*receiver.wind_degrees.value(), 1);
  close(*receiver.wind_speed_mps.value(), 0);
  SetN2kWindSpeed(msg, 1, 10, 180 * kRadians, N2kWind_True_North);
  receiver.receive(msg, 1000);
  close(*receiver.wind_degrees.value(), 1);
  assert(receiver.wind_degrees.quality(5500) == MeasurementQuality::STALE);
  SetN2kWindSpeed(msg, 1, 1, N2kDoubleNA, N2kWind_Apparent);
  receiver.receive(msg, 6000);
  assert(receiver.wind_degrees.quality(6000) == MeasurementQuality::INVALID);
  SetN2kWindSpeed(msg, 1, 0, 0, N2kWind_Apparent);
  receiver.receive(msg, 6100);
  assert(receiver.wind_degrees.quality(6100) == MeasurementQuality::VALID);
}

void environment() {
  N2kReceiver receiver;
  tN2kMsg msg;
  SetN2kPressure(msg, 1, 0, N2kps_Oil, 100000);
  msg.Source = 30;
  receiver.receive(msg, 0);
  assert(receiver.pressure_pa.quality(0) == MeasurementQuality::UNAVAILABLE);
  SetN2kPressure(msg, 1, 0, N2kps_Atmospheric, 101300);
  receiver.receive(msg, 100);
  close(*receiver.pressure_pa.value(), 101300);
  SetN2kTemperature(msg, 1, 0, N2kts_OutsideTemperature, 293.15);
  receiver.receive(msg, 100);
  close(*receiver.outside_temperature_c.value(), 20);
  SetN2kTemperature(msg, 1, 1, N2kts_OutsideTemperature, 310);
  receiver.receive(msg, 200);
  close(*receiver.outside_temperature_c.value(), 20);
  SetN2kHumidity(msg, 1, 0, N2khs_OutsideHumidity, 55);
  receiver.receive(msg, 100);
  close(*receiver.outside_humidity_percent.value(), 55);
  SetN2kHumidity(msg, 1, 0, N2khs_OutsideHumidity, N2kDoubleNA);
  receiver.receive(msg, 200);
  assert(receiver.outside_humidity_percent.quality(200) ==
         MeasurementQuality::INVALID);
  assert(receiver.pressure_pa.quality(60100) == MeasurementQuality::STALE);

  N2kReceiver legacy;
  SetN2kEnvironmentalParameters(msg, 1, N2kts_OutsideTemperature, 273.15,
                                N2khs_OutsideHumidity, 0, 100000);
  legacy.receive(msg, 0);
  close(*legacy.outside_temperature_c.value(), 0);
  close(*legacy.outside_humidity_percent.value(), 0);
  close(*legacy.pressure_pa.value(), 100000);
}

void motion() {
  N2kReceiver receiver;
  assert(receiver.roll_degrees.quality(0) == MeasurementQuality::UNAVAILABLE);
  assert(receiver.heave_m.quality(0) == MeasurementQuality::UNAVAILABLE);
  tN2kMsg msg;
  for (double roll : {10.0, -10.0, 0.0}) {
    SetN2kAttitude(msg, 1, 0, 2 * kRadians, roll * kRadians);
    msg.Source = 40;
    receiver.receive(msg, 100);
    close(*receiver.roll_degrees.value(), roll);
    close(*receiver.pitch_degrees.value(), 2);
    assert(receiver.roll_degrees.quality(100) == MeasurementQuality::VALID);
  }
  assert(receiver.roll_degrees.quality(2100) == MeasurementQuality::STALE);
  SetN2kAttitude(msg, 1, 0, 0, N2kDoubleNA);
  receiver.receive(msg, 2200);
  assert(receiver.roll_degrees.quality(2200) == MeasurementQuality::INVALID);
  SetN2kAttitude(msg, 1, 0, 0, 0);
  receiver.receive(msg, 2300);
  assert(receiver.roll_degrees.quality(2300) == MeasurementQuality::VALID);
  SetN2kHeave(msg, 1, -0.5);
  receiver.receive(msg, 2400);
  close(*receiver.heave_m.value(), -0.5);
  msg.Source = 41;
  SetN2kHeave(msg, 1, 10);
  receiver.receive(msg, 2500);
  close(*receiver.heave_m.value(), -0.5);
}

}  // namespace

int main() {
  navigation();
  wind();
  environment();
  motion();
  return 0;
}
