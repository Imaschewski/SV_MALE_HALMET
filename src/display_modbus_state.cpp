#include "display_modbus_state.h"
#include "firmware_build.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace halmet {
namespace modbus {

uint32_t float_bits(float value) {
  static_assert(sizeof(float) == sizeof(uint32_t) &&
                std::numeric_limits<float>::is_iec559);
  uint32_t bits;
  std::memcpy(&bits, &value, sizeof(bits));
  return bits;
}
float bits_float(uint32_t value) {
  float result;
  std::memcpy(&result, &value, sizeof(result));
  return result;
}
uint32_t source_age(uint64_t now, std::optional<uint64_t> last) {
  if (!last) return kNever32;
  if (*last > now) return kNever32;
  return static_cast<uint32_t>(std::min((now - *last) / 1000, uint64_t{kNever32 - 1}));
}

std::optional<size_t> RegisterImage::index(uint16_t address) {
  size_t offset = 0;
  for (const auto& block : kInputBlocks) {
    if (address >= block.address && address < block.address + block.count)
      return offset + address - block.address;
    offset += block.count;
  }
  return std::nullopt;
}
void RegisterImage::word(uint16_t address, uint16_t value) {
  const auto offset = index(address);
  if (offset) words_[*offset] = value;
}
void RegisterImage::u32(uint16_t address, uint32_t value) {
  word(address, high_word(value));
  word(address + 1, low_word(value));
}
void RegisterImage::u64(uint16_t address, uint64_t value) {
  u32(address, static_cast<uint32_t>(value >> 32));
  u32(address + 2, static_cast<uint32_t>(value));
}
bool RegisterImage::read(uint16_t address, size_t count, uint16_t* output) const {
  if (!output || count == 0 || count > 125) return false;
  for (const auto& block : kInputBlocks) {
    if (address >= block.address &&
        uint32_t{address} + count <= uint32_t{block.address} + block.count) {
      const auto offset = *index(address);
      std::copy_n(words_.begin() + offset, count, output);
      return true;
    }
  }
  return false;
}

RegisterImage::RegisterImage() {
  const auto missing = [this](uint16_t address, unsigned width, bool sign,
                             uint16_t q, uint16_t age) {
    if (width == 1) word(address, sign ? 0x8000 : 0xffff);
    else if (width == 2) u32(address, sign ? 0x80000000 : kNever32);
    else u64(address, UINT64_MAX);
    word(q, static_cast<uint16_t>(Quality::Unavailable));
    u32(age, kNever32);
  };
  missing(0x0010, 2, true, 0x0014, 0x0015);
  u32(0x0012, 0x80000000);
  missing(0x0017, 1, false, 0x0018, 0x0019);
  missing(0x0020, 4, false, 0x0024, 0x0025);
  missing(0x0027, 1, true, 0x0028, 0x0029);
  missing(0x0030, 2, false, 0x0032, 0x0033);
  missing(0x0035, 1, false, 0x0036, 0x0037);
  missing(0x0040, 2, false, 0x0042, 0x0043);
  missing(0x0045, 1, true, 0x0046, 0x0047);
  for (uint16_t base : {uint16_t{0x0050}, uint16_t{0x0060}}) {
    missing(base, 2, false, base + 2, base + 3);
    missing(base + 5, 1, false, base + 6, base + 7);
    missing(base + 9, 2, false, base + 11, base + 12);
  }
  word(0x0009, 2);
  u32(0x000a, kNever32);
  word(0x0076, 2);
  u32(0x0077, kNever32);
  for (uint16_t base : {uint16_t{0x0080}, uint16_t{0x0084},
                        uint16_t{0x0088}, uint16_t{0x008c}})
    missing(base, 1, false, base + 1, base + 2);
  for (unsigned i = 0; i < 3; ++i) {
    word(0x00a0 + i, 0xffff);
    word(0x00a8 + i, 2);
  }
  u32(0x00a5, kNever32);
  missing(0x00a7, 1, true, 0x00ab, 0x00ac);
  missing(0x00b0, 1, false, 0x00b1, 0x00b2);
  missing(0x00b4, 1, true, 0x00b5, 0x00b6);
  missing(0x00b8, 1, false, 0x00b9, 0x00ba);
  missing(0x00c0, 2, false, 0x00c2, 0x00c3);
  u32(0x0230, kNeverFloat);
  word(0x0232, 2);
  u32(0x0233, kNever32);
  missing(0x0235, 2, false, 0x0237, 0x0238);
}

void RegisterImage::scalar(uint16_t address, unsigned width, bool sign,
                           std::optional<double> value, double scale, Quality q,
                           uint16_t qa, uint16_t aa, uint32_t age) {
  if (value) {
    const double rounded = std::round(*value * scale);
    const double minimum = sign ? (width == 1 ? -32767.0 : -2147483647.0) : 0.0;
    const double maximum = width == 1 ? (sign ? 32767.0 : 65534.0)
                                     : (sign ? 2147483647.0 : 4294967294.0);
    if (!std::isfinite(rounded) || rounded < minimum || rounded > maximum) {
      q = Quality::Invalid;
    } else if (width == 1) {
      const auto bits = sign ? static_cast<uint16_t>(static_cast<int16_t>(rounded))
                             : static_cast<uint16_t>(rounded);
      word(address, bits);
    } else {
      const auto bits = sign ? static_cast<uint32_t>(static_cast<int32_t>(rounded))
                             : static_cast<uint32_t>(rounded);
      u32(address, bits);
    }
  }
  word(qa, static_cast<uint16_t>(q));
  u32(aa, age);
}
void RegisterImage::floating(uint16_t address, std::optional<float> value,
                             Quality q, uint16_t qa, uint16_t aa, uint32_t age) {
  if (value) {
    if (!std::isfinite(*value)) q = Quality::Invalid;
    else u32(address, float_bits(*value));
  }
  word(qa, static_cast<uint16_t>(q));
  u32(aa, age);
}

void DisplayModbusState::ready(uint64_t now, uint32_t boot) {
  initialized_at_ = now;
  initialized_ = true;
  boot_id_ = boot;
  communication_ = boot ? CommunicationState::Ready : CommunicationState::Fault;
}
bool DisplayModbusState::read_holding(uint16_t address, size_t count,
                                      uint16_t* output) const {
  if (!output || !count || address < kCommandStart ||
      uint32_t{address} + count > kCommandStart + kCommandWords) return false;
  std::copy_n(command_.begin() + address - kCommandStart, count, output);
  return true;
}
Exception DisplayModbusState::write_command(uint16_t address, size_t count,
                                           const uint16_t* words, uint64_t now) {
  if (address != kCommandStart) return Exception::IllegalAddress;
  if (!words || count != kCommandWords) return Exception::IllegalValue;
  if (!boot_id_ || communication_ == CommunicationState::Fault) return Exception::Failure;
  if (join_words(words[4], words[5]) != boot_id_ ||
      join_words(words[6], words[7]) == 0 ||
      (words[1] != 1 && words[8] != 0)) return Exception::IllegalValue;
  if (phase_ != Phase::Idle && std::equal(command_.begin(), command_.end(), words))
    return Exception::None;
  if (phase_ == Phase::Running) return Exception::Busy;
  const auto client = join_words(words[6], words[7]);
  if (words[1] == 2) {
    if (words[0] != 0 || client <= last_session_) return Exception::IllegalValue;
    last_session_ = client;
  } else {
    if (!session_ || client != session_ || words[0] != next_sequence_)
      return Exception::IllegalValue;
    ++next_sequence_;
  }
  std::copy_n(words, kCommandWords, command_.begin());
  phase_ = Phase::Running;
  outcome_ = {CommandResult::Idle};
  accepted_at_ = now;
  capture_pending_ = false;
  return Exception::None;
}
void DisplayModbusState::finish(Outcome outcome) {
  outcome_ = outcome;
  last_terminal_sequence_ = command_[0];
  last_terminal_result_ = outcome.result;
  phase_ = Phase::Terminal;
  capture_pending_ = false;
}
bool DisplayModbusState::valid_points(const std::array<float, 4>& points) {
  for (float point : points) if (!std::isfinite(point)) return false;
  return (points[0] < points[1] && points[1] < points[2] && points[2] < points[3]) ||
         (points[0] > points[1] && points[1] > points[2] && points[2] > points[3]);
}
void DisplayModbusState::capture(uint64_t now) {
  const auto raw = backend_->raw_tank(staging_.target, now);
  if (raw.quality == Quality::Valid && raw.last_valid_ms &&
      *raw.last_valid_ms > accepted_at_ && *raw.last_valid_ms - accepted_at_ <= 5000) {
    if (!std::isfinite(raw.value) || raw.unit == 0 || raw.unit != staging_.unit) {
      staging_.result = CommandResult::InvalidMeasurement;
      finish({staging_.result, 2});
      return;
    }
    const auto index = staging_.count++;
    staging_.points[index] = raw.value;
    staging_.result = CommandResult::Ok;
    if (staging_.count == 4) {
      const bool valid = valid_points(staging_.points);
      staging_.stage = valid ? TankStage::Ready : TankStage::Error;
      if (!valid) staging_.result = CommandResult::CalibrationInvalid;
    }
    finish({staging_.result,
            static_cast<uint16_t>(staging_.result == CommandResult::Ok ? 0 : 3), index});
  } else if (now - accepted_at_ >= 5000) {
    staging_.result = raw.quality == Quality::Unavailable ? CommandResult::DataUnavailable :
                      raw.quality == Quality::Invalid ? CommandResult::InvalidMeasurement :
                      CommandResult::DataStale;
    finish({staging_.result, 2});
  }
}
void DisplayModbusState::tank_command(uint16_t code, uint32_t argument, uint64_t now) {
  const uint16_t target = (code & 0xff00) == 0x0200 ? 3 : 4;
  const uint16_t action = code & 0xff;
  const auto owner = join_words(command_[6], command_[7]);
  if (!backend_) {
    finish({CommandResult::DataUnavailable, 2});
    return;
  }
  if (action == 1) {
    const auto raw = backend_->raw_tank(target, now);
    if (!raw.present || raw.unit == 0) {
      finish({CommandResult::DataUnavailable, 2});
      return;
    }
    const float capacity = argument / 100.0f;
    if (argument == kNever32 || argument <= 8000 ||
        !(capacity > capacity - 40 && capacity - 40 > capacity - 80 &&
          capacity - 80 > 0)) {
      finish({CommandResult::InvalidArgument, 1});
      return;
    }
    if (staging_.stage != TankStage::Idle && staging_.stage != TankStage::Committed &&
        staging_.stage != TankStage::Aborted) {
      finish({CommandResult::InvalidState, 6});
      return;
    }
    if (!next_calibration_) {
      finish({CommandResult::InternalError, 6});
      return;
    }
    staging_ = {};
    staging_.target = target;
    staging_.id = next_calibration_++;
    staging_.owner = owner;
    staging_.capacity = argument;
    staging_.unit = raw.unit;
    staging_.base_revision = backend_->tank_revision(target);
    staging_.stage = TankStage::Collecting;
    staging_.result = CommandResult::Ok;
    finish({CommandResult::Ok, 0, staging_.id});
    return;
  }
  if (!argument || argument != staging_.id || target != staging_.target ||
      owner != staging_.owner) {
    finish({CommandResult::InvalidArgument, 6});
    return;
  }
  if (action == 2) {
    if (staging_.stage != TankStage::Collecting || staging_.count >= 4) {
      finish({CommandResult::InvalidState, 3});
      return;
    }
    capture_pending_ = true;
    capture(now);
  } else if (action == 3) {
    if (!staging_.count || (staging_.stage != TankStage::Collecting &&
        staging_.stage != TankStage::Ready && staging_.stage != TankStage::Error)) {
      finish({CommandResult::InvalidState, 3});
      return;
    }
    --staging_.count;
    staging_.points[staging_.count] = 0;
    staging_.stage = TankStage::Collecting;
    staging_.result = CommandResult::Ok;
    finish({CommandResult::Ok, 0, staging_.count});
  } else if (action == 4) {
    if (staging_.count != 4 || (staging_.stage != TankStage::Ready &&
        staging_.stage != TankStage::Error)) {
      finish({CommandResult::InvalidState, 3});
      return;
    }
    if (!valid_points(staging_.points)) {
      staging_.result = CommandResult::CalibrationInvalid;
      finish({staging_.result, 3});
      return;
    }
    if (backend_->tank_revision(target) != staging_.base_revision) {
      staging_.stage = TankStage::Error;
      staging_.result = CommandResult::Conflict;
      finish({staging_.result, 6});
      return;
    }
    staging_.stage = TankStage::Committing;
    const auto outcome = backend_->commit_tank(target, staging_.capacity,
        staging_.points, staging_.base_revision, now);
    staging_.stage = outcome.result == CommandResult::Ok ? TankStage::Committed
                                                        : TankStage::Error;
    staging_.result = outcome.result;
    finish(outcome);
  } else {
    if (staging_.stage == TankStage::Committed || staging_.stage == TankStage::Idle) {
      finish({CommandResult::InvalidState, 6});
      return;
    }
    staging_.stage = TankStage::Aborted;
    staging_.count = 0;
    staging_.capacity = kNever32;
    staging_.points = {};
    staging_.unit = 0;
    staging_.result = CommandResult::Ok;
    finish({CommandResult::Ok});
  }
}
void DisplayModbusState::tick(uint64_t now) {
  if (phase_ != Phase::Running) return;
  if (capture_pending_) {
    capture(now);
    return;
  }
  const uint16_t code = command_[1];
  const uint32_t argument = join_words(command_[2], command_[3]);
  if (code == 0) {
    finish({argument ? CommandResult::InvalidArgument : CommandResult::Idle,
            static_cast<uint16_t>(argument ? 1 : 0)});
  } else if (code == 2 || code == 3) {
    if (argument) {
      finish({CommandResult::InvalidArgument, 1});
      return;
    }
    staging_ = {};
    session_ = code == 2 ? join_words(command_[6], command_[7]) : 0;
    next_sequence_ = 1;
    finish({CommandResult::Ok, 0, session_});
  } else if (code == 1) {
    const auto alarm = backend_ ? backend_->alarms(now) : AlarmSnapshot{};
    if (!alarm.present || !alarm.ack_supported) {
      finish({CommandResult::Rejected, 2});
    } else if (!argument || (argument & ~kSupportedAlarms)) {
      finish({CommandResult::InvalidArgument, 1});
    } else if (alarm.quality != Quality::Valid) {
      const auto result = alarm.quality == Quality::Stale ? CommandResult::DataStale :
                          alarm.quality == Quality::Invalid ? CommandResult::InvalidMeasurement :
                          CommandResult::DataUnavailable;
      finish({result, 2});
    } else if (alarm.generation != command_[8]) {
      finish({CommandResult::Conflict, 5});
    } else if (!(argument & alarm.active)) {
      finish({CommandResult::NotActive});
    } else if (!(argument & alarm.active & ~alarm.acknowledged)) {
      finish({CommandResult::Ok});
    } else {
      const auto eligible = argument & alarm.active & alarm.quittable & ~alarm.acknowledged;
      finish(eligible ? backend_->acknowledge(eligible, command_[8], now)
                      : Outcome{CommandResult::Rejected});
    }
  } else if (code >= 0x0101 && code <= 0x0103) {
    finish(backend_ ? backend_->rpm_command(code, argument, now)
                   : Outcome{CommandResult::DataUnavailable, 2});
  } else if ((code >= 0x0201 && code <= 0x0205) ||
             (code >= 0x0301 && code <= 0x0305)) {
    tank_command(code, argument, now);
  } else {
    finish({CommandResult::InvalidCommand, 1});
  }
}

void DisplayModbusState::overlays(RegisterImage& image, uint64_t now) const {
  const auto alarm = backend_ ? backend_->alarms(now) : AlarmSnapshot{};
  image.word(0x0000, 2);
  image.word(0x0001, 0);
  image.word(0x0002, (initialized_ ? 1 : 0) | (alarm.present ? 8 : 0) |
      (initialized_ && communication_ != CommunicationState::Fault ? 16 : 0) |
      (communication_ == CommunicationState::Fault ? 0x8000 : 0));
  image.word(0x0003, 0);
  image.u32(0x0004, boot_id_);
  image.word(0x00d0, FIRMWARE_VERSION_MAJOR);
  image.word(0x00d1, FIRMWARE_VERSION_MINOR);
  image.word(0x00d2, FIRMWARE_VERSION_PATCH);
  image.u32(0x00d3, FIRMWARE_GIT_HASH);
  image.word(0x00d5, FIRMWARE_BUILD_FLAGS);
  image.u32(0x0070, alarm.active);
  image.u32(0x0072, alarm.acknowledged);
  image.word(0x0074, alarm.generation);
  image.word(0x0075, (alarm.present ? 1 : 0) | (alarm.active ? 2 : 0) |
      ((alarm.active & ~alarm.acknowledged) ? 4 : 0) |
      (alarm.horn ? 8 : 0) | (alarm.ack_supported ? 16 : 0));
  image.word(0x0076, static_cast<uint16_t>(alarm.quality));
  image.u32(0x0077, alarm.age);
  image.u32(0x0079, alarm.quittable);
  image.word(0x0090, last_terminal_sequence_);
  image.word(0x0091, static_cast<uint16_t>(last_terminal_result_));
  image.word(0x0092, static_cast<uint16_t>(communication_));
  image.u32(0x0093, initialized_ ? static_cast<uint32_t>((now - initialized_at_) / 1000) : 0);
  image.u32(0x0100, phase_ == Phase::Idle ? 0 : join_words(command_[4], command_[5]));
  image.u32(0x0102, phase_ == Phase::Idle ? 0 : join_words(command_[6], command_[7]));
  image.word(0x0104, command_[0]);
  image.word(0x0105, command_[1]);
  image.u32(0x0106, join_words(command_[2], command_[3]));
  image.word(0x0108, static_cast<uint16_t>(phase_));
  image.word(0x0109, static_cast<uint16_t>(outcome_.result));
  image.word(0x010a, outcome_.detail);
  image.u32(0x010b, outcome_.value);
  image.word(0x010d, command_[8]);
  image.word(0x0200, staging_.target);
  image.word(0x0201, static_cast<uint16_t>(staging_.stage));
  image.word(0x0202, staging_.count);
  image.word(0x0203, (1u << staging_.count) - 1);
  image.u32(0x0204, staging_.id);
  image.u32(0x0206, staging_.owner);
  image.u32(0x0208, staging_.capacity);
  const auto raw = backend_ && staging_.target && staging_.stage != TankStage::Aborted
      ? backend_->raw_tank(staging_.target, now) : RawTank{};
  image.u32(0x020a, raw.last_valid_ms ? float_bits(raw.value) : kNeverFloat);
  image.word(0x020c, static_cast<uint16_t>(raw.quality));
  image.u32(0x020d, source_age(now, raw.last_valid_ms));
  image.word(0x020f, raw.unit);
  for (unsigned i = 0; i < 4; ++i)
    image.u32(0x0210 + 2 * i, i < staging_.count ? float_bits(staging_.points[i]) : kNeverFloat);
  image.u32(0x0218, backend_ && staging_.target ? backend_->tank_revision(staging_.target) : 0);
  image.word(0x021a, static_cast<uint16_t>(staging_.result));
  image.word(0x021b, (backend_ && staging_.target &&
      (backend_->tank_flags(staging_.target) & 1) ? 1 : 0) | (raw.present ? 2 : 0));
}
bool DisplayModbusState::read_inputs(uint16_t address, size_t count,
                                     uint16_t* output, uint64_t now) const {
  auto image = image_;
  overlays(image, now);
  return image.read(address, count, output);
}

}  // namespace modbus
}  // namespace halmet
