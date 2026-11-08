#include <unity.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <vector>

// Arduino interrupt macros must not collide with the sensor-neutral API.
#define RISING 0x01
#define FALLING 0x02
#include "../../src/sea_state.h"
#undef RISING
#undef FALLING
#include "../../src/n2k_receiver.h"
#include "../native_support/clock.h"

using namespace halmet;

namespace {

constexpr double kPi = 3.14159265358979323846;

double sine(uint64_t timestamp_ms, double height = 2.0,
            double period = 6.0) {
  return height / 2.0 *
         std::sin(2.0 * kPi * (timestamp_ms / 1000.0) / period);
}

template <typename Signal>
void feed(SeaStateCalculator& calculator, uint64_t begin, uint64_t end,
          Signal signal, bool irregular = false) {
  uint64_t t = begin;
  std::size_t index = 0;
  while (t <= end) {
    TEST_ASSERT_TRUE(calculator.add_sample({signal(t), t}) ==
                     SeaStateInputResult::ACCEPTED);
    t += irregular ? (index++ % 3 == 0 ? 70 : 115) : 100;
  }
}

void assert_valid(const SeaStateResult& result, uint64_t now_ms) {
  TEST_ASSERT_TRUE(result.status == SeaStateStatus::VALID);
  TEST_ASSERT_TRUE(result.wave_height_m.quality(now_ms) ==
                   MeasurementQuality::VALID);
  TEST_ASSERT_TRUE(result.significant_wave_height_m.quality(now_ms) ==
                   MeasurementQuality::VALID);
  TEST_ASSERT_TRUE(result.period_s.quality(now_ms) == MeasurementQuality::VALID);
}

void zero_signal() {
  SeaStateCalculator calculator;
  auto initial = calculator.result(0);
  TEST_ASSERT_TRUE(initial.status == SeaStateStatus::INSUFFICIENT_DATA);
  TEST_ASSERT_FALSE(initial.last_calculation_ms.has_value());
  feed(calculator, 0, 180000, [](uint64_t) { return 0.0; });
  const auto result = calculator.result(180000);
  TEST_ASSERT_EQUAL_UINT(0, result.wave_count);
  TEST_ASSERT_NULL(result.wave_height_m.value());
  TEST_ASSERT_NULL(result.significant_wave_height_m.value());
  TEST_ASSERT_TRUE(result.trend == SeaStateTrend::UNKNOWN);
}

void clean_sine_and_irregular_sampling() {
  for (bool irregular : {false, true}) {
    SeaStateCalculator calculator;
    feed(calculator, 0, 180000, [](uint64_t t) { return sine(t); }, irregular);
    const auto result = calculator.result(180000);
    assert_valid(result, 180000);
    TEST_ASSERT_DOUBLE_WITHIN(0.10, 2.0, *result.wave_height_m.value());
    TEST_ASSERT_DOUBLE_WITHIN(0.10, 2.0,
                            *result.significant_wave_height_m.value());
    TEST_ASSERT_DOUBLE_WITHIN(0.18, 6.0, *result.period_s.value());
    TEST_ASSERT_TRUE(result.wave_count >= 23 && result.wave_count <= 25);
    TEST_ASSERT_TRUE(result.last_calculation_ms.has_value());
    TEST_ASSERT_TRUE(result.wave_height_m.last_valid_update_ms() ==
                     result.last_calculation_ms);
  }
}

void offset_invariance() {
  SeaStateCalculator plain;
  SeaStateCalculator offset;
  feed(plain, 0, 180000, [](uint64_t t) { return sine(t); });
  feed(offset, 0, 180000, [](uint64_t t) { return 17.5 + sine(t); });
  const auto a = plain.result(180000);
  const auto b = offset.result(180000);
  assert_valid(b, 180000);
  TEST_ASSERT_DOUBLE_WITHIN(0.02, *a.wave_height_m.value(),
                          *b.wave_height_m.value());
  TEST_ASSERT_DOUBLE_WITHIN(0.02, *a.significant_wave_height_m.value(),
                          *b.significant_wave_height_m.value());
  TEST_ASSERT_DOUBLE_WITHIN(0.06, *a.period_s.value(), *b.period_s.value());
  TEST_ASSERT_EQUAL_UINT(a.wave_count, b.wave_count);
}

void slow_drift() {
  SeaStateCalculator calculator;
  feed(calculator, 0, 180000, [](uint64_t t) {
    return sine(t) + 3.0 + 0.001 * (t / 1000.0);
  });
  const auto result = calculator.result(180000);
  assert_valid(result, 180000);
  TEST_ASSERT_DOUBLE_WITHIN(0.10, 2.0, *result.wave_height_m.value());
  TEST_ASSERT_DOUBLE_WITHIN(0.10, 2.0,
                          *result.significant_wave_height_m.value());
  TEST_ASSERT_DOUBLE_WITHIN(0.18, 6.0, *result.period_s.value());
}

void noise_and_minimum_amplitude() {
  SeaStateCalculator noisy;
  feed(noisy, 0, 180000, [](uint64_t t) {
    return sine(t) + 0.015 * std::sin(2 * kPi * t / 370.0);
  });
  const auto result = noisy.result(180000);
  assert_valid(result, 180000);
  TEST_ASSERT_TRUE(result.wave_count >= 23 && result.wave_count <= 25);
  TEST_ASSERT_DOUBLE_WITHIN(0.10, 2.0,
                          *result.significant_wave_height_m.value());
  TEST_ASSERT_DOUBLE_WITHIN(0.18, 6.0, *result.period_s.value());
  SeaStateCalculator tiny;
  feed(tiny, 0, 180000, [](uint64_t t) { return sine(t, 0.04); });
  TEST_ASSERT_EQUAL_UINT(0, tiny.result(180000).wave_count);
  SeaStateCalculator below_height;
  feed(below_height, 0, 180000,
       [](uint64_t t) { return sine(t, 0.08); });
  TEST_ASSERT_EQUAL_UINT(0, below_height.result(180000).wave_count);
}

void isolated_spikes_and_period_outlier() {
  SeaStateCalculator clean;
  SeaStateCalculator spikes;
  feed(clean, 0, 240000, [](uint64_t t) { return sine(t); });
  feed(spikes, 0, 240000, [](uint64_t t) {
    if (t == 100000 || t == 180000) {
      return 1000.0;
    }
    if (t == 140000) {
      return -1000.0;
    }
    return sine(t);
  });
  const auto a = clean.result(240000);
  const auto b = spikes.result(240000);
  assert_valid(b, 240000);
  TEST_ASSERT_DOUBLE_WITHIN(0.05, *a.significant_wave_height_m.value(),
                          *b.significant_wave_height_m.value());
  TEST_ASSERT_DOUBLE_WITHIN(0.10, 6.0, *b.period_s.value());
  TEST_ASSERT_EQUAL_UINT(a.wave_count, b.wave_count);

  SeaStateCalculator period_outlier;
  feed(period_outlier, 0, 240000, [](uint64_t t) {
    if (t < 120000) {
      return sine(t);
    }
    if (t <= 138000) {
      return sine(t - 120000, 2.0, 18.0);
    }
    return sine(t - 138000);
  });
  const auto c = period_outlier.result(240000);
  assert_valid(c, 240000);
  TEST_ASSERT_DOUBLE_WITHIN(0.18, 6.0, *c.period_s.value());
  TEST_ASSERT_DOUBLE_WITHIN(0.10, 2.0,
                          *c.significant_wave_height_m.value());
}

void gap_discards_cycle_and_rebuilds() {
  SeaStateCalculator calculator;
  feed(calculator, 0, 150000, [](uint64_t t) { return sine(t); });
  assert_valid(calculator.result(150000), 150000);
  const auto last_calculation = calculator.result(150000).last_calculation_ms;
  const auto stale = calculator.result(152000);
  TEST_ASSERT_TRUE(stale.status == SeaStateStatus::STALE_INPUT);
  TEST_ASSERT_EQUAL_UINT(0, stale.wave_count);
  TEST_ASSERT_TRUE(stale.significant_wave_height_m.quality(152000) !=
                   MeasurementQuality::VALID);
  TEST_ASSERT_TRUE(stale.last_calculation_ms == last_calculation);
  TEST_ASSERT_TRUE(stale.input_age_ms == 2000);
  TEST_ASSERT_TRUE(calculator.add_sample({sine(155000), 155000}) ==
                   SeaStateInputResult::ACCEPTED);
  TEST_ASSERT_TRUE(calculator.result(155000).status == SeaStateStatus::REBUILDING);
  feed(calculator, 155100, 185000, [](uint64_t t) { return sine(t); });
  TEST_ASSERT_EQUAL_UINT(0, calculator.result(185000).wave_count);
  feed(calculator, 185100, 275000, [](uint64_t t) { return sine(t); });
  assert_valid(calculator.result(275000), 275000);

  SeaStateCalculator direct_gap;
  feed(direct_gap, 0, 150000, [](uint64_t t) { return sine(t); });
  direct_gap.add_sample({sine(152000), 152000});
  const auto rebuilding = direct_gap.result(152000);
  TEST_ASSERT_TRUE(rebuilding.status == SeaStateStatus::REBUILDING);
  TEST_ASSERT_EQUAL_UINT(0, rebuilding.wave_count);
}

void invalid_values_and_timestamps() {
  for (double invalid : {std::numeric_limits<double>::quiet_NaN(),
                         std::numeric_limits<double>::infinity(),
                         -std::numeric_limits<double>::infinity()}) {
    SeaStateCalculator calculator;
    feed(calculator, 0, 150000, [](uint64_t t) { return sine(t); });
    TEST_ASSERT_TRUE(calculator.add_sample({invalid, 150100}) ==
                     SeaStateInputResult::INVALID);
    const auto result = calculator.result(150100);
    TEST_ASSERT_TRUE(result.status == SeaStateStatus::INVALID_INPUT);
    TEST_ASSERT_EQUAL_UINT(0, result.wave_count);
    TEST_ASSERT_TRUE(result.significant_wave_height_m.quality(150100) ==
                     MeasurementQuality::INVALID);
    TEST_ASSERT_TRUE(calculator.add_sample({sine(150200), 150200}) ==
                     SeaStateInputResult::ACCEPTED);
    TEST_ASSERT_TRUE(calculator.result(150200).status == SeaStateStatus::REBUILDING);
  }
  for (auto quality : {MeasurementQuality::INVALID,
                        MeasurementQuality::UNAVAILABLE,
                        MeasurementQuality::STALE}) {
    SeaStateCalculator calculator;
    TEST_ASSERT_TRUE(calculator.add_sample({1.0, 0, quality}) !=
                     SeaStateInputResult::ACCEPTED);
    TEST_ASSERT_EQUAL_UINT(0, calculator.result(0).wave_count);
  }
  SeaStateCalculator calculator;
  calculator.add_sample({0, 100});
  TEST_ASSERT_TRUE(calculator.add_sample({1, 100}) == SeaStateInputResult::INVALID);
  TEST_ASSERT_TRUE(calculator.add_sample({1, 99}) == SeaStateInputResult::INVALID);
  TEST_ASSERT_TRUE(calculator.result(100).status == SeaStateStatus::INVALID_INPUT);
  calculator.add_sample({0, 200});
  TEST_ASSERT_TRUE(calculator.result(199).status == SeaStateStatus::INVALID_INPUT);
  TEST_ASSERT_TRUE(calculator.add_sample({0, 201}) == SeaStateInputResult::ACCEPTED);
}

void amplitude_window_and_exact_upper_third() {
  SeaStateCalculator calculator;
  feed(calculator, 0, 240000, [](uint64_t t) { return sine(t, 1.0); });
  auto result = calculator.result(240000);
  assert_valid(result, 240000);
  TEST_ASSERT_EQUAL_UINT(30, result.wave_count);
  TEST_ASSERT_DOUBLE_WITHIN(0.05, 1.0,
                          *result.significant_wave_height_m.value());
  feed(calculator, 240100, 276000, [](uint64_t t) { return sine(t, 3.0); });
  result = calculator.result(276000);
  TEST_ASSERT_TRUE(*result.significant_wave_height_m.value() > 1.5);
  TEST_ASSERT_TRUE(*result.significant_wave_height_m.value() < 2.5);
  feed(calculator, 276100, 480000, [](uint64_t t) { return sine(t, 3.0); });
  result = calculator.result(480000);
  TEST_ASSERT_DOUBLE_WITHIN(0.15, 3.0,
                          *result.significant_wave_height_m.value());
  feed(calculator, 480100, 720000, [](uint64_t t) { return sine(t, 1.0); });
  result = calculator.result(720000);
  TEST_ASSERT_DOUBLE_WITHIN(0.05, 1.0,
                          *result.significant_wave_height_m.value());

  SeaStateCalculator exact;
  std::array<double, SeaStateParameters::kWindowWaves> heights{};
  std::size_t count = 0;
  std::optional<uint64_t> last;
  for (uint64_t t = 0; t <= 160000; t += 100) {
    const double height = 1.0 + (t / 6000 % 4) * 0.3;
    exact.add_sample({sine(t, height), t});
    const auto snapshot = exact.result(t);
    if (snapshot.last_calculation_ms && snapshot.last_calculation_ms != last) {
      heights[count++] = *snapshot.wave_height_m.value();
      last = snapshot.last_calculation_ms;
      if (count >= SeaStateParameters::kMinimumWaves) {
        auto sorted = heights;
        std::sort(sorted.begin(), sorted.begin() + count);
        const std::size_t third = (count + 2) / 3;
        double expected = 0;
        for (std::size_t i = count - third; i < count; ++i) {
          expected += sorted[i] / third;
        }
        TEST_ASSERT_DOUBLE_WITHIN(1e-10, expected,
            *snapshot.significant_wave_height_m.value());
      }
    }
  }
  TEST_ASSERT_TRUE(count > 9 && count < heights.size());
}

void trends() {
  SeaStateCalculator calculator;
  feed(calculator, 0, 70000, [](uint64_t t) { return sine(t, 1.0); });
  TEST_ASSERT_TRUE(calculator.result(70000).trend == SeaStateTrend::UNKNOWN);
  feed(calculator, 70100, 240000, [](uint64_t t) { return sine(t, 1.0); });
  TEST_ASSERT_TRUE(calculator.result(240000).trend == SeaStateTrend::STABLE);
  bool rising = false;
  for (uint64_t t = 240100; t <= 360000; t += 100) {
    calculator.add_sample({sine(t, 3.0), t});
    rising = rising || calculator.result(t).trend == SeaStateTrend::INCREASING;
  }
  TEST_ASSERT_TRUE(rising);
  feed(calculator, 360100, 540000, [](uint64_t t) { return sine(t, 3.0); });
  TEST_ASSERT_TRUE(calculator.result(540000).trend == SeaStateTrend::STABLE);
  bool falling = false;
  for (uint64_t t = 540100; t <= 840000; t += 100) {
    calculator.add_sample({sine(t, 1.0), t});
    falling = falling || calculator.result(t).trend == SeaStateTrend::DECREASING;
  }
  TEST_ASSERT_TRUE(falling);
  calculator.tick(842000);
  TEST_ASSERT_TRUE(calculator.result(842000).trend == SeaStateTrend::UNKNOWN);
}

void insufficient_cycles_and_result_expiry() {
  SeaStateCalculator calculator;
  feed(calculator, 0, 60000, [](uint64_t t) { return sine(t); });
  auto result = calculator.result(60000);
  TEST_ASSERT_TRUE(result.wave_count > 0 && result.wave_count < 9);
  TEST_ASSERT_TRUE(result.wave_height_m.quality(60000) == MeasurementQuality::VALID);
  TEST_ASSERT_TRUE(result.significant_wave_height_m.quality(60000) !=
                   MeasurementQuality::VALID);
  TEST_ASSERT_TRUE(result.period_s.quality(60000) != MeasurementQuality::VALID);
  feed(calculator, 60100, 150000, [](uint64_t t) { return sine(t); });
  assert_valid(calculator.result(150000), 150000);
  feed(calculator, 150100, 240000, [](uint64_t) { return 0.0; });
  result = calculator.result(240000);
  TEST_ASSERT_TRUE(result.status == SeaStateStatus::INSUFFICIENT_DATA);
  TEST_ASSERT_TRUE(result.significant_wave_height_m.quality(240000) ==
                   MeasurementQuality::STALE);
  TEST_ASSERT_TRUE(result.period_s.quality(240000) == MeasurementQuality::STALE);
  TEST_ASSERT_TRUE(result.wave_height_m.quality(240000) == MeasurementQuality::STALE);
  TEST_ASSERT_TRUE(result.trend == SeaStateTrend::UNKNOWN);
  TEST_ASSERT_TRUE(result.input_age_ms == 0);
  feed(calculator, 240100, 480000, [](uint64_t) { return 0.0; });
  TEST_ASSERT_EQUAL_UINT(0, calculator.result(480000).wave_count);
}

void implausible_periods_and_undersampling() {
  for (double period : {1.0, 40.0}) {
    SeaStateCalculator calculator;
    feed(calculator, 0, 300000, [period](uint64_t t) {
      return sine(t, 2.0, period);
    });
    TEST_ASSERT_EQUAL_UINT(0, calculator.result(300000).wave_count);
  }
  SeaStateCalculator sparse;
  for (uint64_t t = 0; t <= 180000; t += 500) {
    sparse.add_sample({sine(t, 2.0, 2.5), t});
  }
  TEST_ASSERT_EQUAL_UINT(0, sparse.result(180000).wave_count);
}

void maximum_period_and_time_window() {
  SeaStateCalculator calculator;
  std::array<double, SeaStateParameters::kWindowWaves> heights{};
  std::array<uint64_t, SeaStateParameters::kWindowWaves> completions{};
  std::size_t count = 0;
  std::optional<uint64_t> last;
  for (uint64_t t = 0; t <= 960000; t += 100) {
    calculator.add_sample({sine(t, t < 450000 ? 3.0 : 1.0, 30.0), t});
    const auto snapshot = calculator.result(t);
    if (snapshot.last_calculation_ms && snapshot.last_calculation_ms != last) {
      heights[count] = *snapshot.wave_height_m.value();
      completions[count++] = *snapshot.last_calculation_ms;
      last = snapshot.last_calculation_ms;
    }
    std::size_t expired = 0;
    while (expired < count &&
           t - completions[expired] >= SeaStateParameters::kWindowAgeMs) {
      ++expired;
    }
    if (expired != 0) {
      std::move(heights.begin() + expired, heights.begin() + count,
                heights.begin());
      std::move(completions.begin() + expired, completions.begin() + count,
                completions.begin());
      count -= expired;
    }
    TEST_ASSERT_EQUAL_UINT(count, snapshot.wave_count);
    if (count >= SeaStateParameters::kMinimumWaves) {
      auto sorted = heights;
      std::sort(sorted.begin(), sorted.begin() + count);
      const std::size_t third = (count + 2) / 3;
      double expected = 0;
      for (std::size_t i = count - third; i < count; ++i) {
        expected += sorted[i] / third;
      }
      TEST_ASSERT_DOUBLE_WITHIN(1e-10, expected,
          *snapshot.significant_wave_height_m.value());
    }
  }
  const auto result = calculator.result(960000);
  assert_valid(result, 960000);
  TEST_ASSERT_DOUBLE_WITHIN(0.90, 30.0, *result.period_s.value());
  TEST_ASSERT_DOUBLE_WITHIN(0.05, 1.0,
                          *result.significant_wave_height_m.value());
  TEST_ASSERT_TRUE(result.wave_count >= 9 && result.wave_count <= 10);
}

void measurement_adapter_and_real_receiver() {
  SeaStateCalculator calculator;
  Measurement<double> heave(2000);
  TEST_ASSERT_TRUE(calculator.update(heave, 0) == SeaStateInputResult::UNAVAILABLE);
  heave.update(0.5, 100);
  TEST_ASSERT_TRUE(calculator.update(heave, 100) == SeaStateInputResult::ACCEPTED);
  TEST_ASSERT_TRUE(calculator.update(heave, 200) == SeaStateInputResult::UNCHANGED);
  TEST_ASSERT_TRUE(calculator.update(heave, 2100) == SeaStateInputResult::STALE);
  heave.update(0.2, 2200);
  TEST_ASSERT_TRUE(calculator.update(heave, 2200) == SeaStateInputResult::ACCEPTED);
  heave.mark_invalid();
  TEST_ASSERT_TRUE(calculator.update(heave, 2300) == SeaStateInputResult::INVALID);
  heave.update(0, 2500);
  TEST_ASSERT_TRUE(calculator.update(heave, 2400) == SeaStateInputResult::INVALID);
  heave.update(0, 2600);
  TEST_ASSERT_TRUE(calculator.update(heave, 2600) == SeaStateInputResult::ACCEPTED);

  N2kReceiver receiver;
  SeaStateCalculator integrated;
  tN2kMsg message;
  SetN2kAttitude(message, 1, 0, 0, 0);
  message.Source = 40;
  receiver.receive(message, 0);
  for (uint64_t t = 0; t <= 180000; t += 100) {
    SetN2kHeave(message, 1, sine(t));
    message.Source = 40;
    receiver.receive(message, t);
    TEST_ASSERT_TRUE(integrated.update(receiver.heave_m, t) ==
                     SeaStateInputResult::ACCEPTED);
    SetN2kHeave(message, 1, 1000);
    message.Source = 41;
    receiver.receive(message, t);
    TEST_ASSERT_TRUE(integrated.update(receiver.heave_m, t) ==
                     SeaStateInputResult::UNCHANGED);
  }
  const auto result = integrated.result(180000);
  assert_valid(result, 180000);
  TEST_ASSERT_DOUBLE_WITHIN(0.10, 2.0,
                          *result.significant_wave_height_m.value());
  SetN2kHeave(message, 1, N2kDoubleNA);
  message.Source = 40;
  receiver.receive(message, 180100);
  TEST_ASSERT_TRUE(integrated.update(receiver.heave_m, 180100) ==
                   SeaStateInputResult::INVALID);
  TEST_ASSERT_TRUE(integrated.result(180100).status == SeaStateStatus::INVALID_INPUT);
}

const char* voyage_status(SeaStateStatus status) {
  switch (status) {
    case SeaStateStatus::INSUFFICIENT_DATA: return "INSUFFICIENT_DATA";
    case SeaStateStatus::VALID: return "VALID";
    case SeaStateStatus::STALE_INPUT: return "STALE_INPUT";
    case SeaStateStatus::INVALID_INPUT: return "INVALID_INPUT";
    case SeaStateStatus::REBUILDING: return "REBUILDING";
  }
  return "UNRECOGNIZED";
}

const char* voyage_quality(MeasurementQuality quality) {
  switch (quality) {
    case MeasurementQuality::VALID: return "VALID";
    case MeasurementQuality::INVALID: return "INVALID";
    case MeasurementQuality::UNAVAILABLE: return "UNAVAILABLE";
    case MeasurementQuality::STALE: return "STALE";
  }
  return "UNRECOGNIZED";
}

const char* voyage_trend(SeaStateTrend trend) {
  switch (trend) {
    case SeaStateTrend::UNKNOWN: return "UNKNOWN";
    case SeaStateTrend::INCREASING: return "INCREASING";
    case SeaStateTrend::STABLE: return "STABLE";
    case SeaStateTrend::DECREASING: return "DECREASING";
  }
  return "UNRECOGNIZED";
}

const char* voyage_phase(uint64_t t) {
  if (t < 120000) return "calm";
  if (t < 300000) return "small_wave";
  if (t < 480000) return "rising";
  if (t < 720000) return "mixed";
  if (t < 840000) return "disturbed";
  if (t < 900000) return "gap";
  if (t < 1080000) return "declining";
  return "final_calm";
}

const char* voyage_number(const double* value, char (&buffer)[32]) {
  if (!value || !std::isfinite(*value)) {
    return "null";
  }
  std::snprintf(buffer, sizeof(buffer), "%.9g", *value);
  return buffer;
}

double voyage_heave(uint64_t timestamp_ms) {
  const double t = timestamp_ms / 1000.0;
  const double ramp_cycles = 90.0 * std::log(7.0 / 5.0);
  double height = 0.04;
  double cycles = t / 6.0;
  double secondary = 0;
  if (t >= 120.0 && t < 300.0) {
    height = 0.30;
    cycles = (t - 120.0) / 5.0;
  } else if (t >= 300.0 && t < 480.0) {
    const double progress = (t - 300.0) / 180.0;
    height = 0.30 + 0.60 * progress;
    // Integrate frequency: changing period must not introduce phase jumps.
    cycles = 36.0 + 90.0 * std::log((5.0 + 2.0 * progress) / 5.0);
  } else if (t >= 480.0 && t < 900.0) {
    height = 0.80;
    cycles = 36.0 + ramp_cycles + (t - 480.0) / 7.0;
    secondary = 0.125 * std::sin(2.0 * kPi * (t - 480.0) / 4.0);
  } else if (t >= 900.0 && t < 1080.0) {
    const double progress = (t - 900.0) / 180.0;
    height = 0.90 - 0.55 * progress;
    cycles = -90.0 * std::log((7.0 - 2.0 * progress) / 7.0);
  } else if (t >= 1080.0) {
    cycles = ramp_cycles + (t - 1080.0) / 6.0;
  }
  const bool mixed = t >= 480.0 && t < 840.0;
  const double noise = (mixed ? 0.010 : 0.003) *
                           std::sin(2.0 * kPi * t / 0.31) +
                       (mixed ? 0.006 : 0.0015) *
                           std::sin(2.0 * kPi * t / 0.73);
  const double offset = 1.75 + 0.0001 * t +
                        0.020 * std::sin(2.0 * kPi * t / 600.0);
  double spike = 0;
  if (timestamp_ms == 735000) spike = 3.5;
  if (timestamp_ms == 765000) spike = -4.0;
  if (timestamp_ms == 795000) spike = 5.0;
  if (timestamp_ms == 825000) spike = -6.0;
  return offset + height / 2.0 * std::sin(2.0 * kPi * cycles) +
         secondary + noise + spike;
}

struct VoyageMonitor {
  struct Wave {
    double height;
    uint64_t completed_ms;
  };

