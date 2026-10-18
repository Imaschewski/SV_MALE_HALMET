#include <unity.h>

#include "../native_support/clock.h"
#include "../cases/measurement_compile_test.cpp"

void setUp() {}
void tearDown() {}

void initial_state() { TEST_ASSERT_TRUE(TestInitialState()); }
void valid_values() { TEST_ASSERT_TRUE(TestValidValues()); }
void explicit_states() { TEST_ASSERT_TRUE(TestExplicitStates()); }
void expiry_and_recovery() { TEST_ASSERT_TRUE(TestExpiryAndRecovery()); }
void long_uptime() { TEST_ASSERT_TRUE(TestLongUptime()); }

void multiple_32bit_wraps() {
  Measurement<int> measurement(1000);
  constexpr uint64_t start = UINT64_C(20) * UINT64_C(4294967296);
  measurement.update(42, start);
  TEST_ASSERT_TRUE(measurement.quality(start + 999) == MeasurementQuality::VALID);
  TEST_ASSERT_TRUE(measurement.quality(start + 1000) == MeasurementQuality::STALE);
  TEST_ASSERT_TRUE(measurement.age_ms(start + 1000) == 1000);
  measurement.update(0, start + 1001);
  TEST_ASSERT_TRUE(measurement.quality(start + 1001) == MeasurementQuality::VALID);
  TEST_ASSERT_EQUAL_INT(0, *measurement.value());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(initial_state);
  RUN_TEST(valid_values);
  RUN_TEST(explicit_states);
  RUN_TEST(expiry_and_recovery);
  RUN_TEST(long_uptime);
  RUN_TEST(multiple_32bit_wraps);
  return UNITY_END();
}
