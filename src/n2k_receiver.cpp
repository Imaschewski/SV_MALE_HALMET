#include "n2k_receiver.h"

#include <cmath>

#include "esp_log.h"

namespace halmet {
namespace {

constexpr double kDegreesPerRadian = 180.0 / 3.14159265358979323846;

bool available(double value) {
  return std::isfinite(value) && !N2kIsNA(value);
}

double cyclic_degrees(double radians) {
  double result = std::fmod(radians * kDegreesPerRadian, 360.0);
  return result < 0 ? result + 360.0 : result;
}

template <typename T>
void sample(Measurement<T>& output, T value, bool valid, uint64_t now_ms) {
  if (valid) {
    output.update(value, now_ms);
  } else {
    output.mark_invalid();
  }
}

}  // namespace

bool N2kReceiver::Source::accepts(uint8_t source, uint32_t stream, bool valid) {
  if (!address) {
    if (!valid || source >= 254) {
      return false;
    }
    address = source;
    channel = stream;
  }
  return *address == source && *channel == stream;
}

bool N2kReceiver::Source::matches(uint8_t source) const {
  return address && *address == source;
}

bool N2kReceiver::position_valid(uint64_t now_ms) const {
  return latitude_degrees.quality(now_ms) == MeasurementQuality::VALID &&
         longitude_degrees.quality(now_ms) == MeasurementQuality::VALID;
}

bool N2kReceiver::utc_valid(uint64_t now_ms) const {
  return utc_days_since_1970.quality(now_ms) == MeasurementQuality::VALID &&
         utc_seconds_since_midnight.quality(now_ms) == MeasurementQuality::VALID;
}

void N2kReceiver::position(double latitude, double longitude, bool valid,
                            uint8_t source, uint64_t now_ms) {
  valid = valid && available(latitude) && available(longitude) &&
          latitude >= -90 && latitude <= 90 &&
          longitude >= -180 && longitude <= 180;
  if (!position_source_.accepts(source, 0, valid)) {
    if (!position_source_.address && !valid) {
      latitude_degrees.mark_invalid();
      longitude_degrees.mark_invalid();
    }
    return;
  }
  sample(latitude_degrees, latitude, valid, now_ms);
  sample(longitude_degrees, longitude, valid, now_ms);
}

void N2kReceiver::utc(uint16_t days, double seconds, uint8_t source,
                       uint64_t now_ms) {
  const bool valid = !N2kIsNA(days) && available(seconds) &&
                     seconds >= 0 && seconds < 86400;
  if (!utc_source_.accepts(source, 0, valid)) {
    if (!utc_source_.address && !valid) {
      utc_days_since_1970.mark_invalid();
      utc_seconds_since_midnight.mark_invalid();
    }
    return;
  }
  sample(utc_days_since_1970, days, valid, now_ms);
  sample(utc_seconds_since_midnight, seconds, valid, now_ms);
}

void N2kReceiver::environment(Measurement<double>& output, Source& binding,
                              double value, bool valid, uint8_t source,
                              uint32_t channel, uint64_t now_ms) {
  if (binding.accepts(source, channel, valid)) {
    sample(output, value, valid, now_ms);
  } else if (!binding.address && !valid) {
    output.mark_invalid();
  }
}

void N2kReceiver::receive(const tN2kMsg& msg, uint64_t now_ms) {
  // Library parsers check the PGN, but do not reject truncated payloads.
  const unsigned minimum_length = msg.PGN == 129029 ? 43 :
                                  msg.PGN == 127252 ? 6 : 8;
  if (msg.DataLen < minimum_length) {
    switch (msg.PGN) {
      case 129025:
      case 129029:
        if (!position_source_.address || position_source_.matches(msg.Source)) {
          latitude_degrees.mark_invalid();
          longitude_degrees.mark_invalid();
        }
        if (msg.PGN != 129029) {
          break;
        }
        if (position_source_.matches(msg.Source)) {
          gnss_fix_ = false;
        }
        [[fallthrough]];
      case 126992:
      case 129033:
        if (!utc_source_.address || utc_source_.matches(msg.Source)) {
          utc_days_since_1970.mark_invalid();
          utc_seconds_since_midnight.mark_invalid();
        }
        if (msg.PGN == 129033 &&
            (!offset_source_.address || offset_source_.matches(msg.Source))) {
          utc_offset_minutes.mark_invalid();
        }
        break;
      case 130306:
        if (!wind_source_.address || wind_source_.matches(msg.Source)) {
          wind_speed_mps.mark_invalid();
          wind_degrees.mark_invalid();
          wind_reference.mark_invalid();
        }
        break;
      case 127257:
        if (!motion_source_.address || motion_source_.matches(msg.Source)) {
          roll_degrees.mark_invalid();
          pitch_degrees.mark_invalid();
          yaw_degrees.mark_invalid();
        }
        break;
      case 127252:
        if (motion_source_.matches(msg.Source)) {
          heave_m.mark_invalid();
        }
        break;
      case 130310:
      case 130311:
      case 130312:
      case 130313:
      case 130314:
      case 130316:
        if (temperature_source_.matches(msg.Source) &&
            *temperature_source_.channel / 256 == msg.PGN) {
          outside_temperature_c.mark_invalid();
        }
        if (humidity_source_.matches(msg.Source) &&
            *humidity_source_.channel / 256 == msg.PGN) {
          outside_humidity_percent.mark_invalid();
        }
        if (pressure_source_.matches(msg.Source) &&
            *pressure_source_.channel / 256 == msg.PGN) {
          pressure_pa.mark_invalid();
        }
        break;
      default:
        return;
    }
    ESP_LOGW("N2K RX", "Truncated PGN %lu from source %u",
             static_cast<unsigned long>(msg.PGN), msg.Source);
    return;
  }
  unsigned char sid = 0;
  switch (msg.PGN) {
    case 129025: {
      double latitude, longitude;
      const bool parsed = ParseN2kPositionRapid(msg, latitude, longitude);
      if (parsed) {
        position(latitude, longitude, gnss_fix_.value_or(true),
                 msg.Source, now_ms);
      }
      break;
    }
    case 129029: {
      uint16_t days, station_id;
      double seconds, latitude, longitude, altitude, hdop, pdop, separation, age;
      unsigned char satellites, stations;
      tN2kGNSStype type, station_type;
      tN2kGNSSmethod method;
      if (ParseN2kGNSS(msg, sid, days, seconds, latitude, longitude, altitude,
                      type, method, satellites, hdop, pdop, separation,
                      stations, station_type, station_id, age)) {
        int integrity_index = 32;
        const bool fix = method >= N2kGNSSm_GNSSfix &&
                         method <= N2kGNSSm_RTKFloat &&
                         (msg.GetByte(integrity_index) & 3) <= 1;
        position(latitude, longitude, fix, msg.Source, now_ms);
        if (position_source_.matches(msg.Source)) {
          gnss_fix_ = fix;
        }
        utc(days, seconds, msg.Source, now_ms);
      }
      break;
    }
    case 126992: {
      uint16_t days;
      double seconds;
      tN2kTimeSource source;
      if (ParseN2kSystemTime(msg, sid, days, seconds, source)) {
        utc(days, seconds, msg.Source, now_ms);
      }
      break;
    }
    case 129033: {
      uint16_t days;
      double seconds;
      int16_t offset;
      if (ParseN2kLocalOffset(msg, days, seconds, offset)) {
        utc(days, seconds, msg.Source, now_ms);
        const bool valid = !N2kIsNA(offset) && offset >= -1440 && offset <= 1440;
        if (offset_source_.accepts(msg.Source, 0, valid)) {
          sample(utc_offset_minutes, offset, valid, now_ms);
        } else if (!offset_source_.address && !valid) {
          utc_offset_minutes.mark_invalid();
        }
      }
      break;
    }
    case 130306: {
      double speed, angle;
      tN2kWindReference reference;
      if (ParseN2kWindSpeed(msg, sid, speed, angle, reference)) {
        const bool ref_valid = static_cast<unsigned>(reference) <= 4;
        const bool speed_valid = ref_valid && available(speed) && speed >= 0;
        const bool angle_valid = ref_valid && available(angle);
        // Keep different wind references as different streams, even on one node.
        const uint32_t stream = static_cast<unsigned>(reference);
        if (wind_source_.accepts(msg.Source, stream,
                                 speed_valid && angle_valid)) {
          sample(wind_speed_mps, speed, speed_valid, now_ms);
          sample(wind_degrees, angle_valid ? cyclic_degrees(angle) : angle,
                 angle_valid, now_ms);
          sample(wind_reference, reference, ref_valid, now_ms);
        } else if ((!wind_source_.address ||
                    (wind_source_.matches(msg.Source) && !ref_valid)) &&
                   !(speed_valid && angle_valid)) {
          wind_speed_mps.mark_invalid();
          wind_degrees.mark_invalid();
          wind_reference.mark_invalid();
        }
      }
      break;
    }
    case 130310:
    case 130311:
    case 130312:
    case 130313:
    case 130314:
    case 130316: {
      double temperature = N2kDoubleNA, humidity = N2kDoubleNA;
      double pressure = N2kDoubleNA, unused;
      tN2kTempSource temperature_type = N2kts_SeaTemperature;
      tN2kHumiditySource humidity_type = N2khs_Undef;
      tN2kPressureSource pressure_type = N2kps_Unavailable;
      unsigned char instance = 0;
      bool parsed = false;
      if (msg.PGN == 130310) {
        parsed = ParseN2kOutsideEnvironmentalParameters(
            msg, sid, unused, temperature, pressure);
        temperature_type = N2kts_OutsideTemperature;
        pressure_type = N2kps_Atmospheric;
      } else if (msg.PGN == 130311) {
        parsed = ParseN2kEnvironmentalParameters(
            msg, sid, temperature_type, temperature,
            humidity_type, humidity, pressure);
        pressure_type = N2kps_Atmospheric;
      } else if (msg.PGN == 130312 || msg.PGN == 130316) {
        parsed = msg.PGN == 130312
                     ? ParseN2kTemperature(msg, sid, instance, temperature_type,
                                           temperature, unused)
                     : ParseN2kTemperatureExt(msg, sid, instance, temperature_type,
                                              temperature, unused);
      } else if (msg.PGN == 130313) {
        parsed = ParseN2kHumidity(msg, sid, instance, humidity_type, humidity);
      } else {
        parsed = ParseN2kPressure(msg, sid, instance, pressure_type, pressure);
      }
      if (!parsed) {
        break;
      }
      const uint32_t channel = msg.PGN * 256 + instance;
      if (temperature_type == N2kts_OutsideTemperature) {
        environment(outside_temperature_c, temperature_source_,
                    temperature - 273.15,
                    available(temperature) && temperature >= 0,
                    msg.Source, channel, now_ms);
      }
      if (humidity_type == N2khs_OutsideHumidity) {
        environment(outside_humidity_percent, humidity_source_, humidity,
                    available(humidity) && humidity >= 0 && humidity <= 100,
                    msg.Source, channel, now_ms);
      }
      if (pressure_type == N2kps_Atmospheric) {
        environment(pressure_pa, pressure_source_, pressure,
                    available(pressure) && pressure >= 0,
                    msg.Source, channel, now_ms);
      }
      break;
    }
    case 127257: {
      double yaw, pitch, roll;
      if (ParseN2kAttitude(msg, sid, yaw, pitch, roll)) {
        const bool roll_valid = available(roll);
        const bool pitch_valid = available(pitch);
        const bool yaw_valid = available(yaw);
        if (motion_source_.accepts(msg.Source, 0,
                                   roll_valid || pitch_valid || yaw_valid)) {
          sample(roll_degrees, roll * kDegreesPerRadian, roll_valid, now_ms);
          sample(pitch_degrees, pitch * kDegreesPerRadian, pitch_valid, now_ms);
          sample(yaw_degrees, yaw_valid ? cyclic_degrees(yaw) : yaw,
                 yaw_valid, now_ms);
        } else if (!motion_source_.address) {
          roll_degrees.mark_invalid();
          pitch_degrees.mark_invalid();
          yaw_degrees.mark_invalid();
        }
      }
      break;
    }
    case 127252: {
      double heave;
      if (ParseN2kHeave(msg, sid, heave) && motion_source_.matches(msg.Source)) {
        sample(heave_m, heave, available(heave), now_ms);
      }
      break;
    }
    default:
      break;
  }
}

}  // namespace halmet