  std::vector<Wave> waves;
  std::optional<uint64_t> last_calculation;
  std::optional<uint64_t> trend_reference_ms;
  double trend_reference_hs = 0;
  SeaStateTrend expected_trend = SeaStateTrend::UNKNOWN;
  std::optional<SeaStateStatus> previous_status;
  SeaStateStatus status = SeaStateStatus::INSUFFICIENT_DATA;
  std::array<bool, 5> statuses{};
  std::array<bool, 4> trends{};
  std::array<double, 3> max_band_excess{};
  double max_hs_control_error = 0;
  std::size_t max_window = 0;
  std::size_t failures = 0;
  std::size_t transition_waves = 0;

  // Defer Unity's aborting assertion until the complete 1200 s are recorded.
  void require(bool condition, uint64_t t, const char* key,
               const char* expected, double actual) {
    if (condition) return;
    ++failures;
    if (failures <= 32) {
      char number[32];
      std::printf("{\"type\":\"violation\",\"time_ms\":%llu,"
                  "\"phase\":\"%s\",\"status\":\"%s\",\"check\":\"%s\","
                  "\"expected\":\"%s\",\"actual\":%s}\n",
                  static_cast<unsigned long long>(t), voyage_phase(t),
                  voyage_status(status), key, expected,
                  voyage_number(&actual, number));
    }
  }

