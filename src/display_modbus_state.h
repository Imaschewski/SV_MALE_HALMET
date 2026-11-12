#ifndef HALMET_DISPLAY_MODBUS_STATE_H_
#define HALMET_DISPLAY_MODBUS_STATE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace halmet {
namespace modbus {

constexpr uint16_t high_word(uint32_t value) { return value >> 16; }
constexpr uint16_t low_word(uint32_t value) { return value & 0xffff; }
constexpr uint32_t join_words(uint16_t high, uint16_t low) {
  return (uint32_t{high} << 16) | low;
}
constexpr uint32_t kSupportedAlarms = 0x1f;
constexpr uint16_t kCommandStart = 0x1000;
constexpr size_t kCommandWords = 9;
constexpr uint32_t kNever32 = 0xffffffff;
constexpr uint32_t kNeverFloat = 0x7fc00000;

struct RegisterBlock {
  uint16_t address;
  uint16_t count;
};
inline constexpr std::array<RegisterBlock, 17> kInputBlocks{{
    {0x0000, 12}, {0x0010, 11}, {0x0020, 11}, {0x0030, 9},
    {0x0040, 9}, {0x0050, 15}, {0x0060, 15}, {0x0070, 11},
    {0x0080, 16}, {0x0090, 5}, {0x00a0, 14}, {0x00b0, 12},
    {0x00c0, 5}, {0x00d0, 6}, {0x0100, 14}, {0x0200, 28}, {0x0230, 12}}};

enum class Quality : uint16_t { Valid = 0, Invalid = 1, Unavailable = 2, Stale = 3 };
enum class Exception : uint8_t {
  None = 0, IllegalFunction = 1, IllegalAddress = 2,
  IllegalValue = 3, Failure = 4, Busy = 6
};
enum class Phase : uint16_t { Idle = 0, Running = 1, Terminal = 2 };
enum class TankStage : uint16_t {
  Idle = 0, Collecting = 1, Ready = 2, Committing = 3,
  Committed = 4, Error = 5, Aborted = 6
};

enum class CommandResult : uint16_t {
  Idle = 0, Ok = 1, InvalidCommand = 2, InvalidArgument = 3,
  NotActive = 4, Rejected = 5, InternalError = 6, InvalidState = 7,
  DataUnavailable = 8, DataStale = 9, InvalidMeasurement = 10,
  CalibrationInvalid = 11, PersistenceError = 12, Conflict = 13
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
  bool present = false;
  Quality quality = Quality::Unavailable;
  uint32_t age = kNever32;
};

struct RawTank {
  bool present = false;
  uint16_t unit = 0;
  float value = 0;
  Quality quality = Quality::Unavailable;
  std::optional<uint64_t> last_valid_ms;
};

struct Outcome {
  CommandResult result;
  uint16_t detail = 0;
  uint32_t value = 0;
};

class RegisterImage {
 public:
  RegisterImage();
  bool read(uint16_t address, size_t count, uint16_t* output) const;
  void word(uint16_t address, uint16_t value);
  void u32(uint16_t address, uint32_t value);
  void u64(uint16_t address, uint64_t value);
  void scalar(uint16_t address, unsigned width, bool is_signed,
              std::optional<double> value, double scale, Quality quality,
              uint16_t quality_address, uint16_t age_address, uint32_t age);
  void floating(uint16_t address, std::optional<float> value, Quality quality,
                uint16_t quality_address, uint16_t age_address, uint32_t age);
 private:
  static std::optional<size_t> index(uint16_t address);
  std::array<uint16_t, 205> words_{};
};

uint32_t float_bits(float value);
float bits_float(uint32_t value);
uint32_t source_age(uint64_t now_ms, std::optional<uint64_t> last_valid_ms);

class CommandBackend {
 public:
  virtual ~CommandBackend() = default;
  virtual AlarmSnapshot alarms(uint64_t now_ms) const = 0;
  virtual Outcome acknowledge(uint32_t mask, uint16_t generation,
                              uint64_t now_ms) = 0;
  virtual Outcome rpm_command(uint16_t code, uint32_t argument,
                              uint64_t now_ms) = 0;
  virtual RawTank raw_tank(uint16_t target, uint64_t now_ms) const = 0;
  virtual uint32_t tank_revision(uint16_t target) const = 0;
  virtual uint16_t tank_flags(uint16_t target) const = 0;
  virtual Outcome commit_tank(uint16_t target, uint32_t capacity,
                              const std::array<float, 4>& points,
                              uint32_t expected_revision, uint64_t now_ms) = 0;
};

class DisplayModbusState {
 public:
  explicit DisplayModbusState(CommandBackend* backend = nullptr) : backend_(backend) {}
  void ready(uint64_t now_ms, uint32_t boot_id);
  void fault() { communication_ = CommunicationState::Fault; }
  void publish(const RegisterImage& image) { image_ = image; }
  bool read_inputs(uint16_t address, size_t count, uint16_t* output,
                   uint64_t now_ms) const;
  bool read_holding(uint16_t address, size_t count, uint16_t* output) const;
  Exception write_command(uint16_t address, size_t count,
                          const uint16_t* words, uint64_t now_ms);
  void tick(uint64_t now_ms);
  Phase phase() const { return phase_; }
  CommandResult result() const { return outcome_.result; }

 private:
  struct Staging {
    uint16_t target = 0;
    TankStage stage = TankStage::Idle;
    uint32_t id = 0;
    uint32_t owner = 0;
    uint32_t capacity = kNever32;
    uint32_t base_revision = 0;
    uint16_t unit = 0;
    uint16_t count = 0;
    std::array<float, 4> points{};
    CommandResult result = CommandResult::Idle;
  };
  static bool valid_points(const std::array<float, 4>& points);
  void finish(Outcome outcome);
  void tank_command(uint16_t code, uint32_t argument, uint64_t now_ms);
  void capture(uint64_t now_ms);
  void overlays(RegisterImage& image, uint64_t now_ms) const;
  CommandBackend* backend_;
  RegisterImage image_;
  std::array<uint16_t, kCommandWords> command_{};
  Phase phase_ = Phase::Idle;
  Outcome outcome_{CommandResult::Idle};
  uint16_t last_terminal_sequence_ = 0;
  CommandResult last_terminal_result_ = CommandResult::Idle;
  Staging staging_;
  uint32_t boot_id_ = 0;
  uint32_t session_ = 0;
  uint32_t last_session_ = 0;
  uint32_t next_sequence_ = 1;
  uint32_t next_calibration_ = 1;
  bool capture_pending_ = false;
  CommunicationState communication_ = CommunicationState::Initializing;
  uint64_t initialized_at_ = 0;
  uint64_t accepted_at_ = 0;
  bool initialized_ = false;
};

}  // namespace modbus
}  // namespace halmet

#endif
