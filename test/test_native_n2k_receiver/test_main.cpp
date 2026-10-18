#include <unity.h>

#include "../native_support/clock.h"
#define main existing_receiver_tests
#include "../cases/n2k_receiver_test.cpp"
#undef main

void setUp() {}
void tearDown() {}

void source_binding() {
  N2kReceiver receiver;
  tN2kMsg msg;
  SetN2kPGN129025(msg, N2kDoubleNA, 0);
  msg.Source = 10;
  receiver.receive(msg, 0);
  SetN2kPGN129025(msg, 60, 24);
  msg.Source = 11;
  receiver.receive(msg, 100);
  TEST_ASSERT_TRUE(receiver.position_valid(100));
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 60, *receiver.latitude_degrees.value());
  SetN2kPGN129025(msg, 20, 30);
  msg.Source = 10;
  receiver.receive(msg, 200);
  TEST_ASSERT_DOUBLE_WITHIN(0.001, 60, *receiver.latitude_degrees.value());
  TEST_ASSERT_TRUE(receiver.latitude_degrees.last_valid_update_ms() == 100);

  SetN2kWindSpeed(msg, 1, 5, 0, N2kWind_Apparent);
  msg.Source = 20;
  receiver.receive(msg, 100);
  TEST_ASSERT_TRUE(receiver.wind_speed_mps.quality(100) == MeasurementQuality::VALID);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 5, *receiver.wind_speed_mps.value());
  SetN2kWindSpeed(msg, 1, 8, kRadians, N2kWind_Apparent);
  msg.Source = 21;
  receiver.receive(msg, 200);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 5, *receiver.wind_speed_mps.value());
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0, *receiver.wind_degrees.value());

  SetN2kSystemTime(msg, 1, 20000, 100);
  msg.Source = 30;
  receiver.receive(msg, 100);
  TEST_ASSERT_TRUE(receiver.utc_valid(100));
  SetN2kSystemTime(msg, 1, 20001, 200);
  msg.Source = 31;
  receiver.receive(msg, 200);
  TEST_ASSERT_EQUAL_UINT16(20000, *receiver.utc_days_since_1970.value());
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 100, *receiver.utc_seconds_since_midnight.value());
}

void initial_quality_and_recovery() {
  N2kReceiver receiver;
  for (const auto* measurement : {
           &receiver.latitude_degrees, &receiver.longitude_degrees,
           &receiver.utc_seconds_since_midnight, &receiver.wind_speed_mps,
           &receiver.wind_degrees, &receiver.pressure_pa,
           &receiver.outside_temperature_c, &receiver.outside_humidity_percent,
           &receiver.roll_degrees}) {
    TEST_ASSERT_TRUE(measurement->quality(0) == MeasurementQuality::UNAVAILABLE);
  }
  tN2kMsg msg;
  SetN2kWindSpeed(msg, 1, 5, 0, N2kWind_Apparent);
  msg.Source = 20;
  receiver.receive(msg, 100);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0, *receiver.wind_degrees.value());
  TEST_ASSERT_TRUE(receiver.wind_degrees.quality(5100) == MeasurementQuality::STALE);
  receiver.receive(msg, 5200);
  TEST_ASSERT_TRUE(receiver.wind_degrees.quality(5200) == MeasurementQuality::VALID);
  SetN2kSystemTime(msg, 1, 20000, 100);
  msg.Source = 30;
  receiver.receive(msg, 100);
  TEST_ASSERT_FALSE(receiver.utc_valid(5100));
  TEST_ASSERT_TRUE(receiver.utc_days_since_1970.quality(5100) == MeasurementQuality::STALE);
  receiver.receive(msg, 5200);
  TEST_ASSERT_TRUE(receiver.utc_valid(5200));
}