  void inspect(const SeaStateResult& result, uint64_t t) {
    status = result.status;
    statuses[static_cast<std::size_t>(status)] = true;
    trends[static_cast<std::size_t>(result.trend)] = true;
    if (!previous_status || *previous_status != status) {
      std::printf("{\"type\":\"status_change\",\"time_ms\":%llu,"
                  "\"status\":\"%s\"}\n",
                  static_cast<unsigned long long>(t), voyage_status(status));
      previous_status = status;
    }
    for (const auto* measurement : {&result.wave_height_m,
                                    &result.significant_wave_height_m,
                                    &result.period_s}) {
      const double* value = measurement->value();
      require(!value || (std::isfinite(*value) && *value >= 0), t,
              "finite_nonnegative_output", "finite and >=0",
              value ? *value : 0);
    }
    if (result.period_s.quality(t) == MeasurementQuality::VALID) {
      const double* period = result.period_s.value();
      require(period && *period >= 2.0 && *period <= 30.0, t,
              "period_limits", "2..30 s", period ? *period : 0);
    }
    if (status == SeaStateStatus::STALE_INPUT ||
        status == SeaStateStatus::INVALID_INPUT) {
      waves.clear();
    }
    const bool new_wave = result.last_calculation_ms &&
                         result.last_calculation_ms != last_calculation;
    if (new_wave) {
      require(*result.last_calculation_ms <= t &&
                  (!last_calculation ||
                   *result.last_calculation_ms > *last_calculation),
              t, "calculation_timestamp", "monotonic, not future",
              static_cast<double>(*result.last_calculation_ms));
      require(result.wave_height_m.quality(t) == MeasurementQuality::VALID &&
                  result.wave_height_m.value(),
              t, "completed_wave_quality", "VALID", 0);
      if (result.wave_height_m.value() &&
          std::isfinite(*result.wave_height_m.value())) {
        waves.push_back({*result.wave_height_m.value(),
                         *result.last_calculation_ms});
      }
      last_calculation = result.last_calculation_ms;
      require(t > 120000, t, "initial_calm_wave", "no complete wave", 1);
      if (t > 1080000) {
        ++transition_waves;
        require(transition_waves <= 1 && t <= 1112000, t,
                "pure_calm_wave", "at most one boundary cycle, no pure calm wave",
                static_cast<double>(transition_waves));
      }
    }
    waves.erase(std::remove_if(waves.begin(), waves.end(),
                              [t](const Wave& wave) {
                                return t >= wave.completed_ms &&
                                       t - wave.completed_ms >= 300000;
                              }), waves.end());
    if (waves.size() > 30) {
      waves.erase(waves.begin(), waves.begin() + (waves.size() - 30));
    }
    max_window = std::max(max_window, result.wave_count);
    require(result.wave_count <= 30 && result.wave_count == waves.size(), t,
            "window_count", "reconstructed window, <=30",
            static_cast<double>(result.wave_count));
    const bool recent = result.last_calculation_ms &&
                        *result.last_calculation_ms <= t &&
                        t - *result.last_calculation_ms < 60000;
    const bool statistics_valid = waves.size() >= 9 && recent &&
                                  status != SeaStateStatus::STALE_INPUT &&
                                  status != SeaStateStatus::INVALID_INPUT;
    for (const auto* measurement : {&result.significant_wave_height_m,
                                    &result.period_s}) {
      require((measurement->quality(t) == MeasurementQuality::VALID) ==
                  statistics_valid,
              t, "statistics_validity", ">=9 complete recent waves",
              static_cast<double>(waves.size()));
    }
    if (!statistics_valid) {
      trend_reference_ms.reset();
      expected_trend = SeaStateTrend::UNKNOWN;
    } else {
      std::vector<double> heights;
      for (const auto& wave : waves) heights.push_back(wave.height);
      std::sort(heights.begin(), heights.end(), std::greater<double>());
      const std::size_t upper_count = (heights.size() + 2) / 3;
      double sum = 0;
      for (std::size_t i = 0; i < upper_count; ++i) sum += heights[i];
      const double expected_hs = sum / upper_count;
      const double* hs = result.significant_wave_height_m.value();
      require(hs && std::isfinite(*hs), t, "hs_present", "finite Hs", 0);
      if (hs && std::isfinite(*hs)) {
        const double error = std::abs(*hs - expected_hs);
        max_hs_control_error = std::max(max_hs_control_error, error);
        require(error <= 1e-9, t, "hs_upper_third", "absolute error <=1e-9 m",
                error);
      }
      if (new_wave) {
        if (!trend_reference_ms) {
          trend_reference_ms = *result.last_calculation_ms;
          trend_reference_hs = expected_hs;
          expected_trend = SeaStateTrend::UNKNOWN;
        } else if (*result.last_calculation_ms - *trend_reference_ms >= 60000) {
          const double change = expected_hs - trend_reference_hs;
          const double threshold = std::max(0.10, 0.10 * trend_reference_hs);
          expected_trend = std::abs(change) <= threshold ? SeaStateTrend::STABLE
              : change > 0 ? SeaStateTrend::INCREASING
                           : SeaStateTrend::DECREASING;
          std::printf("{\"type\":\"trend_reference\",\"time_ms\":%llu,"
                      "\"reference_time_ms\":%llu,\"reference_hs_m\":%.9g,"
                      "\"hs_m\":%.9g,\"change_m\":%.9g,\"threshold_m\":%.9g,"
                      "\"expected_trend\":\"%s\"}\n",
                      static_cast<unsigned long long>(*result.last_calculation_ms),
                      static_cast<unsigned long long>(*trend_reference_ms),
                      trend_reference_hs, expected_hs, change, threshold,
                      voyage_trend(expected_trend));
          trend_reference_ms = *result.last_calculation_ms;
          trend_reference_hs = expected_hs;
        }
      }
    }
    require(result.trend == expected_trend, t, "trend_time_and_validity",
            voyage_trend(expected_trend), static_cast<double>(result.trend));
  }

