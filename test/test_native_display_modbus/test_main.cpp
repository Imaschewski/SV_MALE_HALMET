#include <unity.h>
#include <cmath>
#include <limits>
#include <functional>
#include "../native_support/clock.h"

#include "../../src/display_modbus_state.h"
#include "../../src/modbus_config_store.h"
#include "../../src/display_modbus_backend.h"
#include "../../src/n2k_receiver.h"
#include "firmware_build.h"

using namespace halmet::modbus;

namespace {
class Backend : public CommandBackend {
 public:
  AlarmSnapshot alarm;
  RawTank raw;
  uint32_t revision = 0;
  uint32_t stored_capacity = 15000;
  unsigned ack_calls = 0;
  unsigned commit_calls = 0;
  unsigned rpm_calls = 0;
  bool persistence_ok = true;
  std::function<void()> on_rpm;
  AlarmSnapshot alarms(uint64_t) const override { return alarm; }
  Outcome acknowledge(uint32_t mask, uint16_t generation, uint64_t) override {
    if (generation != alarm.generation) return {CommandResult::Conflict, 5};
    ++ack_calls;
    alarm.acknowledged |= mask;
    ++alarm.generation;
    return {CommandResult::Ok, 0, mask};
  }
  Outcome rpm_command(uint16_t, uint32_t argument, uint64_t) override {
    ++rpm_calls;
    if (on_rpm) on_rpm();
    return {CommandResult::Ok, 0, argument};
  }
  RawTank raw_tank(uint16_t, uint64_t) const override { return raw; }
  uint32_t tank_revision(uint16_t) const override { return revision; }
  uint16_t tank_flags(uint16_t) const override { return revision ? 1 : 2; }
  Outcome commit_tank(uint16_t, uint32_t capacity, const std::array<float, 4>&,
                      uint32_t expected, uint64_t) override {
    ++commit_calls;
    if (expected != revision) return {CommandResult::Conflict, 6};
    if (!persistence_ok) return {CommandResult::PersistenceError, 4};
    stored_capacity = capacity;
    return {CommandResult::Ok, 0, ++revision};
  }
};
Backend backend;
DisplayModbusState state(&backend);
constexpr uint32_t boot = 0x12345678;

std::array<uint16_t, 9> envelope(uint16_t sequence, uint16_t code,
                               uint32_t argument = 0, uint32_t session = 1,
                               uint16_t generation = 0) {
  return {{sequence, code, high_word(argument), low_word(argument),
           high_word(boot), low_word(boot), high_word(session), low_word(session),
           generation}};
}
Exception send(const std::array<uint16_t, 9>& words, uint64_t now = 1000) {
  return state.write_command(0x1000, words.size(), words.data(), now);
}
void accept(uint16_t sequence, uint16_t code, uint32_t argument = 0,
            uint64_t now = 1000, uint16_t generation = 0) {
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(
      envelope(sequence, code, argument, 1, generation), now)));
  state.tick(now);
}
void open() { accept(0, 2); }
void result(CommandResult expected) {
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>(expected),
                          static_cast<uint16_t>(state.result()));
}
void register_map_and_initial_values() {
  size_t total = 0;
  for (const auto& block : kInputBlocks) {
    uint16_t words[28]{};
    TEST_ASSERT_TRUE(state.read_inputs(block.address, block.count, words, 1000));
    total += block.count;
  }
  TEST_ASSERT_EQUAL_UINT32(205, total);
  uint16_t words[28]{};
  TEST_ASSERT_TRUE(state.read_inputs(0, 12, words, 1000));
  TEST_ASSERT_EQUAL_UINT16(2, words[0]);
  TEST_ASSERT_EQUAL_UINT16(0, words[1]);
  TEST_ASSERT_EQUAL_HEX32(boot, join_words(words[4], words[5]));
  TEST_ASSERT_FALSE(state.read_inputs(0x000b, 2, words, 1000));
  TEST_ASSERT_FALSE(state.read_inputs(0x0095, 1, words, 1000));
  TEST_ASSERT_FALSE(state.read_inputs(0xffff, 2, words, 1000));
  TEST_ASSERT_FALSE(state.read_inputs(0, 0, words, 1000));
  TEST_ASSERT_TRUE(state.read_inputs(0x0010, 11, words, 1000));
  TEST_ASSERT_EQUAL_HEX32(0x80000000, join_words(words[0], words[1]));
  TEST_ASSERT_EQUAL_UINT16(2, words[4]);
  TEST_ASSERT_EQUAL_HEX32(kNever32, join_words(words[5], words[6]));
  TEST_ASSERT_TRUE(state.read_inputs(0x0200, 28, words, 1000));
  TEST_ASSERT_EQUAL_UINT16(0, words[0]);
  TEST_ASSERT_EQUAL_HEX32(kNever32, join_words(words[8], words[9]));
  TEST_ASSERT_EQUAL_HEX32(kNeverFloat, join_words(words[10], words[11]));
}
void firmware_build_encoding_preserves_protocol_and_boot() {
  uint16_t words[12]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x00d0, 6, words, 1000));
  TEST_ASSERT_EQUAL_UINT16(FIRMWARE_VERSION_MAJOR, words[0]);
  TEST_ASSERT_EQUAL_UINT16(FIRMWARE_VERSION_MINOR, words[1]);
  TEST_ASSERT_EQUAL_UINT16(FIRMWARE_VERSION_PATCH, words[2]);
  TEST_ASSERT_EQUAL_HEX32(FIRMWARE_GIT_HASH, join_words(words[3], words[4]));
  TEST_ASSERT_EQUAL_UINT16(FIRMWARE_BUILD_FLAGS, words[5]);
  TEST_ASSERT_TRUE(join_words(words[3], words[4]) <= 0x0fffffffu);
  TEST_ASSERT_FALSE(state.read_inputs(0x00d5, 2, words, 1000));
  TEST_ASSERT_TRUE(state.read_inputs(0, 12, words, 1000));
  TEST_ASSERT_EQUAL_UINT16(2, words[0]);
  TEST_ASSERT_EQUAL_UINT16(0, words[1]);
  TEST_ASSERT_EQUAL_UINT16(0, words[3]);
  TEST_ASSERT_EQUAL_HEX32(boot, join_words(words[4], words[5]));
}
void coding_bounds_and_age() {
  RegisterImage image;
  uint16_t words[16]{};
  image.scalar(0x00a7, 1, true, -12.25, 10, Quality::Valid, 0x00ab, 0x00ac, 7);
  TEST_ASSERT_TRUE(image.read(0x00a7, 7, words));
  TEST_ASSERT_EQUAL_HEX16(static_cast<uint16_t>(-123), words[0]);
  TEST_ASSERT_EQUAL_UINT16(0, words[4]);
  image.scalar(0x00a7, 1, true, -3276.8, 10, Quality::Valid, 0x00ab, 0x00ac, 8);
  TEST_ASSERT_TRUE(image.read(0x00a7, 7, words));
  TEST_ASSERT_EQUAL_HEX16(static_cast<uint16_t>(-123), words[0]);
  TEST_ASSERT_EQUAL_UINT16(1, words[4]);
  image.scalar(0x0030, 2, false, 429496729.4, 10, Quality::Valid, 0x0032, 0x0033, 0);
  TEST_ASSERT_TRUE(image.read(0x0030, 5, words));
  TEST_ASSERT_EQUAL_HEX32(0xfffffffe, join_words(words[0], words[1]));
  image.scalar(0x0030, 2, false, 429496729.5, 10, Quality::Valid, 0x0032, 0x0033, 0);
  TEST_ASSERT_TRUE(image.read(0x0030, 5, words));
  TEST_ASSERT_EQUAL_UINT16(1, words[2]);
  image.scalar(0x0080, 1, false, 0, 100, Quality::Valid, 0x0081, 0x0082, 0);
  TEST_ASSERT_TRUE(image.read(0x0080, 4, words));
  TEST_ASSERT_EQUAL_UINT16(0, words[0]);
  TEST_ASSERT_EQUAL_UINT16(0, words[1]);
  image.floating(0x0230, 2.5f, Quality::Valid, 0x0232, 0x0233, 0);
  TEST_ASSERT_TRUE(image.read(0x0230, 5, words));
  TEST_ASSERT_EQUAL_HEX32(0x40200000, join_words(words[0], words[1]));
  image.floating(0x0230, std::numeric_limits<float>::infinity(), Quality::Valid,
                 0x0232, 0x0233, 0);
  TEST_ASSERT_TRUE(image.read(0x0230, 5, words));
  TEST_ASSERT_EQUAL_UINT16(1, words[2]);
  image.u64(0x0020, 0x0123456789abcdefULL);
  TEST_ASSERT_TRUE(image.read(0x0020, 4, words));
  TEST_ASSERT_EQUAL_HEX16(0x0123, words[0]);
  TEST_ASSERT_EQUAL_HEX16(0xcdef, words[3]);
  TEST_ASSERT_EQUAL_HEX32(kNever32, source_age(2000, std::nullopt));
  TEST_ASSERT_EQUAL_UINT32(1, source_age(2999, 1000));
  TEST_ASSERT_EQUAL_HEX32(0xfffffffe, source_age(UINT64_MAX, 0));
  TEST_ASSERT_EQUAL_FLOAT(-1.5f, bits_float(float_bits(-1.5f)));
}
void acceptance_replay_and_busy() {
  open();
  auto words = envelope(1, 0x0101, float_bits(2));
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(words)));
  TEST_ASSERT_EQUAL_UINT16(1, static_cast<uint16_t>(state.phase()));
  TEST_ASSERT_EQUAL_UINT32(0, backend.rpm_calls);
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(words)));
  TEST_ASSERT_EQUAL_UINT8(6, static_cast<uint8_t>(send(envelope(2, 0))));
  state.tick(1001);
  result(CommandResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(1, backend.rpm_calls);
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(words)));
  state.tick(1002);
  TEST_ASSERT_EQUAL_UINT32(1, backend.rpm_calls);
  words[3] ^= 1;
  TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(send(words)));
  TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(send(envelope(3, 0))));
  TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(send(envelope(0, 2))));
  auto wrong_boot = envelope(2, 0);
  wrong_boot[5] ^= 1;
  TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(send(wrong_boot)));
  TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(send(envelope(2, 0, 0, 2))));
  uint16_t echo[14]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x0100, 14, echo, 1002));
  TEST_ASSERT_EQUAL_HEX32(boot, join_words(echo[0], echo[1]));
  TEST_ASSERT_EQUAL_UINT16(1, echo[4]);
  TEST_ASSERT_EQUAL_HEX32(float_bits(2), join_words(echo[6], echo[7]));
  TEST_ASSERT_EQUAL_UINT16(2, echo[8]);
  TEST_ASSERT_EQUAL_UINT16(1, echo[9]);
}
void shape_fault_and_sequence_exhaustion() {
  auto words = envelope(0, 2);
  TEST_ASSERT_EQUAL_UINT8(2, static_cast<uint8_t>(
      state.write_command(0x1001, 9, words.data(), 1000)));
  TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(
      state.write_command(0x1000, 4, words.data(), 1000)));
  open();
  for (uint32_t sequence = 1; sequence <= 65535; ++sequence)
    accept(static_cast<uint16_t>(sequence), 0);
  TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(send(envelope(0, 0))));
  auto next = envelope(0, 2, 0, 2);
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(next)));
  state.tick(1001);
  state.fault();
  TEST_ASSERT_EQUAL_UINT8(4, static_cast<uint8_t>(send(envelope(1, 0, 0, 2))));
}
void alarm_quality_generation_and_partial_ack() {
  open();
  accept(1, 1, 0);
  result(CommandResult::Rejected);
  backend.alarm = {0x11, 0, 0x10, 7, true, true, true, Quality::Valid, 0};
  accept(2, 1, 0x20, 1000, 7);
  result(CommandResult::InvalidArgument);
  accept(3, 1, 0x11, 1000, 6);
  result(CommandResult::Conflict);
  accept(4, 1, 0x13, 1000, 7);
  result(CommandResult::Ok);
  TEST_ASSERT_EQUAL_HEX32(0x10, backend.alarm.acknowledged);
  TEST_ASSERT_EQUAL_UINT32(1, backend.ack_calls);
  accept(5, 1, 0x10, 1000, 8);
  result(CommandResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(1, backend.ack_calls);
  backend.alarm.quality = Quality::Stale;
  accept(6, 1, 1, 1000, 8);
  result(CommandResult::DataStale);
  backend.alarm.quality = Quality::Unavailable;
  accept(7, 1, 1, 1000, 8);
  result(CommandResult::DataUnavailable);
  backend.alarm.quality = Quality::Invalid;
  accept(8, 1, 1, 1000, 8);
  result(CommandResult::InvalidMeasurement);
}
void begin_capture_and_commit() {
  open();
  accept(1, 0x0201, 15000);
  result(CommandResult::DataUnavailable);
  backend.raw = {true, 1, 0, Quality::Valid, 1000};
  accept(2, 0x0201, 8000);
  result(CommandResult::InvalidArgument);
  accept(3, 0x0201, 15000);
  result(CommandResult::Ok);
  accept(4, 0x0201, 15000);
  result(CommandResult::InvalidState);
  uint64_t now = 2000;
  for (uint16_t point = 0; point < 4; ++point) {
    accept(5 + point, 0x0202, 1, now);
    TEST_ASSERT_EQUAL_UINT16(1, static_cast<uint16_t>(state.phase()));
    backend.raw.value = 100 - 10 * point;
    backend.raw.last_valid_ms = now + 1;
    state.tick(now + 1);
    result(CommandResult::Ok);
    auto duplicate = envelope(5 + point, 0x0202, 1);
    TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(duplicate, now + 2)));
    state.tick(now + 2);
    now += 1000;
  }
  backend.persistence_ok = false;
  accept(9, 0x0204, 1, now);
  result(CommandResult::PersistenceError);
  TEST_ASSERT_EQUAL_UINT32(0, backend.revision);
  TEST_ASSERT_EQUAL_UINT32(15000, backend.stored_capacity);
  uint16_t staging[28]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x0200, 28, staging, now));
  TEST_ASSERT_EQUAL_UINT16(15, staging[3]);
  TEST_ASSERT_EQUAL_UINT16(5, staging[1]);
  backend.persistence_ok = true;
  accept(10, 0x0204, 1, now);
  result(CommandResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(1, backend.revision);
  accept(11, 0x0204, 1, now);
  result(CommandResult::InvalidState);
  TEST_ASSERT_EQUAL_UINT32(2, backend.commit_calls);
  accept(12, 0x0205, 1, now);
  result(CommandResult::InvalidState);
}
void timeout_repeat_abort_and_owner() {
  open();
  backend.raw = {true, 2, 0, Quality::Valid, 1000};
  accept(1, 0x0301, 20000);
  accept(2, 0x0302, 1, 2000);
  state.tick(6999);
  TEST_ASSERT_EQUAL_UINT16(1, static_cast<uint16_t>(state.phase()));
  state.tick(7000);
  result(CommandResult::DataStale);
  accept(3, 0x0302, 1, 8000);
  backend.raw.last_valid_ms = 8001;
  backend.raw.value = 1.25;
  state.tick(8001);
  result(CommandResult::Ok);
  accept(4, 0x0303, 1, 8002);
  result(CommandResult::Ok);
  accept(5, 0x0303, 1, 8003);
  result(CommandResult::InvalidState);
  accept(6, 0x0305, 1, 8004);
  result(CommandResult::Ok);
  accept(7, 0x0305, 1, 8005);
  result(CommandResult::Ok);
  uint16_t staging[28]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x0200, 28, staging, 8005));
  TEST_ASSERT_EQUAL_UINT16(6, staging[1]);
  TEST_ASSERT_EQUAL_UINT16(0, staging[3]);
  TEST_ASSERT_EQUAL_HEX32(kNever32, join_words(staging[8], staging[9]));
  TEST_ASSERT_EQUAL_HEX32(kNeverFloat, join_words(staging[16], staging[17]));
  accept(8, 3, 0, 8006);
  TEST_ASSERT_TRUE(state.read_inputs(0x0200, 28, staging, 8006));
  TEST_ASSERT_EQUAL_UINT16(0, staging[0]);
  TEST_ASSERT_EQUAL_UINT16(0, staging[1]);
}
void uptime_modulo_and_unknown_alarm() {
  uint16_t words[11]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x0093, 2, words,
      1000 + uint64_t{0x100000000} * 1000));
  TEST_ASSERT_EQUAL_UINT16(0, words[0]);
  TEST_ASSERT_EQUAL_UINT16(0, words[1]);
  TEST_ASSERT_TRUE(state.read_inputs(0x0070, 11, words, 1000));
  TEST_ASSERT_EQUAL_UINT16(0, words[5]);
  TEST_ASSERT_EQUAL_UINT16(2, words[6]);
  TEST_ASSERT_EQUAL_HEX32(kNever32, join_words(words[7], words[8]));
}
void capture_errors_and_exact_deadline() {
  open();
  backend.raw = {true, 1, 1, Quality::Valid, 1000};
  accept(1, 0x0201, 15000);
  accept(2, 0x0202, 1, 2000);
  backend.raw.unit = 2;
  backend.raw.last_valid_ms = 2001;
  state.tick(2001);
  result(CommandResult::InvalidMeasurement);
  uint16_t staging[28]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x0200, 28, staging, 2001));
  TEST_ASSERT_EQUAL_UINT16(0, staging[3]);
  backend.raw.unit = 1;
  accept(3, 0x0202, 1, 3000);
  backend.raw.value = std::numeric_limits<float>::quiet_NaN();
  backend.raw.last_valid_ms = 3001;
  state.tick(3001);
  result(CommandResult::InvalidMeasurement);
  backend.raw.value = 10;
  accept(4, 0x0202, 1, 4000);
  backend.raw.last_valid_ms = 9000;
  state.tick(9000);
  result(CommandResult::Ok);
  accept(5, 0x0202, 1, 10000);
  backend.raw.last_valid_ms = 15001;
  state.tick(15001);
  result(CommandResult::DataStale);
  accept(6, 0x0202, 1, 16000);
  backend.raw.quality = Quality::Invalid;
  state.tick(21000);
  result(CommandResult::InvalidMeasurement);
  accept(7, 0x0202, 1, 22000);
  backend.raw.quality = Quality::Unavailable;
  state.tick(27000);
  result(CommandResult::DataUnavailable);
  TEST_ASSERT_TRUE(state.read_inputs(0x0200, 28, staging, 27000));
  TEST_ASSERT_EQUAL_UINT16(1, staging[3]);
}
void bad_curve_repeat_and_revision_conflict() {
  open();
  backend.raw = {true, 2, 1, Quality::Valid, 1000};
  accept(1, 0x0301, 15000);
  for (uint16_t point = 0; point < 4; ++point) {
    const uint64_t now = 2000 + point * 1000;
    accept(2 + point, 0x0302, 1, now);
    backend.raw.value = point == 3 ? 1.5f : point + 1.0f;
    backend.raw.last_valid_ms = now + 1;
    state.tick(now + 1);
  }
  result(CommandResult::CalibrationInvalid);
  accept(6, 0x0304, 1, 6000);
  result(CommandResult::CalibrationInvalid);
  TEST_ASSERT_EQUAL_UINT32(0, backend.commit_calls);
  accept(7, 0x0303, 1, 7000);
  result(CommandResult::Ok);
  accept(8, 0x0302, 1, 8000);
  backend.raw.value = 4;
  backend.raw.last_valid_ms = 8001;
  state.tick(8001);
  result(CommandResult::Ok);
  backend.revision = 1;
  accept(9, 0x0304, 1, 9000);
  result(CommandResult::Conflict);
  TEST_ASSERT_EQUAL_UINT32(0, backend.commit_calls);
  TEST_ASSERT_EQUAL_UINT32(15000, backend.stored_capacity);
  uint16_t staging[28]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x0200, 28, staging, 9000));
  TEST_ASSERT_EQUAL_UINT16(15, staging[3]);
  TEST_ASSERT_EQUAL_UINT16(5, staging[1]);
}
void ownership_and_calibration_id_lifetime() {
  open();
  backend.raw = {true, 1, 1, Quality::Valid, 1000};
  accept(1, 0x0201, 15000);
  accept(2, 0x0302, 1);
  result(CommandResult::InvalidArgument);
  accept(3, 0x0202, 2);
  result(CommandResult::InvalidArgument);
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(envelope(0, 2, 0, 2))));
  state.tick(1001);
  uint16_t staging[28]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x0200, 28, staging, 1001));
  TEST_ASSERT_EQUAL_UINT16(0, staging[0]);
  TEST_ASSERT_EQUAL_UINT16(0, staging[1]);
  TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(send(envelope(4, 0x0202, 1))));
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(envelope(1, 0x0201, 15000, 2))));
  state.tick(1002);
  TEST_ASSERT_TRUE(state.read_inputs(0x0200, 28, staging, 1002));
  TEST_ASSERT_EQUAL_UINT32(2, join_words(staging[4], staging[5]));
  TEST_ASSERT_EQUAL_UINT32(2, join_words(staging[6], staging[7]));
}
void accepted_business_rejections_consume_sequence() {
  open();
  accept(1, 0, 1);
  result(CommandResult::InvalidArgument);
  accept(2, 0xffff);
  result(CommandResult::InvalidCommand);
  accept(3, 0);
  result(CommandResult::Idle);
  TEST_ASSERT_EQUAL_UINT16(2, static_cast<uint16_t>(state.phase()));
  TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(send(envelope(1, 0, 1))));
}
void persisted_record_preserves_exact_numeric_values() {
  uint32_t random = 1234567;
  for (unsigned i = 0; i < 10000; ++i) {
    random = random * 1664525 + 1013904223;
    const uint32_t pattern = random & 0x7fffffff;
    if ((pattern & 0x7f800000) == 0x7f800000 || pattern == 0) continue;
    JsonDocument original, restored;
    original["factor"] = bits_float(pattern);
    original["capacity"] = uint32_t{123456789};
    original["revision"] = uint32_t{UINT32_MAX};
    std::string bytes, verified;
    TEST_ASSERT_TRUE(halmet::encode_modbus_config(original, bytes) > 0);
    TEST_ASSERT_FALSE(halmet::decode_modbus_config(restored, bytes.data(), bytes.size()));
    TEST_ASSERT_EQUAL_HEX32(pattern, float_bits(restored["factor"].as<float>()));
    TEST_ASSERT_EQUAL_UINT32(123456789, restored["capacity"].as<uint32_t>());
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, restored["revision"].as<uint32_t>());
    halmet::encode_modbus_config(restored, verified);
    TEST_ASSERT_TRUE(bytes == verified);
  }
  JsonDocument original, restored;
  const double hours = 1234567.123456789;
  original["hours"] = hours;
  auto points = original["points"].to<JsonArray>();
  for (uint32_t point = 0x3f800001; point <= 0x3f800004; ++point)
    points.add(bits_float(point));
  std::string bytes;
  halmet::encode_modbus_config(original, bytes);
  TEST_ASSERT_FALSE(halmet::decode_modbus_config(restored, bytes.data(), bytes.size()));
  TEST_ASSERT_EQUAL_DOUBLE(hours, restored["hours"].as<double>());
  for (unsigned i = 0; i < 4; ++i)
    TEST_ASSERT_EQUAL_HEX32(0x3f800001 + i, float_bits(restored["points"][i].as<float>()));
  TEST_ASSERT_TRUE(halmet::decode_modbus_config(restored, bytes.data(), bytes.size() - 1));
}
void incomplete_or_oversized_records_are_not_encoded() {
  struct FailingAllocator : ArduinoJson::Allocator {
    void* allocate(size_t) override { return nullptr; }
    void deallocate(void*) override {}
    void* reallocate(void*, size_t) override { return nullptr; }
  } allocator;
  JsonDocument incomplete(&allocator);
  incomplete["factor"] = 1.0f;
  TEST_ASSERT_TRUE(incomplete.overflowed());
  std::string bytes = "previous";
  TEST_ASSERT_EQUAL_UINT32(0, halmet::encode_modbus_config(incomplete, bytes));
  TEST_ASSERT_TRUE(bytes.empty());
  JsonDocument document;
  document["payload"] = std::string(4084, 'x');
  TEST_ASSERT_EQUAL_UINT32(halmet::kMaxModbusConfigBytes, measureMsgPack(document));
  TEST_ASSERT_EQUAL_UINT32(halmet::kMaxModbusConfigBytes,
                         halmet::encode_modbus_config(document, bytes));
  document["payload"] = std::string(4085, 'x');
  TEST_ASSERT_EQUAL_UINT32(0, halmet::encode_modbus_config(document, bytes));
  TEST_ASSERT_TRUE(bytes.empty());
}
void diagnostics_keep_last_terminal_result() {
  open();
  accept(1, 0, 1);
  auto command = envelope(2, 0x0101, float_bits(2));
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(command)));
  uint16_t words[5]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x0090, 5, words, 1000));
  TEST_ASSERT_EQUAL_UINT16(1, words[0]);
  TEST_ASSERT_EQUAL_UINT16(3, words[1]);
  state.tick(1001);
  TEST_ASSERT_TRUE(state.read_inputs(0x0090, 5, words, 1001));
  TEST_ASSERT_EQUAL_UINT16(2, words[0]);
  TEST_ASSERT_EQUAL_UINT16(1, words[1]);
}
void working_copy_preserves_callback_admission() {
  open();
  const auto command = envelope(1, 0x0101, float_bits(2));
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(command)));
  auto working = state;
  backend.on_rpm = [&]() {
    TEST_ASSERT_EQUAL_UINT16(1, static_cast<uint16_t>(state.phase()));
    TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(command)));
    TEST_ASSERT_EQUAL_UINT8(6, static_cast<uint8_t>(send(envelope(2, 0))));
    uint16_t words[9]{};
    TEST_ASSERT_TRUE(state.read_holding(0x1000, 9, words));
    TEST_ASSERT_EQUAL_UINT16_ARRAY(command.data(), words, 9);
  };
  working.tick(1001);
  state = working;
  TEST_ASSERT_EQUAL_UINT32(1, backend.rpm_calls);
  TEST_ASSERT_EQUAL_UINT16(2, static_cast<uint16_t>(state.phase()));
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(send(command)));
  state.tick(1002);
  TEST_ASSERT_EQUAL_UINT32(1, backend.rpm_calls);
}
void gust_complete_window_and_exact_gap() {
  TrueWindGust gust;
  for (uint64_t i = 0; i <= 3; ++i) {
    const auto& sample = gust.update(i * 2.0, Quality::Valid, 10000 + i * 1000,
                                    10000 + i * 1000);
    TEST_ASSERT_EQUAL_UINT16(i == 3 ? 0 : 2, static_cast<uint16_t>(sample.quality));
  }
  TEST_ASSERT_EQUAL_DOUBLE(3.0, *gust.sample().value);
  TEST_ASSERT_EQUAL_UINT64(13000, *gust.sample().last_valid_ms);
}
void gust_irregular_window_clips_by_time() {
  TrueWindGust gust;
  for (uint64_t ms : {10000ULL, 10500ULL, 11300ULL, 12300ULL, 13000ULL})
    gust.update((ms - 10000) / 1000.0, Quality::Valid, ms, ms);
  TEST_ASSERT_EQUAL_DOUBLE(1.5, *gust.sample().value);
  gust.update(3.3, Quality::Valid, 13300, 13300);
  TEST_ASSERT_EQUAL_DOUBLE(1.8, *gust.sample().value);
}
void gust_gaps_and_source_errors_rebuild() {
  TrueWindGust gust;
  for (uint64_t ms = 0; ms <= 3000; ms += 1000)
    gust.update(10, Quality::Valid, ms, ms);
  gust.update(10, Quality::Invalid, 3000, 3200);
  TEST_ASSERT_EQUAL_UINT16(1, static_cast<uint16_t>(gust.sample().quality));
  TEST_ASSERT_EQUAL_UINT64(3000, *gust.sample().last_valid_ms);
  for (uint64_t ms = 3300; ms <= 6300; ms += 1000)
    gust.update(10, Quality::Valid, ms, ms);
  TEST_ASSERT_EQUAL_UINT16(0, static_cast<uint16_t>(gust.sample().quality));
  gust.update(10, Quality::Valid, 6300, 7301);
  TEST_ASSERT_EQUAL_UINT16(2, static_cast<uint16_t>(gust.sample().quality));
  TEST_ASSERT_EQUAL_UINT64(6300, *gust.sample().last_valid_ms);
  gust.update(10, Quality::Valid, 7301, 7301);
  TEST_ASSERT_EQUAL_UINT16(2, static_cast<uint16_t>(gust.sample().quality));
  gust.update(10, Quality::Stale, 7301, 12301);
  TEST_ASSERT_EQUAL_UINT16(3, static_cast<uint16_t>(gust.sample().quality));
  TEST_ASSERT_EQUAL_UINT64(6300, *gust.sample().last_valid_ms);
}
void gust_same_ms_replaces_endpoint_without_fake_sample() {
  TrueWindGust gust;
  for (uint64_t ms = 0; ms <= 3000; ms += 1000)
    gust.update(0, Quality::Valid, ms, ms);
  gust.update(6, Quality::Valid, 3000, 3000);
  TEST_ASSERT_EQUAL_DOUBLE(1.0, *gust.sample().value);
  gust.update(6, Quality::Valid, 3000, 3500);
  TEST_ASSERT_EQUAL_DOUBLE(1.0, *gust.sample().value);
  TEST_ASSERT_EQUAL_UINT64(3000, *gust.sample().last_valid_ms);
}
void gust_rejects_bad_values_and_clock_order() {
  for (double value : {-1.0, std::numeric_limits<double>::infinity(),
                       std::numeric_limits<double>::quiet_NaN()}) {
    TrueWindGust gust;
    gust.update(value, Quality::Valid, 1000, 1000);
    TEST_ASSERT_EQUAL_UINT16(1, static_cast<uint16_t>(gust.sample().quality));
    TEST_ASSERT_FALSE(gust.sample().last_valid_ms);
  }
  TrueWindGust gust;
  gust.update(1, Quality::Valid, 1001, 1000);
  TEST_ASSERT_EQUAL_UINT16(1, static_cast<uint16_t>(gust.sample().quality));
  gust.update(1, Quality::Valid, 1000, 1000);
  gust.update(1, Quality::Valid, 999, 1001);
  TEST_ASSERT_EQUAL_UINT16(1, static_cast<uint16_t>(gust.sample().quality));
}
void gust_receives_dense_genuine_n2k_samples() {
  halmet::N2kReceiver receiver;
  TrueWindGust gust, snapshot_only;
  double high = 0;
  for (uint64_t ms = 10000; ms <= 13000; ms += 10) {
    tN2kMsg message;
    SetN2kWindSpeed(message, 1, (ms / 10) % 2 ? 20.0 * 1852 / 3600 : 0,
                    0, N2kWind_True_boat);
    message.Source = 22;
    receiver.receive(message, ms);
    TEST_ASSERT_TRUE(receiver.wind_speed_mps.quality(ms) ==
                     halmet::MeasurementQuality::VALID);
    const double knots = *receiver.wind_speed_mps.value() * 3600 / 1852;
    high = std::max(high, knots);
    gust.update(knots, Quality::Valid, receiver.wind_speed_mps.last_valid_update_ms(), ms);
    if (ms % 100 == 0) {
      snapshot_only.update(knots, Quality::Valid, receiver.wind_speed_mps.last_valid_update_ms(), ms);
      gust.update(knots, Quality::Valid, receiver.wind_speed_mps.last_valid_update_ms(), ms);
    }
  }
  TEST_ASSERT_EQUAL_DOUBLE(high / 2, *gust.sample().value);
  TEST_ASSERT_EQUAL_DOUBLE(0, *snapshot_only.sample().value);
  for (auto reference : {N2kWind_True_boat, N2kWind_Apparent}) {
    tN2kMsg ignored;
    SetN2kWindSpeed(ignored, 1, 100, 0, reference);
    ignored.Source = reference == N2kWind_Apparent ? 22 : 23;
    receiver.receive(ignored, 13001);
    TEST_ASSERT_EQUAL_UINT64(13000, *receiver.wind_speed_mps.last_valid_update_ms());
    gust.update(*receiver.wind_speed_mps.value() * 3600 / 1852, Quality::Valid,
                receiver.wind_speed_mps.last_valid_update_ms(), 13001);
    TEST_ASSERT_EQUAL_DOUBLE(high / 2, *gust.sample().value);
  }
}
void wind_angle_rounding_wraps_at_north() {
  TEST_ASSERT_EQUAL_DOUBLE(359.9, normalized_wind_degrees(359.94));
  TEST_ASSERT_EQUAL_DOUBLE(0, normalized_wind_degrees(359.95));
  TEST_ASSERT_EQUAL_DOUBLE(0, normalized_wind_degrees(360));
  TEST_ASSERT_EQUAL_DOUBLE(0, normalized_wind_degrees(-360));
  TEST_ASSERT_EQUAL_DOUBLE(0, normalized_wind_degrees(-0.05));
  TEST_ASSERT_EQUAL_DOUBLE(0.1, normalized_wind_degrees(720.06));
  TEST_ASSERT_TRUE(std::isnan(normalized_wind_degrees(
      std::numeric_limits<double>::infinity())));
}
void bme280_local_registers_and_exact_scaling() {
  halmet::EnvironmentMeasurements local;
  TEST_ASSERT_TRUE(local.update(-12.25, 55.125, 101325, 1000));
  RegisterImage image;
  environment_register(image, 0x00b0, false, 0.1, local.pressure_pa, 2500);
  environment_register(image, 0x00b4, true, 10, local.temperature_c, 2500);
  environment_register(image, 0x00b8, false, 100, local.humidity_percent, 2500);
  uint16_t words[12]{};
  TEST_ASSERT_TRUE(image.read(0x00b0, 12, words));
  TEST_ASSERT_EQUAL_UINT16(10133, words[0]);
  TEST_ASSERT_EQUAL_HEX16(static_cast<uint16_t>(-123), words[4]);
  TEST_ASSERT_EQUAL_UINT16(5513, words[8]);
  for (unsigned base : {0u, 4u, 8u}) {
    TEST_ASSERT_EQUAL_UINT16(0, words[base + 1]);
    TEST_ASSERT_EQUAL_UINT32(1, join_words(words[base + 2], words[base + 3]));
  }
  TEST_ASSERT_TRUE(local.update(0, 0, 30000, 2500));
  environment_register(image, 0x00b8, false, 100, local.humidity_percent, 2500);
  TEST_ASSERT_TRUE(image.read(0x00b8, 4, words));
  TEST_ASSERT_EQUAL_UINT16(0, words[0]);
  TEST_ASSERT_EQUAL_UINT16(0, words[1]);
  TEST_ASSERT_EQUAL_UINT32(0, join_words(words[2], words[3]));
}
void bme280_n2k_cannot_supply_or_overwrite_environment() {
  halmet::EnvironmentMeasurements local;
  halmet::N2kReceiver receiver;
  tN2kMsg pressure, temperature, humidity;
  SetN2kPressure(pressure, 1, 0, N2kps_Atmospheric, 100000);
  SetN2kTemperature(temperature, 1, 0, N2kts_OutsideTemperature, 293.15);
  SetN2kHumidity(humidity, 1, 0, N2khs_OutsideHumidity, 65);
  const auto receive_n2k = [&](uint64_t now) {
    for (auto* message : {&pressure, &temperature, &humidity}) {
      message->Source = 22;
      receiver.receive(*message, now);
    }
    for (const auto* measurement : {
        &receiver.pressure_pa, &receiver.outside_temperature_c,
        &receiver.outside_humidity_percent}) {
      TEST_ASSERT_TRUE(measurement->quality(now) == halmet::MeasurementQuality::VALID);
      TEST_ASSERT_EQUAL_UINT64(now, *measurement->last_valid_update_ms());
    }
  };
  RegisterImage image;
  uint16_t words[12]{};
  const auto publish = [&](uint64_t now) {
    environment_register(image, 0x00b0, false, 0.1, local.pressure_pa, now);
    environment_register(image, 0x00b4, true, 10, local.temperature_c, now);
    environment_register(image, 0x00b8, false, 100, local.humidity_percent, now);
    TEST_ASSERT_TRUE(image.read(0x00b0, 12, words));
  };
  receive_n2k(1000);
  publish(1000);
  TEST_ASSERT_EQUAL_HEX16(0xffff, words[0]);
  TEST_ASSERT_EQUAL_HEX16(0x8000, words[4]);
  TEST_ASSERT_EQUAL_HEX16(0xffff, words[8]);
  for (unsigned base : {0u, 4u, 8u}) {
    TEST_ASSERT_EQUAL_UINT16(2, words[base + 1]);
    TEST_ASSERT_EQUAL_HEX32(kNever32, join_words(words[base + 2], words[base + 3]));
  }
  TEST_ASSERT_FALSE(local.update(NAN, 50, 101000, 1500));
  receive_n2k(1500);
  publish(1500);
  for (unsigned base : {0u, 4u, 8u}) {
    TEST_ASSERT_EQUAL_UINT16(2, words[base + 1]);
    TEST_ASSERT_EQUAL_HEX32(kNever32, join_words(words[base + 2], words[base + 3]));
  }
  TEST_ASSERT_TRUE(local.update(25, 50, 101000, 2000));
  publish(2500);
  uint16_t before[12];
  std::copy_n(words, 12, before);
  receive_n2k(2500);
  publish(2500);
  TEST_ASSERT_EQUAL_UINT16_ARRAY(before, words, 12);
  TEST_ASSERT_EQUAL_UINT16(10100, words[0]);
  TEST_ASSERT_EQUAL_UINT16(250, words[4]);
  TEST_ASSERT_EQUAL_UINT16(5000, words[8]);
  for (unsigned base : {0u, 4u, 8u})
    TEST_ASSERT_EQUAL_UINT16(0, words[base + 1]);

  TEST_ASSERT_FALSE(local.update(25, NAN, 101000, 3000));
  receive_n2k(3000);
  publish(3000);
  for (unsigned base : {0u, 4u, 8u}) {
    TEST_ASSERT_EQUAL_UINT16(before[base], words[base]);
    TEST_ASSERT_EQUAL_UINT16(2, words[base + 1]);
    TEST_ASSERT_EQUAL_UINT32(1, join_words(words[base + 2], words[base + 3]));
  }
  TEST_ASSERT_TRUE(local.update(25, 50, 101000, 3500));
  local.unavailable();
  receive_n2k(5000);
  publish(5000);
  for (unsigned base : {0u, 4u, 8u}) {
    TEST_ASSERT_EQUAL_UINT16(before[base], words[base]);
    TEST_ASSERT_EQUAL_UINT16(2, words[base + 1]);
    TEST_ASSERT_EQUAL_UINT32(1, join_words(words[base + 2], words[base + 3]));
  }
}
void bme280_missing_failure_and_stale_local_source_are_unavailable() {
  halmet::EnvironmentMeasurements local;
  RegisterImage image;
  uint16_t words[4]{};
  environment_register(image, 0x00b0, false, 0.1, local.pressure_pa, 1000);
  TEST_ASSERT_TRUE(image.read(0x00b0, 4, words));
  TEST_ASSERT_EQUAL_HEX16(0xffff, words[0]);
  TEST_ASSERT_EQUAL_UINT16(2, words[1]);
  TEST_ASSERT_EQUAL_HEX32(0xffffffff, join_words(words[2], words[3]));
  TEST_ASSERT_TRUE(local.update(20, 50, 100000, 1000));
  environment_register(image, 0x00b0, false, 0.1, local.pressure_pa, 3999);
  TEST_ASSERT_TRUE(image.read(0x00b0, 4, words));
  TEST_ASSERT_EQUAL_UINT16(0, words[1]);
  environment_register(image, 0x00b0, false, 0.1, local.pressure_pa, 4000);
  TEST_ASSERT_TRUE(image.read(0x00b0, 4, words));
  TEST_ASSERT_EQUAL_UINT16(2, words[1]);
  TEST_ASSERT_EQUAL_UINT32(3, join_words(words[2], words[3]));
  local.unavailable();
  environment_register(image, 0x00b0, false, 0.1, local.pressure_pa, 5000);
  TEST_ASSERT_TRUE(image.read(0x00b0, 4, words));
  TEST_ASSERT_EQUAL_UINT16(2, words[1]);
  TEST_ASSERT_EQUAL_UINT32(4, join_words(words[2], words[3]));
  environment_register(image, 0x00b0, false, 0.1, local.pressure_pa, 62000);
  TEST_ASSERT_TRUE(image.read(0x00b0, 4, words));
  TEST_ASSERT_EQUAL_UINT16(2, words[1]);
  TEST_ASSERT_EQUAL_UINT32(61, join_words(words[2], words[3]));
}
void bme280_invalid_samples_keep_last_valid_timestamp() {
  for (const auto& values : {
      std::array<double, 3>{-40.01, 50, 100000},
      std::array<double, 3>{85.01, 50, 100000},
      std::array<double, 3>{20, -0.01, 100000},
      std::array<double, 3>{20, 100.01, 100000},
      std::array<double, 3>{20, 50, 29999},
      std::array<double, 3>{20, 50, 110001},
      std::array<double, 3>{NAN, 50, 100000},
      std::array<double, 3>{20, INFINITY, 100000},
      std::array<double, 3>{20, 50, NAN}}) {
    halmet::EnvironmentMeasurements local;
    TEST_ASSERT_TRUE(local.update(-40, 0, 30000, 1000));
    TEST_ASSERT_TRUE(local.update(85, 100, 110000, 2000));
    TEST_ASSERT_FALSE(local.update(values[0], values[1], values[2], 3000));
    for (const auto* measurement : {
        &local.temperature_c, &local.humidity_percent, &local.pressure_pa}) {
      TEST_ASSERT_TRUE(measurement->quality(3000) == halmet::MeasurementQuality::UNAVAILABLE);
      TEST_ASSERT_EQUAL_UINT64(2000, *measurement->last_valid_update_ms());
    }
  }
}
}  // namespace