void environmental_sources_and_expiry() {
  N2kReceiver receiver;
  tN2kMsg msg;
  SetN2kPressure(msg, 1, 0, N2kps_Atmospheric, N2kDoubleNA);
  msg.Source = 10;
  receiver.receive(msg, 0);
  SetN2kPressure(msg, 1, 0, N2kps_Atmospheric, 101300);
  msg.Source = 30;
  receiver.receive(msg, 100);
  SetN2kPressure(msg, 1, 0, N2kps_Atmospheric, 90000);
  msg.Source = 31;
  receiver.receive(msg, 200);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 101300, *receiver.pressure_pa.value());
  TEST_ASSERT_TRUE(receiver.pressure_pa.last_valid_update_ms() == 100);

  SetN2kTemperature(msg, 1, 0, N2kts_OutsideTemperature, 293.15);
  msg.Source = 40;
  receiver.receive(msg, 100);
  SetN2kTemperature(msg, 1, 0, N2kts_OutsideTemperature, 300);
  msg.Source = 41;
  receiver.receive(msg, 200);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 20, *receiver.outside_temperature_c.value());

  SetN2kHumidity(msg, 1, 0, N2khs_OutsideHumidity, 55);
  msg.Source = 50;
  receiver.receive(msg, 100);
  SetN2kHumidity(msg, 1, 0, N2khs_OutsideHumidity, 80);
  msg.Source = 51;
  receiver.receive(msg, 200);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 55, *receiver.outside_humidity_percent.value());
  for (const auto* measurement : {&receiver.pressure_pa,
                                  &receiver.outside_temperature_c,
                                  &receiver.outside_humidity_percent}) {
    TEST_ASSERT_TRUE(measurement->quality(60099) == MeasurementQuality::VALID);
    TEST_ASSERT_TRUE(measurement->quality(60100) == MeasurementQuality::STALE);
  }
  SetN2kPressure(msg, 1, 0, N2kps_Atmospheric, 100000);
  msg.Source = 30;
  receiver.receive(msg, 60200);
  TEST_ASSERT_TRUE(receiver.pressure_pa.quality(60200) == MeasurementQuality::VALID);
  SetN2kTemperature(msg, 1, 0, N2kts_OutsideTemperature, 273.15);
  msg.Source = 40;
  receiver.receive(msg, 60200);
  TEST_ASSERT_TRUE(receiver.outside_temperature_c.quality(60200) == MeasurementQuality::VALID);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0, *receiver.outside_temperature_c.value());
  SetN2kHumidity(msg, 1, 0, N2khs_OutsideHumidity, 0);
  msg.Source = 50;
  receiver.receive(msg, 60200);
  TEST_ASSERT_TRUE(receiver.outside_humidity_percent.quality(60200) == MeasurementQuality::VALID);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 0, *receiver.outside_humidity_percent.value());
}

void invalid_wind_does_not_bind_and_offset_is_independent() {
  N2kReceiver receiver;
  tN2kMsg msg;
  SetN2kWindSpeed(msg, 1, 5, N2kDoubleNA, N2kWind_Apparent);
  msg.Source = 10;
  receiver.receive(msg, 0);
  SetN2kWindSpeed(msg, 1, 5, kRadians, N2kWind_Apparent);
  msg.Source = 20;
  receiver.receive(msg, 100);
  TEST_ASSERT_TRUE(receiver.wind_degrees.quality(100) == MeasurementQuality::VALID);
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 1, *receiver.wind_degrees.value());
  SetN2kSystemTime(msg, 1, 20000, 100);
  msg.Source = 30;
  receiver.receive(msg, 100);
  SetN2kLocalOffset(msg, 20001, 200, -60);
  msg.Source = 40;
  receiver.receive(msg, 200);
  TEST_ASSERT_EQUAL_INT16(-60, *receiver.utc_offset_minutes.value());
  TEST_ASSERT_EQUAL_UINT16(20000, *receiver.utc_days_since_1970.value());
  SetN2kLocalOffset(msg, 20001, 200, 120);
  msg.Source = 41;
  receiver.receive(msg, 300);
  TEST_ASSERT_EQUAL_INT16(-60, *receiver.utc_offset_minutes.value());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(navigation);
  RUN_TEST(wind);
  RUN_TEST(environment);
  RUN_TEST(motion);
  RUN_TEST(source_binding);
  RUN_TEST(initial_quality_and_recovery);
  RUN_TEST(environmental_sources_and_expiry);
  RUN_TEST(invalid_wind_does_not_bind_and_offset_is_independent);
  return UNITY_END();
}