  void checkpoint(const SeaStateResult& result, uint64_t t, const char* label) {
    char height[32], hs[32], period[32], age[32];
    const char* age_text = "null";
    if (result.last_calculation_ms && *result.last_calculation_ms <= t) {
      std::snprintf(age, sizeof(age), "%llu",
                    static_cast<unsigned long long>(
                        t - *result.last_calculation_ms));
      age_text = age;
    }
    std::printf("{\"type\":\"checkpoint\",\"label\":\"%s\","
                "\"time_ms\":%llu,\"status\":\"%s\",\"height_m\":%s,"
                "\"height_quality\":\"%s\",\"hs_m\":%s,\"hs_quality\":\"%s\","
                "\"period_s\":%s,\"period_quality\":\"%s\",\"trend\":\"%s\","
                "\"result_age_ms\":%s,\"wave_count\":%zu}\n",
                label, static_cast<unsigned long long>(t), voyage_status(status),
                voyage_number(result.wave_height_m.value(), height),
                voyage_quality(result.wave_height_m.quality(t)),
                voyage_number(result.significant_wave_height_m.value(), hs),
                voyage_quality(result.significant_wave_height_m.quality(t)),
                voyage_number(result.period_s.value(), period),
                voyage_quality(result.period_s.quality(t)),
                voyage_trend(result.trend), age_text, result.wave_count);
  }