void setUp() {
  backend = Backend{};
  state = DisplayModbusState(&backend);
  state.ready(1000, boot);
}
void tearDown() {}
int main() {
  UNITY_BEGIN();
  RUN_TEST(register_map_and_initial_values);
  RUN_TEST(firmware_build_encoding_preserves_protocol_and_boot);
  RUN_TEST(coding_bounds_and_age);
  RUN_TEST(acceptance_replay_and_busy);
  RUN_TEST(shape_fault_and_sequence_exhaustion);
  RUN_TEST(alarm_quality_generation_and_partial_ack);
  RUN_TEST(begin_capture_and_commit);
  RUN_TEST(timeout_repeat_abort_and_owner);
  RUN_TEST(uptime_modulo_and_unknown_alarm);
  RUN_TEST(capture_errors_and_exact_deadline);
  RUN_TEST(bad_curve_repeat_and_revision_conflict);
  RUN_TEST(ownership_and_calibration_id_lifetime);
  RUN_TEST(accepted_business_rejections_consume_sequence);
  RUN_TEST(persisted_record_preserves_exact_numeric_values);
  RUN_TEST(incomplete_or_oversized_records_are_not_encoded);
  RUN_TEST(diagnostics_keep_last_terminal_result);
  RUN_TEST(working_copy_preserves_callback_admission);
  RUN_TEST(gust_complete_window_and_exact_gap);
  RUN_TEST(gust_irregular_window_clips_by_time);
  RUN_TEST(gust_gaps_and_source_errors_rebuild);
  RUN_TEST(gust_same_ms_replaces_endpoint_without_fake_sample);
  RUN_TEST(gust_rejects_bad_values_and_clock_order);
  RUN_TEST(gust_receives_dense_genuine_n2k_samples);
  RUN_TEST(wind_angle_rounding_wraps_at_north);
  RUN_TEST(bme280_local_registers_and_exact_scaling);
  RUN_TEST(bme280_n2k_cannot_supply_or_overwrite_environment);
  RUN_TEST(bme280_missing_failure_and_stale_local_source_are_unavailable);
  RUN_TEST(bme280_invalid_samples_keep_last_valid_timestamp);
  return UNITY_END();
}
