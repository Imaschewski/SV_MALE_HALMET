#ifndef HALMET_DISPLAY_MODBUS_STATE_H_
#define HALMET_DISPLAY_MODBUS_STATE_H_

#include <array>
#include <cstddef>
#include <cstdint>

namespace halmet {
namespace modbus {

constexpr uint16_t high_word(uint32_t value) { return value >> 16; }
constexpr uint16_t low_word(uint32_t value) { return value & 0xffff; }
constexpr uint32_t join_words(uint16_t high, uint16_t low) {
  return (uint32_t{high} << 16) | low;
}
constexpr uint32_t kSupportedAlarms = 0x1f;
constexpr uint16_t kCommandStart = 0x1000;
constexpr size_t kCommandWords = 4;

enum class CommandResult : uint16_t {
  Idle = 0, Ok = 1, InvalidCommand = 2, InvalidArgument = 3,
  NotActive = 4, Rejected = 5, InternalError = 6
};
enum class CommunicationState : uint16_t {
  Initializing = 0, Ready = 1, Degraded = 2, Fault = 3
};

struct AlarmSnapshot {
  uint32_t active = 0;
  uint32_t acknowledged = 0;
  uint32_t quittable = 0;
  uint16_t generation = 0;
  bool horn = false;
  bool ack_supported = false;
};

class AlarmBackend {
 public:
  virtual ~AlarmBackend() = default;
  virtual AlarmSnapshot snapshot() const = 0;
  virtual CommandResult acknowledge(uint32_t mask) = 0;
};

class DisplayModbusState {
 public:
  explicit DisplayModbusState(AlarmBackend* backend = nullptr)
      : backend_(backend) {}

  void ready(uint64_t now_seconds) {
    initialized_at_ = now_seconds;
    initialized_ = true;
    communication_ = backend_ ? CommunicationState::Ready
                             : CommunicationState::Degraded;
  }
  void fault() { communication_ = CommunicationState::Fault; }

  bool read_inputs(uint16_t address, size_t count, uint16_t* output,
                   uint64_t now_seconds) const {
    if (!valid_input_range(address, count)) {
      return false;
    }
    const auto alarm = backend_ ? backend_->snapshot() : AlarmSnapshot{};
    const uint32_t uptime = initialized_
        ? static_cast<uint32_t>(now_seconds - initialized_at_) : 0;
    for (size_t i = 0; i < count; ++i) {
      const auto reg = static_cast<uint16_t>(address + i);
      switch (reg) {
        case 0x0000: case 0x0001: output[i] = 1; break;
        case 0x0002:
          output[i] = (initialized_ ? 0x0001 : 0) |
                      (backend_ ? 0x0008 : 0) |
                      (initialized_ && communication_ != CommunicationState::Fault
                           ? 0x0010 : 0) |
                      (communication_ == CommunicationState::Fault ? 0x8000 : 0);
          break;
        case 0x0003: output[i] = 0; break;
        case 0x0070: output[i] = high_word(alarm.active); break;
        case 0x0071: output[i] = low_word(alarm.active); break;
        case 0x0072: output[i] = high_word(alarm.acknowledged); break;
        case 0x0073: output[i] = low_word(alarm.acknowledged); break;
        case 0x0074: output[i] = alarm.generation; break;
        case 0x0075:
          output[i] = (backend_ ? 1 : 0) | (alarm.active ? 2 : 0) |
                      ((alarm.active & ~alarm.acknowledged) ? 4 : 0) |
                      (alarm.horn ? 8 : 0) | (alarm.ack_supported ? 16 : 0);
          break;
        case 0x0090: output[i] = completed_sequence_; break;
        case 0x0091: output[i] = static_cast<uint16_t>(result_); break;
        case 0x0092: output[i] = static_cast<uint16_t>(communication_); break;
        case 0x0093: output[i] = high_word(uptime); break;
        case 0x0094: output[i] = low_word(uptime); break;
      }
    }
    return true;
  }

  bool read_holding(uint16_t address, size_t count, uint16_t* output) const {
    if (count == 0 || address < kCommandStart ||
        uint32_t{address} + count > kCommandStart + kCommandWords) {
      return false;
    }
    for (size_t i = 0; i < count; ++i) {
      output[i] = command_[address - kCommandStart + i];
    }
    return true;
  }

  bool write_command(uint16_t address, size_t count, const uint16_t* words) {
    if (address != kCommandStart || count != kCommandWords) {
      return false;
    }
    for (size_t i = 0; i < kCommandWords; ++i) {
      command_[i] = words[i];
    }
    const uint16_t sequence = words[0];
    auto& cached = results_[sequence];
    if (cached != 0) {
      result_ = static_cast<CommandResult>(cached - 1);
    } else {
      result_ = execute(words[1], join_words(words[2], words[3]));
      cached = static_cast<uint8_t>(result_) + 1;
    }
    completed_sequence_ = sequence;
    return true;
  }

 private:
  static bool valid_input_range(uint16_t address, size_t count) {
    const uint32_t end = uint32_t{address} + count;
    return count > 0 && ((address <= 0x0003 && end <= 0x0004) ||
           (address >= 0x0070 && end <= 0x0076) ||
           (address >= 0x0090 && end <= 0x0095));
  }

  CommandResult execute(uint16_t code, uint32_t mask) {
    if (code == 0) {
      return mask == 0 ? CommandResult::Idle : CommandResult::InvalidArgument;
    }
    if (code != 1) {
      return CommandResult::InvalidCommand;
    }
    if (mask == 0 || (mask & ~kSupportedAlarms)) {
      return CommandResult::InvalidArgument;
    }
    if (!backend_) {
      return CommandResult::Rejected;
    }
    const auto alarm = backend_->snapshot();
    if (!alarm.ack_supported) {
      return CommandResult::Rejected;
    }
    if ((mask & alarm.active) == 0) {
      return CommandResult::NotActive;
    }
    const uint32_t eligible = mask & alarm.active & alarm.quittable;
    if (eligible == 0) {
      return CommandResult::Rejected;
    }
    return backend_->acknowledge(eligible);
  }

  AlarmBackend* backend_;
  // One cached result per uint16 sequence prevents even delayed replay in a boot.
  std::array<uint8_t, 65536> results_{};
  std::array<uint16_t, kCommandWords> command_{};
  uint16_t completed_sequence_ = 0;
  CommandResult result_ = CommandResult::Idle;
  CommunicationState communication_ = CommunicationState::Initializing;
  uint64_t initialized_at_ = 0;
  bool initialized_ = false;
};

}  // namespace modbus
}  // namespace halmet

#endif
