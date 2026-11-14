#include "display_modbus_backend.h"

#include "calibrated_tank.h"
#include "n2k_receiver.h"
#include "rpm_controller.h"
#include "sea_state.h"
#include "esp_timer.h"

// Arduino's word macro conflicts with RegisterImage::word.
#undef word

namespace halmet {
namespace modbus {
namespace {
Quality wire_quality(MeasurementQuality quality) {
  switch (quality) {
    case MeasurementQuality::VALID: return Quality::Valid;
    case MeasurementQuality::INVALID: return Quality::Invalid;
    case MeasurementQuality::UNAVAILABLE: return Quality::Unavailable;
    case MeasurementQuality::STALE: return Quality::Stale;
  }
  return Quality::Invalid;
}
Quality combined(Quality a, Quality b) {
  if (a == Quality::Invalid || b == Quality::Invalid) return Quality::Invalid;
  if (a == Quality::Unavailable || b == Quality::Unavailable) return Quality::Unavailable;
  if (a == Quality::Stale || b == Quality::Stale) return Quality::Stale;
  return Quality::Valid;
}
template <typename T>
std::optional<double> number(const Measurement<T>& measurement) {
  return measurement.value() ? std::optional<double>{double(*measurement.value())}
                             : std::nullopt;
}
template <typename T>
void measured(RegisterImage& image, uint16_t address, unsigned width, bool sign,
              const Measurement<T>& measurement, double scale,
              uint16_t qa, uint16_t aa, uint64_t now) {
  image.scalar(address, width, sign, number(measurement), scale,
               wire_quality(measurement.quality(now)), qa, aa,
               source_age(now, measurement.last_valid_update_ms()));
}
Outcome source_failure(Quality quality) {
  return {quality == Quality::Stale ? CommandResult::DataStale :
          quality == Quality::Invalid ? CommandResult::InvalidMeasurement :
          CommandResult::DataUnavailable, 2};
}
uint16_t sea_status(SeaStateStatus status) {
  switch (status) {
    case SeaStateStatus::INSUFFICIENT_DATA: return 0;
    case SeaStateStatus::VALID: return 1;
    case SeaStateStatus::STALE_INPUT: return 2;
    case SeaStateStatus::INVALID_INPUT: return 3;
    case SeaStateStatus::REBUILDING: return 4;
  }
  return 3;
}
uint16_t sea_trend(SeaStateTrend trend) {
  switch (trend) {
    case SeaStateTrend::UNKNOWN: return 0;
    case SeaStateTrend::INCREASING: return 1;
    case SeaStateTrend::STABLE: return 2;
    case SeaStateTrend::DECREASING: return 3;
  }
  return 0;
}
}  // namespace

void RuntimeBackend::bind(RpmController* rpm, CalibratedTank* diesel,
                          CalibratedTank* water, N2kReceiver* receiver,
                          SeaStateCalculator* sea) {
  rpm_ = rpm;
  diesel_ = diesel;
  water_ = water;
  receiver_ = receiver;
  sea_ = sea;
}
CalibratedTank* RuntimeBackend::tank(uint16_t target) const {
  return target == 3 ? diesel_ : target == 4 ? water_ : nullptr;
}
void RuntimeBackend::analog(uint16_t target, const Measurement<float>& raw,
                            bool present) {
  if (target == 3) {
    diesel_raw_ = raw;
    diesel_source_ = present;
  } else if (target == 4) {
    water_raw_ = raw;
    water_source_ = present;
  }
  if (auto* provider = tank(target)) {
    // An error carries the previous valid timestamp; its quality is not renewed.
    provider->update(raw, esp_timer_get_time() / 1000ULL);
  }
}
RawTank RuntimeBackend::raw_tank(uint16_t target, uint64_t now) const {
  const auto& raw = target == 3 ? diesel_raw_ : water_raw_;
  const bool present = target == 3 ? diesel_source_ : target == 4 && water_source_;
  return {present, static_cast<uint16_t>(present ? (target == 3 ? 1 : 2) : 0),
          raw.value() ? *raw.value() : 0,
          present ? wire_quality(raw.quality(now)) : Quality::Unavailable,
          raw.last_valid_update_ms()};
}
uint32_t RuntimeBackend::tank_revision(uint16_t target) const {
  return target == 3 ? diesel_revision_ : target == 4 ? water_revision_ : 0;
}
uint16_t RuntimeBackend::tank_flags(uint16_t target) const {
  return target == 3 ? diesel_flags_ : target == 4 ? water_flags_ : 0;
}
Outcome RuntimeBackend::commit_tank(uint16_t target, uint32_t capacity,
                                    const std::array<float, 4>& points,
                                    uint32_t revision, uint64_t) {
  auto* provider = tank(target);
  if (!provider) return {CommandResult::DataUnavailable, 2};
  const auto before = provider->snapshot();
  if (before.revision != revision) return {CommandResult::Conflict, 6};
  if (capacity == kNever32 || !TankCalibration::valid_capacity(capacity / 100.0f))
    return {CommandResult::InvalidArgument, 1};
  if (!TankCalibration::valid_points(points)) return {CommandResult::CalibrationInvalid, 3};
  if (!before.configuration_ready) return {CommandResult::PersistenceError, 4};
  if (!provider->commit_calibration(capacity, points, revision)) {
    if (provider->snapshot().revision != revision) return {CommandResult::Conflict, 6};
    return {CommandResult::PersistenceError, 4};
  }
  return {CommandResult::Ok, 0, revision + 1};
}
Outcome RuntimeBackend::rpm_command(uint16_t code, uint32_t argument, uint64_t now) {
  if (!rpm_) return {CommandResult::DataUnavailable, 2};
  const auto before = rpm_->snapshot();
  now = esp_timer_get_time() / 1000ULL;
  if (!before.configuration_ready) return {CommandResult::PersistenceError, 4};
  bool saved = false;
  if (code == 0x0101 || code == 0x0102) {
    auto candidate = before.engine;
    float factor;
    if (code == 0x0101) {
      factor = bits_float(argument);
      if (!std::isfinite(factor) || factor <= 0 || !candidate.set_factor(factor, now))
        return {CommandResult::InvalidArgument, 1};
    } else {
      if (argument == 0 || argument == kNever32) return {CommandResult::InvalidArgument, 1};
      const auto q = wire_quality(candidate.raw().quality(now));
      if (q != Quality::Valid) return source_failure(q);
      if (candidate.raw().value() &&
          std::round(double(*candidate.raw().value()) * 10) > 4294967294.0)
        return {CommandResult::InvalidMeasurement, 2};
      if (!candidate.raw().value() || *candidate.raw().value() <= 0)
        return {CommandResult::InvalidState, 2};
      if (!candidate.calibrate_reference(argument / 10.0f, now))
        return {CommandResult::InvalidArgument, 1};
      factor = candidate.factor();
    }
    if (candidate.calibrated().quality(now) == MeasurementQuality::VALID &&
        std::round(double(*candidate.calibrated().value()) * 10) > 4294967294.0)
      return {CommandResult::InvalidArgument, 1};
    saved = code == 0x0101 ? rpm_->set_factor(factor)
                           : rpm_->calibrate_reference(argument / 10.0f);
    if (saved) return {CommandResult::Ok, 0, float_bits(factor)};
  } else if (code == 0x0103) {
    if (argument == kNever32) return {CommandResult::InvalidArgument, 1};
    saved = rpm_->set_total_hours(argument / 100.0);
    if (saved) return {CommandResult::Ok, 0, argument};
  } else {
    return {CommandResult::InvalidCommand, 1};
  }
  return {CommandResult::PersistenceError, 4};
}
void RuntimeBackend::observe_wind(uint64_t now) {
  if (!receiver_) return;
  const auto& speed = receiver_->wind_speed_mps;
  const auto& reference = receiver_->wind_reference;
  auto q = combined(wire_quality(speed.quality(now)),
                    wire_quality(reference.quality(now)));
  const bool true_wind = reference.value() && *reference.value() != N2kWind_Apparent &&
      static_cast<unsigned>(*reference.value()) <= 4;
  const double knots = speed.value() ? *speed.value() * 3600.0 / 1852.0 : 0;
  if (q == Quality::Valid &&
      (!std::isfinite(knots) || knots < 0 || std::round(knots * 100) > 65534))
    q = Quality::Invalid;
  gust_.update(knots,
               true_wind ? q : Quality::Unavailable,
               speed.last_valid_update_ms(), now);
}
void RuntimeBackend::n2k_message(uint64_t now) {
  last_n2k_ms_ = now;
  observe_wind(now);
}
RegisterImage RuntimeBackend::capture(uint64_t now) {
  const auto rpm_snapshot = rpm_ ? std::optional<RpmSnapshot>{rpm_->snapshot()} : std::nullopt;
  const auto diesel_snapshot = diesel_ ? std::optional<TankSnapshot>{diesel_->snapshot()} : std::nullopt;
  const auto water_snapshot = water_ ? std::optional<TankSnapshot>{water_->snapshot()} : std::nullopt;
  now = esp_timer_get_time() / 1000ULL;
  diesel_revision_ = diesel_snapshot ? diesel_snapshot->revision : 0;
  water_revision_ = water_snapshot ? water_snapshot->revision : 0;
  diesel_flags_ = diesel_snapshot && diesel_snapshot->configuration_ready
      ? diesel_snapshot->flags : 0;
  water_flags_ = water_snapshot && water_snapshot->configuration_ready
      ? water_snapshot->flags : 0;
  uint32_t capabilities = 0;
  if (rpm_) {
    capabilities |= (1u << 0) | (1u << 1) | (1u << 16) | (1u << 17);
    const auto& snapshot = *rpm_snapshot;
    const auto& engine = snapshot.engine;
    if (snapshot.configuration_ready) {
      measured(image_, 0x0030, 2, false, engine.calibrated(), 10, 0x0032, 0x0033, now);
      uint16_t encoded_rpm_quality;
      image_.read(0x0032, 1, &encoded_rpm_quality);
      image_.scalar(0x0035, 1, false,
          engine.calibrated().value() ? std::optional<double>{engine.running(now) ? 1.0 : 0.0}
                                      : std::nullopt,
          1, static_cast<Quality>(encoded_rpm_quality), 0x0036, 0x0037,
          source_age(now, engine.calibrated().last_valid_update_ms()));
      image_.scalar(0x0040, 2, false, engine.total_hours(), 100, Quality::Valid,
                     0x0042, 0x0043, source_age(now, snapshot.hours_ms));
      image_.floating(0x0230, engine.factor(), Quality::Valid, 0x0232, 0x0233,
                      source_age(now, snapshot.configuration_ms));
    } else {
      for (uint16_t q : {uint16_t{0x0032}, uint16_t{0x0036},
                         uint16_t{0x0042}, uint16_t{0x0232}})
        image_.word(q, static_cast<uint16_t>(Quality::Invalid));
    }
    measured(image_, 0x0235, 2, false, engine.raw(), 10, 0x0237, 0x0238, now);
    image_.u32(0x023a, snapshot.revision);
  }
  for (uint16_t target : {uint16_t{3}, uint16_t{4}}) {
    const auto& snapshot = target == 3 ? diesel_snapshot : water_snapshot;
    if (!snapshot) continue;
    const bool source = target == 3 ? diesel_source_ : water_source_;
    if (source) capabilities |= (1u << (target - 1)) | (1u << (target + 15));
    const uint16_t base = target == 3 ? 0x0050 : 0x0060;
    measured(image_, base, 2, false, snapshot->liters, 100, base + 2, base + 3, now);
    measured(image_, base + 5, 1, false, snapshot->percent, 100, base + 6, base + 7, now);
    image_.scalar(base + 9, 2, false,
        snapshot->configuration_ready ? std::optional<double>{snapshot->capacity}
                                         : std::nullopt,
        1, snapshot->configuration_ready ? Quality::Valid : Quality::Invalid,
        base + 11, base + 12, snapshot->configuration_ready
            ? source_age(now, snapshot->configuration_ms) : kNever32);
    image_.word(base + 14, snapshot->configuration_ready ? snapshot->flags : 0);
  }
  if (receiver_) {
    capabilities |= (1u << 4) | (1u << 5) | (1u << 11) | (1u << 14);
    image_.word(0x0008, last_n2k_ms_ && now - *last_n2k_ms_ < 5000 ? 1 : 2);
    image_.word(0x0009, static_cast<uint16_t>(Quality::Valid));
    image_.u32(0x000a, source_age(now, last_n2k_ms_));
    const auto& lat = receiver_->latitude_degrees;
    const auto& lon = receiver_->longitude_degrees;
    auto position_q = combined(wire_quality(lat.quality(now)), wire_quality(lon.quality(now)));
    if ((lat.value() && (!std::isfinite(*lat.value()) || std::abs(*lat.value()) > 90)) ||
        (lon.value() && (!std::isfinite(*lon.value()) || std::abs(*lon.value()) > 180)))
      position_q = Quality::Invalid;
    const auto position_time = lat.last_valid_update_ms() && lon.last_valid_update_ms()
        ? std::optional<uint64_t>{std::min(*lat.last_valid_update_ms(), *lon.last_valid_update_ms())}
        : std::nullopt;
    image_.scalar(0x0010, 2, true, number(lat), 1e7, position_q, 0x0014, 0x0015,
                    source_age(now, position_time));
    image_.scalar(0x0012, 2, true, number(lon), 1e7, position_q, 0x0014, 0x0015,
                    source_age(now, position_time));
    const auto& days = receiver_->utc_days_since_1970;
    const auto& seconds = receiver_->utc_seconds_since_midnight;
    auto utc_q = combined(wire_quality(days.quality(now)), wire_quality(seconds.quality(now)));
    const auto utc_time = days.last_valid_update_ms() && seconds.last_valid_update_ms()
        ? std::optional<uint64_t>{std::min(*days.last_valid_update_ms(), *seconds.last_valid_update_ms())}
        : std::nullopt;
    if (days.value() && seconds.value() && utc_time) {
      double utc_ms = double(*days.value()) * 86400000.0 + *seconds.value() * 1000.0;
      if (utc_q == Quality::Valid && now >= *utc_time) utc_ms += now - *utc_time;
      if (std::isfinite(utc_ms) && utc_ms >= 0 && utc_ms <= 253402300799999.0)
        image_.u64(0x0020, static_cast<uint64_t>(std::round(utc_ms)));
      else utc_q = Quality::Invalid;
    }
    image_.word(0x0024, static_cast<uint16_t>(utc_q));
    image_.u32(0x0025, source_age(now, utc_time));
    measured(image_, 0x0027, 1, true, receiver_->utc_offset_minutes, 1, 0x0028, 0x0029, now);
    measured(image_, 0x00a7, 1, true, receiver_->roll_degrees, 10, 0x00ab, 0x00ac, now);

    const auto& reference = receiver_->wind_reference;
    const bool true_speed = reference.value() && *reference.value() != N2kWind_Apparent &&
        static_cast<unsigned>(*reference.value()) <= 4;
    const bool true_angle = reference.value() &&
        (*reference.value() == N2kWind_True_boat || *reference.value() == N2kWind_True_water);
    const bool true_direction = reference.value() && *reference.value() == N2kWind_True_North;
    if (true_speed) {
      capabilities |= (1u << 7) | (1u << 10);
      image_.scalar(0x0080, 1, false, number(receiver_->wind_speed_mps), 100 * 3600.0 / 1852.0,
          combined(wire_quality(receiver_->wind_speed_mps.quality(now)), wire_quality(reference.quality(now))),
          0x0081, 0x0082, source_age(now, receiver_->wind_speed_mps.last_valid_update_ms()));
    }
    for (uint16_t address : {uint16_t{0x0084}, uint16_t{0x0088}}) {
      if (!(address == 0x0084 ? true_angle : true_direction)) continue;
      capabilities |= 1u << (address == 0x0084 ? 8 : 9);
      auto angle = number(receiver_->wind_degrees);
      if (angle) *angle = normalized_wind_degrees(*angle);
      image_.scalar(address, 1, false, angle, 10,
          combined(wire_quality(receiver_->wind_degrees.quality(now)), wire_quality(reference.quality(now))),
          address + 1, address + 2, source_age(now, receiver_->wind_degrees.last_valid_update_ms()));
    }
    observe_wind(now);
    const auto& gust = gust_.sample();
    image_.scalar(0x008c, 1, false, gust.value, 100, gust.quality, 0x008d, 0x008e,
                    source_age(now, gust.last_valid_ms));
  }
  const EnvironmentMeasurements missing_environment;
  const auto& local = environment_ ? *environment_ : missing_environment;
  if (environment_) capabilities |= 1u << 11;
  environment_register(image_, 0x00b0, false, 0.1, local.pressure_pa, now);
  environment_register(image_, 0x00b4, true, 10, local.temperature_c, now);
  environment_register(image_, 0x00b8, false, 100, local.humidity_percent, now);
  if (sea_) {
    capabilities |= 1u << 13;
    const auto result = sea_->result(now);
    const uint32_t age = source_age(now, result.last_calculation_ms);
    image_.scalar(0x00a0, 1, false, number(result.wave_height_m), 100,
        wire_quality(result.wave_height_m.quality(now)), 0x00a8, 0x00a5, age);
    image_.scalar(0x00a1, 1, false, number(result.significant_wave_height_m), 100,
        wire_quality(result.significant_wave_height_m.quality(now)), 0x00a9, 0x00a5, age);
    image_.scalar(0x00a2, 1, false, number(result.period_s), 10,
        wire_quality(result.period_s.quality(now)), 0x00aa, 0x00a5, age);
    image_.word(0x00a3, sea_trend(result.trend));
    image_.word(0x00a4, sea_status(result.status));
  }
  if (alarms_) capabilities |= 1u << 15;
  image_.u32(0x0006, capabilities);
  return image_;
}
}  // namespace modbus
}  // namespace halmet
