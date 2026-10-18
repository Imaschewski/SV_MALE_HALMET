#include "../../src/measurement.h"

using halmet::Measurement;
using halmet::MeasurementQuality;

constexpr bool TestInitialState() {
  Measurement<float> measurement(1000);
  return measurement.quality(5000) == MeasurementQuality::UNAVAILABLE &&
         measurement.value() == nullptr &&
         !measurement.last_valid_update_ms().has_value() &&
         !measurement.age_ms(5000).has_value();
}

constexpr bool TestValidValues() {
  Measurement<float> measurement(1000);
  measurement.update(0.0f, 0);
  if (measurement.quality(999) != MeasurementQuality::VALID ||
      measurement.value() == nullptr || *measurement.value() != 0.0f ||
      measurement.last_valid_update_ms() != 0 || measurement.age_ms(999) != 999) {
    return false;
  }
  measurement.update(42.5f, 1000);
  return measurement.quality(1500) == MeasurementQuality::VALID &&
         *measurement.value() == 42.5f && measurement.age_ms(1500) == 500;
}

constexpr bool TestExplicitStates() {
  Measurement<int> measurement(1000);
  measurement.mark_invalid();
  if (measurement.quality(5000) != MeasurementQuality::INVALID ||
      measurement.age_ms(5000).has_value()) {
    return false;
  }
  measurement.update(7, 5000);
  measurement.mark_invalid();
  if (measurement.quality(7000) != MeasurementQuality::INVALID ||
      measurement.last_valid_update_ms() != 5000 ||
      measurement.age_ms(7000) != 2000) {
    return false;
  }
  measurement.mark_unavailable();
  return measurement.quality(9000) == MeasurementQuality::UNAVAILABLE &&
         measurement.last_valid_update_ms() == 5000;
}

constexpr bool TestExpiryAndRecovery() {
  Measurement<int> measurement(1000);
  measurement.update(12, 100);
  if (measurement.quality(1099) != MeasurementQuality::VALID ||
      measurement.quality(1100) != MeasurementQuality::STALE ||
      *measurement.value() != 12 || measurement.age_ms(1100) != 1000) {
    return false;
  }
  measurement.update(0, 1500);
  return measurement.quality(1500) == MeasurementQuality::VALID &&
         *measurement.value() == 0 && measurement.age_ms(1500) == 0;
}

constexpr bool TestLongUptime() {
  Measurement<bool> measurement(1000);
  measurement.update(false, UINT64_C(4294967200));
  return measurement.quality(UINT64_C(4294968200)) ==
             MeasurementQuality::STALE &&
         measurement.age_ms(UINT64_C(4294968200)) == 1000;
}

static_assert(TestInitialState(), "Initial state must be unavailable, not zero");
static_assert(TestValidValues(), "Zero and nonzero measurements must be valid");
static_assert(TestExplicitStates(), "Invalid and unavailable must stay distinct");
static_assert(TestExpiryAndRecovery(), "Expiry boundary and recovery must work");
static_assert(TestLongUptime(), "Age must work beyond 32-bit millis uptime");
