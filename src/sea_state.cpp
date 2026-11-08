#include "sea_state.h"

#include <algorithm>
#include <cmath>

namespace halmet {

void SeaStateCalculator::interrupt(SeaStateStatus status) {
  rebuilding_ = true;
  raw_count_ = 0;
  filter_initialized_ = false;
  previous_initialized_ = false;
  crossing_armed_ = false;
  upward_crossing_ms_.reset();
  cycle_start_ms_.reset();
  wave_count_ = 0;
  trend_reference_ms_.reset();
  output_.trend = SeaStateTrend::UNKNOWN;
  output_.status = status;
  output_.wave_count = 0;
  for (auto* measurement : {&output_.wave_height_m,
                            &output_.significant_wave_height_m,
                            &output_.period_s}) {
    if (status == SeaStateStatus::INVALID_INPUT) {
      measurement->mark_invalid();
    } else {
      measurement->mark_unavailable();
    }
  }
}

SeaStateInputResult SeaStateCalculator::add_sample(const HeaveSample& sample) {
  if ((last_input_ms_ && sample.timestamp_ms <= *last_input_ms_) ||
      (last_now_ms_ && sample.timestamp_ms < *last_now_ms_)) {
    interrupt(SeaStateStatus::INVALID_INPUT);
    return SeaStateInputResult::INVALID;
  }
  tick(sample.timestamp_ms);
  if (sample.quality == MeasurementQuality::STALE) {
    interrupt(SeaStateStatus::STALE_INPUT);
    return SeaStateInputResult::STALE;
  }
  if (sample.quality != MeasurementQuality::VALID ||
      !std::isfinite(sample.heave_m)) {
    interrupt(SeaStateStatus::INVALID_INPUT);
    return SeaStateInputResult::INVALID;
  }

  last_input_ms_ = sample.timestamp_ms;
  output_.status = rebuilding_ ? SeaStateStatus::REBUILDING
                               : SeaStateStatus::INSUFFICIENT_DATA;
  if (!filter_sample(sample)) {
    interrupt(SeaStateStatus::INVALID_INPUT);
    return SeaStateInputResult::INVALID;
  }
  refresh_status(sample.timestamp_ms);
  return SeaStateInputResult::ACCEPTED;
}

SeaStateInputResult SeaStateCalculator::update(
    const Measurement<double>& heave, uint64_t now_ms) {
  const auto timestamp = heave.last_valid_update_ms();
  if ((last_now_ms_ && now_ms < *last_now_ms_) ||
      (timestamp && *timestamp > now_ms)) {
    interrupt(SeaStateStatus::INVALID_INPUT);
    return SeaStateInputResult::INVALID;
  }
  const auto quality = heave.quality(now_ms);
  if (quality == MeasurementQuality::UNAVAILABLE) {
    tick(now_ms);
    if (last_input_ms_) {
      interrupt(SeaStateStatus::INVALID_INPUT);
    }
    return SeaStateInputResult::UNAVAILABLE;
  }
  if (quality != MeasurementQuality::VALID) {
    tick(now_ms);
    interrupt(quality == MeasurementQuality::STALE
                  ? SeaStateStatus::STALE_INPUT
                  : SeaStateStatus::INVALID_INPUT);
    return quality == MeasurementQuality::STALE ? SeaStateInputResult::STALE
                                               : SeaStateInputResult::INVALID;
  }
  if (timestamp && last_input_ms_ && *timestamp == *last_input_ms_) {
    tick(now_ms);
    return SeaStateInputResult::UNCHANGED;
  }
  if (!timestamp || !heave.value()) {
    interrupt(SeaStateStatus::INVALID_INPUT);
    return SeaStateInputResult::INVALID;
  }
  const auto accepted = add_sample({*heave.value(), *timestamp, quality});
  tick(now_ms);
  return accepted;
}

bool SeaStateCalculator::filter_sample(const HeaveSample& sample) {
  if (raw_count_ < raw_.size()) {
    raw_[raw_count_++] = sample;
  } else {
    raw_[0] = raw_[1];
    raw_[1] = raw_[2];
    raw_[2] = sample;
  }
  if (raw_count_ < raw_.size()) {
    return true;
  }

  std::array<double, 3> values{
      raw_[0].heave_m, raw_[1].heave_m, raw_[2].heave_m};
  std::sort(values.begin(), values.end());
  const double median = values[1];
  // The causal median represents the middle timestamp, not the newest sample.
  const uint64_t timestamp = raw_[1].timestamp_ms;
  if (!filter_initialized_) {
    offset_m_ = median;
    filter_start_ms_ = timestamp;
    filter_previous_ms_ = timestamp;
    filter_initialized_ = true;
    return true;
  }
  const double dt_s = (timestamp - filter_previous_ms_) / 1000.0;
  const double alpha = -std::expm1(-dt_s /
                                 SeaStateParameters::kOffsetTimeConstantS);
  offset_m_ = (1.0 - alpha) * offset_m_ + alpha * median;
  const double filtered = median - offset_m_;
  filter_previous_ms_ = timestamp;
  if (!std::isfinite(filtered)) {
    return false;
  }
  if (timestamp - filter_start_ms_ < SeaStateParameters::kWarmupMs) {
    return true;
  }
  return process_filtered(filtered, timestamp);
}

bool SeaStateCalculator::process_filtered(double heave, uint64_t timestamp_ms) {
  if (cycle_start_ms_ &&
      timestamp_ms - *cycle_start_ms_ >
          SeaStateParameters::kMaximumPeriodS * 1000.0 +
              SeaStateParameters::kInputTimeoutMs) {
    cycle_start_ms_.reset();
  }
  if (cycle_start_ms_) {
    cycle_max_m_ = std::max(cycle_max_m_, heave);
    cycle_min_m_ = std::min(cycle_min_m_, heave);
    ++cycle_samples_;
  }
  if (heave <= -SeaStateParameters::kCrossingHysteresisM) {
    crossing_armed_ = true;
  }
  if (previous_initialized_ && previous_heave_ <= 0 && heave > 0) {
    const double fraction = -previous_heave_ / (heave - previous_heave_);
    upward_crossing_ms_ = previous_ms_ + static_cast<uint64_t>(
        std::llround(fraction * (timestamp_ms - previous_ms_)));
  }
  if (crossing_armed_ && upward_crossing_ms_ &&
      heave >= SeaStateParameters::kCrossingHysteresisM) {
    const uint64_t boundary = *upward_crossing_ms_;
    if (cycle_start_ms_ && boundary > *cycle_start_ms_) {
      const double period = (boundary - *cycle_start_ms_) / 1000.0;
      const double height = cycle_max_m_ - cycle_min_m_;
      if (!std::isfinite(height)) {
        return false;
      }
      // Two rounded crossing timestamps give up to one millisecond of error.
      if (period >= SeaStateParameters::kMinimumPeriodS -
                        SeaStateParameters::kPeriodTimeResolutionS &&
          period <= SeaStateParameters::kMaximumPeriodS +
                        SeaStateParameters::kPeriodTimeResolutionS &&
          cycle_samples_ >= SeaStateParameters::kMinimumCycleSamples &&
          height >= SeaStateParameters::kMinimumWaveHeightM) {
        record_wave(height, period, *last_input_ms_);
      }
    }
    cycle_start_ms_ = boundary;
    cycle_max_m_ = std::max(0.0, heave);
    cycle_min_m_ = std::min(0.0, heave);
    cycle_samples_ = 1;
    crossing_armed_ = false;
    upward_crossing_ms_.reset();
  }
  previous_heave_ = heave;
  previous_ms_ = timestamp_ms;
  previous_initialized_ = true;
  return true;
}

void SeaStateCalculator::prune_window(uint64_t now_ms) {
  std::size_t expired = 0;
  while (expired < wave_count_ &&
         now_ms - waves_[expired].completed_ms >=
             SeaStateParameters::kWindowAgeMs) {
    ++expired;
  }
  if (expired != 0) {
    std::move(waves_.begin() + expired, waves_.begin() + wave_count_,
              waves_.begin());
    wave_count_ -= expired;
  }
  output_.wave_count = wave_count_;
  if (wave_count_ < SeaStateParameters::kMinimumWaves) {
    output_.significant_wave_height_m.mark_unavailable();
    output_.period_s.mark_unavailable();
    output_.trend = SeaStateTrend::UNKNOWN;
    trend_reference_ms_.reset();
  } else if (expired != 0) {
    update_statistics(waves_[wave_count_ - 1].completed_ms);
  }
}

void SeaStateCalculator::record_wave(double height, double period,
                                     uint64_t completed_ms) {
  prune_window(completed_ms);
  if (wave_count_ == waves_.size()) {
    std::move(waves_.begin() + 1, waves_.end(), waves_.begin());
    --wave_count_;
  }
  waves_[wave_count_++] = {height, period, completed_ms};
  output_.wave_count = wave_count_;
  output_.wave_height_m.update(height, completed_ms);
  output_.last_calculation_ms = completed_ms;
  if (wave_count_ < SeaStateParameters::kMinimumWaves) {
    return;
  }

  update_statistics(completed_ms);
  const double hs = *output_.significant_wave_height_m.value();
  if (!trend_reference_ms_) {
    trend_reference_ms_ = completed_ms;
    trend_reference_hs_m_ = hs;
    output_.trend = SeaStateTrend::UNKNOWN;
  } else if (completed_ms - *trend_reference_ms_ >=
             SeaStateParameters::kTrendIntervalMs) {
    const double threshold = std::max(
        SeaStateParameters::kTrendAbsoluteThresholdM,
        SeaStateParameters::kTrendRelativeThreshold * trend_reference_hs_m_);
    const double change = hs - trend_reference_hs_m_;
    output_.trend = change > threshold ? SeaStateTrend::INCREASING
                    : change < -threshold ? SeaStateTrend::DECREASING
                                          : SeaStateTrend::STABLE;
    trend_reference_ms_ = completed_ms;
    trend_reference_hs_m_ = hs;
  }
}

void SeaStateCalculator::update_statistics(uint64_t completed_ms) {
  std::array<double, SeaStateParameters::kWindowWaves> heights{};
  std::array<double, SeaStateParameters::kWindowWaves> periods{};
  for (std::size_t i = 0; i < wave_count_; ++i) {
    heights[i] = waves_[i].height_m;
    periods[i] = waves_[i].period_s;
  }
  std::sort(heights.begin(), heights.begin() + wave_count_);
  std::sort(periods.begin(), periods.begin() + wave_count_);
  const std::size_t upper_count = (wave_count_ + 2) / 3;
  double hs = 0;
  for (std::size_t i = wave_count_ - upper_count; i < wave_count_; ++i) {
    hs += heights[i] / upper_count;
  }
  const std::size_t middle = wave_count_ / 2;
  const double representative_period = wave_count_ % 2 != 0
      ? periods[middle]
      : periods[middle - 1] / 2.0 + periods[middle] / 2.0;
  output_.significant_wave_height_m.update(hs, completed_ms);
  output_.period_s.update(representative_period, completed_ms);
}

void SeaStateCalculator::refresh_status(uint64_t now_ms) {
  if (output_.significant_wave_height_m.quality(now_ms) ==
      MeasurementQuality::VALID) {
    output_.status = SeaStateStatus::VALID;
    rebuilding_ = false;
  } else {
    output_.status = rebuilding_ ? SeaStateStatus::REBUILDING
                                 : SeaStateStatus::INSUFFICIENT_DATA;
    output_.trend = SeaStateTrend::UNKNOWN;
    trend_reference_ms_.reset();
  }
}

void SeaStateCalculator::tick(uint64_t now_ms) {
  if ((last_now_ms_ && now_ms < *last_now_ms_) ||
      (last_input_ms_ && now_ms < *last_input_ms_)) {
    interrupt(SeaStateStatus::INVALID_INPUT);
    return;
  }
  last_now_ms_ = now_ms;
  if (last_input_ms_ &&
      now_ms - *last_input_ms_ >= SeaStateParameters::kInputTimeoutMs) {
    if (output_.status != SeaStateStatus::STALE_INPUT) {
      interrupt(SeaStateStatus::STALE_INPUT);
    }
    return;
  }
  if (output_.status == SeaStateStatus::INVALID_INPUT) {
    return;
  }
  prune_window(now_ms);
  if (output_.status != SeaStateStatus::INVALID_INPUT &&
      output_.status != SeaStateStatus::STALE_INPUT) {
    refresh_status(now_ms);
  }
}

SeaStateResult SeaStateCalculator::result(uint64_t now_ms) {
  tick(now_ms);
  SeaStateResult result = output_;
  if (last_input_ms_ && now_ms >= *last_input_ms_) {
    result.input_age_ms = now_ms - *last_input_ms_;
  }
  return result;
}

}  // namespace halmet
