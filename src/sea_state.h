#ifndef HALMET_SRC_SEA_STATE_H_
#define HALMET_SRC_SEA_STATE_H_

#include <array>
#include <cstddef>

#include "measurement.h"

namespace halmet {

struct SeaStateParameters {
  static constexpr double kOffsetTimeConstantS = 30.0;
  static constexpr uint64_t kWarmupMs = 30000;
  static constexpr double kCrossingHysteresisM = 0.025;
  static constexpr double kMinimumWaveHeightM = 0.10;
  static constexpr double kMinimumPeriodS = 2.0;
  static constexpr double kMaximumPeriodS = 30.0;
  static constexpr double kPeriodTimeResolutionS = 0.001;
  static constexpr std::size_t kMinimumCycleSamples = 8;
  // Nine waves provide at least three waves in the upper third.
  static constexpr std::size_t kMinimumWaves = 9;
  static constexpr std::size_t kWindowWaves = 30;
  static constexpr uint64_t kWindowAgeMs = 300000;
  static constexpr uint64_t kInputTimeoutMs = 2000;
  // Two maximum-length periods without a new wave expire the estimates.
  static constexpr uint64_t kResultTimeoutMs = 60000;
  static constexpr uint64_t kTrendIntervalMs = 60000;
  static constexpr double kTrendAbsoluteThresholdM = 0.10;
  static constexpr double kTrendRelativeThreshold = 0.10;
};

enum class SeaStateStatus {
  INSUFFICIENT_DATA,
  VALID,
  STALE_INPUT,
  INVALID_INPUT,
  REBUILDING
};

enum class SeaStateTrend { UNKNOWN, INCREASING, STABLE, DECREASING };
enum class SeaStateInputResult { ACCEPTED, UNCHANGED, UNAVAILABLE, STALE, INVALID };

struct HeaveSample {
  double heave_m;
  uint64_t timestamp_ms;
  MeasurementQuality quality = MeasurementQuality::VALID;
};

struct SeaStateResult {
  Measurement<double> wave_height_m{SeaStateParameters::kResultTimeoutMs};
  Measurement<double> significant_wave_height_m{
      SeaStateParameters::kResultTimeoutMs};
  Measurement<double> period_s{SeaStateParameters::kResultTimeoutMs};
  SeaStateTrend trend = SeaStateTrend::UNKNOWN;
  SeaStateStatus status = SeaStateStatus::INSUFFICIENT_DATA;
  std::size_t wave_count = 0;
  std::optional<uint64_t> last_calculation_ms;
  std::optional<uint64_t> input_age_ms;
};

class SeaStateCalculator {
 public:
  SeaStateInputResult add_sample(const HeaveSample& sample);
  SeaStateInputResult update(const Measurement<double>& heave, uint64_t now_ms);
  void tick(uint64_t now_ms);
  SeaStateResult result(uint64_t now_ms);

 private:
  struct Wave {
    double height_m;
    double period_s;
    uint64_t completed_ms;
  };

  void interrupt(SeaStateStatus status);
  bool filter_sample(const HeaveSample& sample);
  bool process_filtered(double heave, uint64_t timestamp_ms);
  void record_wave(double height, double period, uint64_t completed_ms);
  void update_statistics(uint64_t completed_ms);
  void prune_window(uint64_t now_ms);
  void refresh_status(uint64_t now_ms);

  SeaStateResult output_;
  std::optional<uint64_t> last_input_ms_;
  std::optional<uint64_t> last_now_ms_;
  bool rebuilding_ = false;
  std::array<HeaveSample, 3> raw_{};
  std::size_t raw_count_ = 0;
  bool filter_initialized_ = false;
  double offset_m_ = 0;
  uint64_t filter_start_ms_ = 0;
  uint64_t filter_previous_ms_ = 0;
  bool previous_initialized_ = false;
  double previous_heave_ = 0;
  uint64_t previous_ms_ = 0;
  bool crossing_armed_ = false;
  std::optional<uint64_t> upward_crossing_ms_;
  std::optional<uint64_t> cycle_start_ms_;
  double cycle_max_m_ = 0;
  double cycle_min_m_ = 0;
  std::size_t cycle_samples_ = 0;
  std::array<Wave, SeaStateParameters::kWindowWaves> waves_{};
  std::size_t wave_count_ = 0;
  std::optional<uint64_t> trend_reference_ms_;
  double trend_reference_hs_m_ = 0;
};

}  // namespace halmet

#endif
