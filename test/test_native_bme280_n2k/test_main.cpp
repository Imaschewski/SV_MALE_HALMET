#include <unity.h>

#include <limits>
#include <vector>

#include "../native_support/clock.h"
#include "../../src/n2k_bme280_sender.h"
#include "../../src/n2k_receiver.h"

using namespace halmet;

void setUp() {}
void tearDown() {}

namespace {

std::vector<tN2kMsg> messages(Bme280N2kSender& sender, uint64_t now_ms) {
  std::vector<tN2kMsg> result;
  sender.send(now_ms, [&result](const tN2kMsg& msg) { result.push_back(msg); });
  return result;
}

void check_sample(const std::vector<tN2kMsg>& sent, uint8_t expected_sid,
                  double temperature_c, double humidity_percent,
                  double pressure_pa) {
  TEST_ASSERT_EQUAL_UINT(3, sent.size());
  uint8_t sid, instance;
  double actual, set;
  tN2kTempSource temperature_source;
  TEST_ASSERT_EQUAL_UINT32(130316, sent[0].PGN);
  TEST_ASSERT_TRUE(ParseN2kTemperatureExt(
      sent[0], sid, instance, temperature_source, actual, set));
  TEST_ASSERT_EQUAL_UINT8(expected_sid, sid);
  TEST_ASSERT_EQUAL_UINT8(0, instance);
  TEST_ASSERT_EQUAL(N2kts_OutsideTemperature, temperature_source);
  TEST_ASSERT_DOUBLE_WITHIN(0.0011, temperature_c + 273.15, actual);
  TEST_ASSERT_TRUE(N2kIsNA(set));

  tN2kHumiditySource humidity_source;
  TEST_ASSERT_EQUAL_UINT32(130313, sent[1].PGN);
  TEST_ASSERT_TRUE(ParseN2kHumidity(
      sent[1], sid, instance, humidity_source, actual, set));
  TEST_ASSERT_EQUAL_UINT8(expected_sid, sid);
  TEST_ASSERT_EQUAL_UINT8(0, instance);
  TEST_ASSERT_EQUAL(N2khs_OutsideHumidity, humidity_source);
  TEST_ASSERT_DOUBLE_WITHIN(0.0041, humidity_percent, actual);
  TEST_ASSERT_TRUE(N2kIsNA(set));

  tN2kPressureSource pressure_source;
  TEST_ASSERT_EQUAL_UINT32(130314, sent[2].PGN);
  TEST_ASSERT_TRUE(ParseN2kPressure(
      sent[2], sid, instance, pressure_source, actual));
  TEST_ASSERT_EQUAL_UINT8(expected_sid, sid);
  TEST_ASSERT_EQUAL_UINT8(0, instance);
  TEST_ASSERT_EQUAL(N2kps_Atmospheric, pressure_source);
  TEST_ASSERT_DOUBLE_WITHIN(0.101, pressure_pa, actual);
}

void correct_pgn_sources_instance_units_and_sid() {
  EnvironmentMeasurements local;
  Bme280N2kSender sender(local);
  TEST_ASSERT_TRUE(local.update(23.456, 56.78, 101325.6, 100));
  check_sample(messages(sender, 100), 0, 23.456, 56.78, 101325.6);
  TEST_ASSERT_TRUE(local.update(-12.345, 0, 98012.3, 1100));
  check_sample(messages(sender, 1100), 1, -12.345, 0, 98012.3);
  TEST_ASSERT_TRUE(local.update(85, 100, 110000, 2100));
  const auto sent = messages(sender, 2100);
  check_sample(sent, 2, 85, 100, 110000);
  TEST_ASSERT_EQUAL_UINT32(1000, Bme280N2kSender::kIntervalMs);
  for (size_t i = 0; i < 3; ++i) {
    TEST_ASSERT_EQUAL_UINT32(Bme280N2kSender::kTransmitPGNs[i],
                            sent[i].PGN);
  }
  TEST_ASSERT_EQUAL_UINT32(0, Bme280N2kSender::kTransmitPGNs[3]);
}

void missing_sensor_sends_nothing() {
  EnvironmentMeasurements local;
  Bme280N2kSender sender(local);
  TEST_ASSERT_TRUE(messages(sender, 0).empty());
  TEST_ASSERT_TRUE(messages(sender, 10000).empty());
}

void failed_sensor_does_not_send_retained_values() {
  EnvironmentMeasurements local;
  Bme280N2kSender sender(local);
  TEST_ASSERT_TRUE(local.update(20, 50, 100000, 100));
  check_sample(messages(sender, 100), 0, 20, 50, 100000);
  local.unavailable();
  TEST_ASSERT_NOT_NULL(local.temperature_c.value());
  TEST_ASSERT_TRUE(messages(sender, 1100).empty());
  TEST_ASSERT_TRUE(local.update(21, 51, 100100, 2100));
  check_sample(messages(sender, 2100), 1, 21, 51, 100100);
}

void invalid_sensor_samples_send_nothing() {
  EnvironmentMeasurements local;
  Bme280N2kSender sender(local);
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const double inf = std::numeric_limits<double>::infinity();
  const double samples[][3] = {
      {nan, 50, 100000}, {20, nan, 100000}, {20, 50, nan},
      {inf, 50, 100000}, {20, inf, 100000}, {20, 50, inf},
      {-41, 50, 100000}, {86, 50, 100000}, {20, -1, 100000},
      {20, 101, 100000}, {20, 50, 29999}, {20, 50, 110001}};
  for (const auto& sample : samples) {
    TEST_ASSERT_TRUE(local.update(20, 50, 100000, 100));
    TEST_ASSERT_FALSE(local.update(sample[0], sample[1], sample[2], 1100));
    TEST_ASSERT_TRUE(messages(sender, 1100).empty());
  }
}

void stale_or_individually_invalid_values_send_nothing() {
  EnvironmentMeasurements local;
  Bme280N2kSender sender(local);
  TEST_ASSERT_TRUE(local.update(20, 50, 100000, 100));
  TEST_ASSERT_EQUAL_UINT(3, messages(sender, 3099).size());
  TEST_ASSERT_TRUE(messages(sender, 3100).empty());
  TEST_ASSERT_TRUE(messages(sender, 10000).empty());
  for (auto* measurement : {
           &local.temperature_c, &local.humidity_percent, &local.pressure_pa}) {
    TEST_ASSERT_TRUE(local.update(20, 50, 100000, 100));
    measurement->mark_invalid();
    TEST_ASSERT_TRUE(messages(sender, 100).empty());
    measurement->update(std::numeric_limits<double>::quiet_NaN(), 100);
    TEST_ASSERT_TRUE(messages(sender, 100).empty());
    measurement->update(std::numeric_limits<double>::infinity(), 100);
    TEST_ASSERT_TRUE(messages(sender, 100).empty());
  }
}

void received_environment_never_supplies_or_overwrites_local_sender() {
  EnvironmentMeasurements local;
  Bme280N2kSender sender(local);
  N2kReceiver receiver;
  tN2kMsg received;
  SetN2kTemperatureExt(received, 42, 0, N2kts_OutsideTemperature, 303.15);
  received.Source = 20;
  receiver.receive(received, 100);
  SetN2kHumidity(received, 42, 0, N2khs_OutsideHumidity, 90);
  received.Source = 20;
  receiver.receive(received, 100);
  SetN2kPressure(received, 42, 0, N2kps_Atmospheric, 99000);
  received.Source = 20;
  receiver.receive(received, 100);
  TEST_ASSERT_TRUE(receiver.outside_temperature_c.quality(100) ==
                   MeasurementQuality::VALID);
  TEST_ASSERT_TRUE(receiver.outside_humidity_percent.quality(100) ==
                   MeasurementQuality::VALID);
  TEST_ASSERT_TRUE(receiver.pressure_pa.quality(100) == MeasurementQuality::VALID);
  TEST_ASSERT_TRUE(messages(sender, 100).empty());
  TEST_ASSERT_TRUE(local.update(20, 50, 101325, 100));
  check_sample(messages(sender, 100), 0, 20, 50, 101325);
  SetN2kTemperatureExt(received, 43, 0, N2kts_OutsideTemperature, 308.15);
  received.Source = 20;
  receiver.receive(received, 1100);
  SetN2kHumidity(received, 43, 0, N2khs_OutsideHumidity, 85);
  received.Source = 20;
  receiver.receive(received, 1100);
  SetN2kPressure(received, 43, 0, N2kps_Atmospheric, 98000);
  received.Source = 20;
  receiver.receive(received, 1100);
  check_sample(messages(sender, 1100), 1, 20, 50, 101325);
  local.unavailable();
  TEST_ASSERT_TRUE(messages(sender, 1100).empty());
  TEST_ASSERT_TRUE(local.update(21, 51, 101425, 2100));
  TEST_ASSERT_TRUE(messages(sender, 5100).empty());
  TEST_ASSERT_TRUE(receiver.pressure_pa.quality(5100) == MeasurementQuality::VALID);
}

void sid_wraps_without_reserved_values() {
  EnvironmentMeasurements local;
  Bme280N2kSender sender(local);
  for (uint32_t cycle = 0; cycle < 255; ++cycle) {
    const uint64_t now_ms = cycle * Bme280N2kSender::kIntervalMs;
    TEST_ASSERT_TRUE(local.update(20, 50, 101325, now_ms));
    check_sample(messages(sender, now_ms), cycle % 253, 20, 50, 101325);
  }
}

}  // namespace

int main() {
  UNITY_BEGIN();
  RUN_TEST(correct_pgn_sources_instance_units_and_sid);
  RUN_TEST(missing_sensor_sends_nothing);
  RUN_TEST(failed_sensor_does_not_send_retained_values);
  RUN_TEST(invalid_sensor_samples_send_nothing);
  RUN_TEST(stale_or_individually_invalid_values_send_nothing);
  RUN_TEST(received_environment_never_supplies_or_overwrites_local_sender);
  RUN_TEST(sid_wraps_without_reserved_values);
  return UNITY_END();
}