  void range(const Measurement<double>& measurement, uint64_t t,
             double low, double high, std::size_t metric) {
    const char* keys[] = {"height_band_m", "hs_band_m", "period_band_s"};
    const double* value = measurement.value();
    require(measurement.quality(t) == MeasurementQuality::VALID && value, t,
            keys[metric], "VALID finite value",
            static_cast<double>(measurement.quality(t)));
    if (!value || !std::isfinite(*value)) return;
    const double excess = std::max({0.0, low - *value, *value - high});
    max_band_excess[metric] = std::max(max_band_excess[metric], excess);
    char expected[64];
    std::snprintf(expected, sizeof(expected), "%.3f..%.3f", low, high);
    require(*value >= low && *value <= high, t, keys[metric], expected, *value);
  }

  void bands(const SeaStateResult& result, uint64_t t,
             double height_low, double height_high, double hs_low,
             double hs_high, double period_low, double period_high) {
    require(status == SeaStateStatus::VALID, t, "checkpoint_status", "VALID",
            static_cast<double>(status));
    range(result.wave_height_m, t, height_low, height_high, 0);
    range(result.significant_wave_height_m, t, hs_low, hs_high, 1);
    range(result.period_s, t, period_low, period_high, 2);
  }

  void unavailable(const SeaStateResult& result, uint64_t t) {
    for (const auto* measurement : {&result.wave_height_m,
                                    &result.significant_wave_height_m,
                                    &result.period_s}) {
      require(measurement->quality(t) != MeasurementQuality::VALID, t,
              "unavailable_estimate", "not VALID",
              static_cast<double>(measurement->quality(t)));
    }
    require(result.trend == SeaStateTrend::UNKNOWN, t,
            "unavailable_trend", "UNKNOWN", static_cast<double>(result.trend));
  }
};

void twenty_minute_voyage() {
  constexpr uint64_t duration_ms = 1200000;
  const std::array<uint64_t, 18> fixed_times{
      60000, 75000, 90000, 91000, 120000, 300000, 480000, 720000,
      735000, 765000, 795000, 825000, 839900, 840000,
      900000, 1020000, 1080000, duration_ms};
  const std::array<uint64_t, 8> jitter{85, 110, 95, 120, 80, 105, 115, 90};
  const std::array<uint64_t, 10> disturbed_jitter{
      60, 140, 80, 190, 50, 110, 170, 90, 70, 40};
  SeaStateCalculator calculator;
  VoyageMonitor monitor;
  std::size_t index = 0, accepted_samples = 0, omitted_samples = 0;
  std::size_t invalid_samples = 0;
  uint64_t largest_short_interval_ms = 0, largest_interval_ms = 0;
  std::optional<uint64_t> last_regular_input;
  std::optional<uint64_t> last_accepted_input;
  std::optional<uint64_t> stale_threshold_ms;
  bool before_stale_checked = false, after_stale_checked = false;
  uint64_t t = 0;
  while (true) {
    const bool gap = t >= 840000 && t < 900000;
    const bool short_gap = (t >= 210000 && t < 210700) ||
                           (t >= 560000 && t < 560900) ||
                           (t >= 755000 && t < 756200) ||
                           (t >= 812000 && t < 813500);
    const bool omitted = index != 0 && index % 137 == 0 &&
                         !std::binary_search(fixed_times.begin(),
                                             fixed_times.end(), t);
    if (gap && !stale_threshold_ms) {
      monitor.require(last_accepted_input.has_value(), t,
                      "pre_gap_accepted_input", "accepted input timestamp", 0);
      if (last_accepted_input) {
        stale_threshold_ms = *last_accepted_input + 2000;
      }
    }
    // Insert age checks between scheduled ticks without feeding new samples.
    if (gap && stale_threshold_ms && !before_stale_checked &&
        t >= *stale_threshold_ms - 1) {
      const uint64_t check_ms = *stale_threshold_ms - 1;
      const auto before = calculator.result(check_ms);
      monitor.inspect(before, check_ms);
      monitor.checkpoint(before, check_ms, "immediately_before_stale");
      monitor.require(before.status != SeaStateStatus::STALE_INPUT &&
                          before.input_age_ms == 1999,
                      check_ms, "before_stale_boundary",
                      "not STALE_INPUT, input age 1999 ms",
                      static_cast<double>(before.status));
      monitor.bands(before, check_ms, 0.35, 1.30, 0.65, 1.25, 5.0, 9.0);
      monitor.require(before.trend == SeaStateTrend::STABLE, check_ms,
                      "disturbed_trend", "STABLE", static_cast<double>(before.trend));
      before_stale_checked = true;
    }
    if (gap && stale_threshold_ms && !after_stale_checked &&
        t >= *stale_threshold_ms + 1) {
      const uint64_t check_ms = *stale_threshold_ms + 1;
      const auto after = calculator.result(check_ms);
      monitor.inspect(after, check_ms);
      monitor.checkpoint(after, check_ms, "immediately_after_stale");
      monitor.require(after.status == SeaStateStatus::STALE_INPUT &&
                          after.input_age_ms == 2001 && after.wave_count == 0,
                      check_ms, "after_stale_boundary",
                      "STALE_INPUT, input age 2001 ms, empty window",
                      static_cast<double>(after.wave_count));
      monitor.unavailable(after, check_ms);
      after_stale_checked = true;
    }
    if (t == 900000) {
      const auto stale = calculator.result(t);
      monitor.inspect(stale, t);
      monitor.checkpoint(stale, t, "after_gap_before_first_input");
      monitor.unavailable(stale, t);
      monitor.require(stale.status == SeaStateStatus::STALE_INPUT &&
                          stale.wave_count == 0,
                      t, "gap_window_reset", "STALE_INPUT, empty window",
                      static_cast<double>(stale.wave_count));
    }
    if (!gap && !short_gap && !omitted) {
      if (last_regular_input) {
        monitor.require(t > *last_regular_input, t, "regular_timestamp",
                        "strictly monotonic", static_cast<double>(t));
        const uint64_t interval = t - *last_regular_input;
        largest_interval_ms = std::max(largest_interval_ms, interval);
        if (interval < 2000) {
          largest_short_interval_ms = std::max(largest_short_interval_ms, interval);
        }
      }
      last_regular_input = t;
      double heave = voyage_heave(t);
      if (t == 60000) heave = std::numeric_limits<double>::quiet_NaN();
      if (t == 75000) heave = std::numeric_limits<double>::infinity();
      const auto input_result = calculator.add_sample({heave, t});
      monitor.inspect(calculator.result(t), t);
      const bool invalid = t == 60000 || t == 75000;
      monitor.require(input_result == (invalid ? SeaStateInputResult::INVALID
                                               : SeaStateInputResult::ACCEPTED),
                      t, "input_result", invalid ? "INVALID" : "ACCEPTED",
                      static_cast<double>(input_result));
      if (input_result == SeaStateInputResult::ACCEPTED) {
        last_accepted_input = t;
        ++accepted_samples;
      }
      if (invalid) ++invalid_samples;
      if (t == 90000 || t == 91000) {
        const auto before = calculator.result(t).last_calculation_ms;
        const uint64_t invalid_time = t == 90000 ? t : t - 1;
        const auto rejected = calculator.add_sample({42.0, invalid_time});
        const auto after = calculator.result(t);
        monitor.inspect(after, t);
        monitor.require(rejected == SeaStateInputResult::INVALID &&
                            after.status == SeaStateStatus::INVALID_INPUT &&
                            after.wave_count == 0 &&
                            after.last_calculation_ms == before,
                        t, "invalid_timestamp_rejection",
                        "INVALID_INPUT, no completed wave", static_cast<double>(rejected));
        ++invalid_samples;
      }
      if (t == 60000 || t == 75000 || t == 90000 || t == 91000) {
        const auto invalid_result = calculator.result(t);
        monitor.unavailable(invalid_result, t);
        monitor.require(invalid_result.status == SeaStateStatus::INVALID_INPUT &&
                            invalid_result.wave_count == 0 &&
                            !invalid_result.last_calculation_ms,
                        t, "invalid_values_not_waves", "INVALID_INPUT, no wave",
                        static_cast<double>(invalid_result.wave_count));
        monitor.checkpoint(invalid_result, t, "invalid_probe");
      }
    } else if (!gap) {
      ++omitted_samples;
    }
    const auto result = calculator.result(t);
    monitor.inspect(result, t);
    if (!gap && t != 60000 && t != 75000 && t != 90000 && t != 91000) {
      monitor.require(result.status != SeaStateStatus::STALE_INPUT, t,
                      "short_dropout", "not STALE_INPUT", static_cast<double>(result.status));
    }
    if (gap && stale_threshold_ms && t >= *stale_threshold_ms) {
      monitor.require(result.status == SeaStateStatus::STALE_INPUT &&
                          result.wave_count == 0,
                      t, "stale_clears_window", "STALE_INPUT, empty window",
                      static_cast<double>(result.wave_count));
      monitor.unavailable(result, t);
    }
    if (t == 120000 || t == 300000 || t == 480000 || t == 720000 ||
        t == 840000 || t == 900000 ||
        t == 1020000 || t == 1080000 || t == duration_ms) {
      const char* label = t == 900000 ? "first_input_after_gap" : "phase_end";
      monitor.checkpoint(result, t, label);
    }
    if (t == 120000) {
      monitor.unavailable(result, t);
      monitor.require(result.wave_count == 0 &&
                          (result.status == SeaStateStatus::REBUILDING ||
                           result.status == SeaStateStatus::INSUFFICIENT_DATA),
                      t, "calm_checkpoint", "building, no waves", result.wave_count);
    } else if (t == 300000) {
      monitor.bands(result, t, 0.25, 0.35, 0.25, 0.35, 4.7, 5.3);
      monitor.require(result.trend == SeaStateTrend::STABLE, t,
                      "small_wave_trend", "STABLE", static_cast<double>(result.trend));
    } else if (t == 480000) {
      monitor.bands(result, t, 0.75, 1.00, 0.60, 1.00, 5.5, 7.3);
      monitor.require(result.trend == SeaStateTrend::INCREASING, t,
                      "rising_trend", "INCREASING", static_cast<double>(result.trend));
    } else if (t == 720000) {
      monitor.bands(result, t, 0.45, 1.15, 0.70, 1.15, 5.0, 8.5);
      monitor.require(result.trend == SeaStateTrend::STABLE, t,
                      "mixed_trend", "STABLE", static_cast<double>(result.trend));
    } else if (t == 840000) {
      monitor.bands(result, t, 0.35, 1.30, 0.65, 1.25, 5.0, 9.0);
      monitor.require(result.trend == SeaStateTrend::STABLE, t,
                      "disturbed_trend", "STABLE", static_cast<double>(result.trend));
    } else if (t == 900000) {
      monitor.unavailable(result, t);
      monitor.require(result.status == SeaStateStatus::REBUILDING &&
                          result.wave_count == 0,
                      t, "rebuild_checkpoint", "REBUILDING, empty window",
                      static_cast<double>(result.wave_count));
    } else if (t == 1020000) {
      monitor.bands(result, t, 0.45, 0.75, 0.55, 0.90, 5.0, 7.3);
    } else if (t == 1080000) {
      monitor.bands(result, t, 0.25, 0.50, 0.45, 0.85, 4.7, 7.0);
      monitor.require(result.trend == SeaStateTrend::STABLE, t, "declining_trend",
                      "STABLE", static_cast<double>(result.trend));
    } else if (t == duration_ms) {
      monitor.unavailable(result, t);
      monitor.require(result.status == SeaStateStatus::INSUFFICIENT_DATA &&
                          result.last_calculation_ms &&
                          t - *result.last_calculation_ms >= 60000,
                      t, "result_expiry", "expired while input stays fresh",
                      result.input_age_ms ? static_cast<double>(*result.input_age_ms) : 0);
    }
    if (t == duration_ms) break;
    const uint64_t interval = t >= 720000 && t < 840000
        ? disturbed_jitter[index % disturbed_jitter.size()]
        : jitter[index % jitter.size()];
    uint64_t next = std::min(t + interval, duration_ms);
    const auto fixed = std::upper_bound(fixed_times.begin(), fixed_times.end(), t);
    if (fixed != fixed_times.end()) next = std::min(next, *fixed);
    t = next;
    ++index;
  }
  monitor.require(t == duration_ms && invalid_samples == 4 &&
                      before_stale_checked && after_stale_checked &&
                      omitted_samples > 0 && largest_short_interval_ms > 500 &&
                      largest_interval_ms > 2000,
                  t, "dataset_contract",
                  "1200 s, four invalid probes, dropouts, both STALE edge checks",
                  static_cast<double>(t));
  std::printf("{\"type\":\"coverage\",\"individual_cycle_period_median\":"
              "\"not directly observable\",\"internal_cycle_boundaries\":"
              "\"not directly observable\",\"hs_upper_third\":"
              "\"independently checked from published complete wave heights\"}\n");
  std::printf("{\"type\":\"summary\",\"duration_ms\":%llu,"
              "\"nominal_hz\":10,\"accepted_samples\":%zu,"
              "\"omitted_samples\":%zu,\"invalid_samples\":%zu,"
              "\"largest_short_interval_ms\":%llu,\"largest_interval_ms\":%llu,"
              "\"max_window\":%zu,\"transition_waves\":%zu,"
              "\"max_height_band_excess_m\":%.9g,\"max_hs_band_excess_m\":%.9g,"
              "\"max_period_band_excess_s\":%.9g,\"max_hs_control_error_m\":%.9g,"
              "\"failures\":%zu}\n",
              static_cast<unsigned long long>(t), accepted_samples,
              omitted_samples, invalid_samples,
              static_cast<unsigned long long>(largest_short_interval_ms),
              static_cast<unsigned long long>(largest_interval_ms),
              monitor.max_window, monitor.transition_waves,
              monitor.max_band_excess[0], monitor.max_band_excess[1],
              monitor.max_band_excess[2], monitor.max_hs_control_error,
              monitor.failures);
  TEST_ASSERT_EQUAL_UINT64_MESSAGE(0, monitor.failures,
                                 "20-minute voyage failed; see JSONL diagnostics");
}

void pronounced_decreasing_trend() {
  SeaStateCalculator calculator;
  feed(calculator, 0, 300000, [](uint64_t t) { return sine(t, 2.0); });
  const auto reference = calculator.result(300000);
  assert_valid(reference, 300000);
  const auto reference_ms =
      reference.significant_wave_height_m.last_valid_update_ms();
  TEST_ASSERT_TRUE(reference_ms.has_value());
  TEST_ASSERT_NOT_NULL(reference.significant_wave_height_m.value());
  const double reference_hs = *reference.significant_wave_height_m.value();

  std::optional<SeaStateResult> decreasing;
  uint64_t observed_ms = 0;
  for (uint64_t t = 300100; t <= 600000; t += 100) {
    TEST_ASSERT_TRUE(calculator.add_sample({sine(t, 0.6), t}) ==
                     SeaStateInputResult::ACCEPTED);
    const auto result = calculator.result(t);
    if (result.trend != SeaStateTrend::DECREASING) continue;
    assert_valid(result, t);
    const auto hs_ms = result.significant_wave_height_m.last_valid_update_ms();
    TEST_ASSERT_TRUE(hs_ms.has_value());
    TEST_ASSERT_NOT_NULL(result.significant_wave_height_m.value());
    const double drop = reference_hs - *result.significant_wave_height_m.value();
    if (*hs_ms >= *reference_ms + 60000 &&
        drop > 0.10 && drop > 0.10 * reference_hs) {
      decreasing = result;
      observed_ms = t;
      break;
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(decreasing.has_value(),
                          "No valid, clearly decreasing Hs pair >=60 s apart");
  assert_valid(*decreasing, observed_ms);
  const uint64_t decreasing_ms =
      *decreasing->significant_wave_height_m.last_valid_update_ms();
  const double decreasing_hs = *decreasing->significant_wave_height_m.value();
  const double drop = reference_hs - decreasing_hs;
  TEST_ASSERT_TRUE(decreasing_ms - *reference_ms >= 60000);
  TEST_ASSERT_TRUE(drop > 0.10);
  TEST_ASSERT_TRUE(drop > 0.10 * reference_hs);
  TEST_ASSERT_TRUE(decreasing->trend == SeaStateTrend::DECREASING);
  std::printf("{\"type\":\"decreasing_trend_case\",\"reference_time_ms\":%llu,"
              "\"time_ms\":%llu,\"reference_hs_m\":%.9g,\"hs_m\":%.9g,"
              "\"drop_m\":%.9g,\"drop_fraction\":%.9g,\"trend\":\"DECREASING\"}\n",
              static_cast<unsigned long long>(*reference_ms),
              static_cast<unsigned long long>(decreasing_ms),
              reference_hs, decreasing_hs, drop, drop / reference_hs);
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(zero_signal);
  RUN_TEST(clean_sine_and_irregular_sampling);
  RUN_TEST(offset_invariance);
  RUN_TEST(slow_drift);
  RUN_TEST(noise_and_minimum_amplitude);
  RUN_TEST(isolated_spikes_and_period_outlier);
  RUN_TEST(gap_discards_cycle_and_rebuilds);
  RUN_TEST(invalid_values_and_timestamps);
  RUN_TEST(amplitude_window_and_exact_upper_third);
  RUN_TEST(trends);
  RUN_TEST(insufficient_cycles_and_result_expiry);
  RUN_TEST(implausible_periods_and_undersampling);
  RUN_TEST(maximum_period_and_time_window);
  RUN_TEST(measurement_adapter_and_real_receiver);
  RUN_TEST(twenty_minute_voyage);
  RUN_TEST(pronounced_decreasing_trend);
  return UNITY_END();
}
