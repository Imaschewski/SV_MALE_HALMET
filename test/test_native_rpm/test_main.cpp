#include <unity.h>

#include "../native_support/clock.h"
#include "../cases/engine_rpm_compile_test.cpp"

void setUp() {}
void tearDown() {}

void calibration() { TEST_ASSERT_TRUE(TestCalibration()); }
void hours() { TEST_ASSERT_TRUE(TestHours()); }
void quality() { TEST_ASSERT_TRUE(TestQuality()); }

void rejected_calibration_preserves_factor() {
  EngineRpm rpm;
  rpm.update(100, 0);
  TEST_ASSERT_TRUE(rpm.set_factor(2.5f, 0));
  for (float invalid : {0.0f, -1.0f, std::numeric_limits<float>::infinity(),
                        std::numeric_limits<float>::quiet_NaN()}) {
    TEST_ASSERT_FALSE(rpm.set_factor(invalid, 100));
    TEST_ASSERT_EQUAL_FLOAT(2.5f, rpm.factor());
    TEST_ASSERT_FALSE(rpm.calibrate_reference(invalid, 100));
    TEST_ASSERT_EQUAL_FLOAT(2.5f, rpm.factor());
  }
  rpm.update(0, 200);
  TEST_ASSERT_FALSE(rpm.calibrate_reference(1000, 200));
  TEST_ASSERT_EQUAL_FLOAT(2.5f, rpm.factor());
  TEST_ASSERT_TRUE(rpm.calibrated().quality(200) == MeasurementQuality::VALID);
  TEST_ASSERT_EQUAL_FLOAT(0, *rpm.calibrated().value());
  TEST_ASSERT_FALSE(rpm.running(200));
}

void reference_ratio_and_overflow() {
  EngineRpm rpm;
  rpm.update(600, 100);
  TEST_ASSERT_TRUE(rpm.calibrate_reference(1500, 200));
  TEST_ASSERT_EQUAL_FLOAT(2.5f, rpm.factor());
  TEST_ASSERT_EQUAL_FLOAT(1500, *rpm.calibrated().value());
  TEST_ASSERT_TRUE(rpm.calibrated().last_valid_update_ms() == 100);
  TEST_ASSERT_FALSE(rpm.calibrate_reference(1200, 2100));
  TEST_ASSERT_EQUAL_FLOAT(2.5f, rpm.factor());

  EngineRpm large;
  large.update(std::numeric_limits<float>::max(), 0);
  TEST_ASSERT_FALSE(large.set_factor(2, 100));
  TEST_ASSERT_EQUAL_FLOAT(1, large.factor());
  TEST_ASSERT_TRUE(large.calibrated().quality(100) == MeasurementQuality::VALID);
}

void exact_hours_and_no_double_counting() {
  EngineRpm rpm;
  TEST_ASSERT_TRUE(rpm.set_total_hours(10, 0));
  rpm.advance(1000);
  TEST_ASSERT_DOUBLE_WITHIN(1e-10, 10, rpm.total_hours());
  rpm.update(1200, 1000);
  rpm.advance(1500);
  rpm.advance(1500);
  TEST_ASSERT_DOUBLE_WITHIN(1e-10, 10 + 0.5 / 3600, rpm.total_hours());
  rpm.update(0, 2000);
  rpm.advance(2500);
  TEST_ASSERT_DOUBLE_WITHIN(1e-10, 10 + 1.0 / 3600, rpm.total_hours());
  rpm.update(1200, 3000);
  rpm.update(-1, 3500);
  rpm.advance(4000);
  TEST_ASSERT_FALSE(rpm.running(4000));
  TEST_ASSERT_DOUBLE_WITHIN(1e-10, 10 + 1.5 / 3600, rpm.total_hours());
  rpm.update(1200, 5000);
  rpm.advance(7000);
  TEST_ASSERT_FALSE(rpm.running(7000));
  rpm.advance(100000);
  TEST_ASSERT_DOUBLE_WITHIN(1e-10, 10 + 3.5 / 3600, rpm.total_hours());
}

void sixty_seconds_of_fresh_samples() {
  EngineRpm rpm;
  TEST_ASSERT_EQUAL_UINT64(60000, EngineRpm::kCheckpointMs);
  TEST_ASSERT_TRUE(rpm.set_total_hours(123.25, 0));
  for (uint64_t now = 0; now <= 60000; now += 1000) {
    rpm.update(1200, now);
    rpm.advance(now);
  }
  TEST_ASSERT_DOUBLE_WITHIN(1e-10, 123.25 + 60.0 / 3600, rpm.total_hours());
  rpm.advance(60000);
  TEST_ASSERT_DOUBLE_WITHIN(1e-10, 123.25 + 60.0 / 3600, rpm.total_hours());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(calibration);
  RUN_TEST(hours);
  RUN_TEST(quality);
  RUN_TEST(rejected_calibration_preserves_factor);
  RUN_TEST(reference_ratio_and_overflow);
  RUN_TEST(exact_hours_and_no_double_counting);
  RUN_TEST(sixty_seconds_of_fresh_samples);
  return UNITY_END();
}
