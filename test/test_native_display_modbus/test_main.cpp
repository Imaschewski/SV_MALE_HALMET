#include <unity.h>

#include "../../src/display_modbus_state.h"

using namespace halmet::modbus;

namespace {
class Backend : public AlarmBackend {
 public:
  AlarmSnapshot alarm{0x11, 0, 0x11, 0, true, true};
  unsigned calls = 0;
  uint32_t requested = 0;
  AlarmSnapshot snapshot() const override { return alarm; }
  CommandResult acknowledge(uint32_t mask) override {
    ++calls;
    requested = mask;
    return CommandResult::Ok;
  }
};

Backend backend;
DisplayModbusState state(&backend);
DisplayModbusState no_backend;

void command(DisplayModbusState& target, uint16_t sequence, uint16_t code,
             uint32_t mask) {
  uint16_t words[]{sequence, code, high_word(mask), low_word(mask)};
  TEST_ASSERT_TRUE(target.write_command(0x1000, 4, words));
}

void expect_result(DisplayModbusState& target, uint16_t sequence,
                   CommandResult result) {
  uint16_t words[2]{};
  TEST_ASSERT_TRUE(target.read_inputs(0x0090, 2, words, 0));
  TEST_ASSERT_EQUAL_UINT16(sequence, words[0]);
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>(result), words[1]);
}

void mask_words() {
  TEST_ASSERT_EQUAL_HEX16(0x1234, high_word(0x12345678));
  TEST_ASSERT_EQUAL_HEX16(0x5678, low_word(0x12345678));
  TEST_ASSERT_EQUAL_HEX32(0x12345678, join_words(0x1234, 0x5678));
  TEST_ASSERT_EQUAL_HEX32(0x11, (1u << 0) | (1u << 4));
}

void valid_ack_and_halmet_owned_state() {
  command(state, 1, 1, 0x11);
  expect_result(state, 1, CommandResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(1, backend.calls);
  TEST_ASSERT_EQUAL_HEX32(0x11, backend.requested);
  uint16_t words[6]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x0070, 6, words, 0));
  TEST_ASSERT_EQUAL_HEX16(0x11, words[1]);
  TEST_ASSERT_EQUAL_UINT16(0, words[2]);
  TEST_ASSERT_EQUAL_UINT16(0, words[3]);
  TEST_ASSERT_EQUAL_UINT16(0, words[4]);
  TEST_ASSERT_EQUAL_HEX16(0x1f, words[5]);
  backend.alarm.acknowledged = 0x11;
  backend.alarm.generation = 1;
  backend.alarm.horn = false;
  TEST_ASSERT_TRUE(state.read_inputs(0x0070, 6, words, 0));
  TEST_ASSERT_EQUAL_HEX16(0x11, words[3]);
  TEST_ASSERT_EQUAL_UINT16(1, words[4]);
  TEST_ASSERT_EQUAL_HEX16(0x13, words[5]);
}

void invalid_commands() {
  command(state, 2, 9, 0x11);
  expect_result(state, 2, CommandResult::InvalidCommand);
  command(state, 3, 1, 0x20);
  expect_result(state, 3, CommandResult::InvalidArgument);
  command(state, 4, 1, 0x10000);
  expect_result(state, 4, CommandResult::InvalidArgument);
  command(state, 5, 1, 0);
  expect_result(state, 5, CommandResult::InvalidArgument);
  command(state, 6, 1, 2);
  expect_result(state, 6, CommandResult::NotActive);
  TEST_ASSERT_EQUAL_UINT32(1, backend.calls);
}

void sequence_replay_and_new_sequence() {
  command(state, 1, 9, 0x20);
  expect_result(state, 1, CommandResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(1, backend.calls);
  command(state, 7, 1, 0x11);
  expect_result(state, 7, CommandResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(2, backend.calls);
  command(state, 1, 1, 0x11);
  expect_result(state, 1, CommandResult::Ok);
  TEST_ASSERT_EQUAL_UINT32(2, backend.calls);
  command(state, 3, 1, 0x11);
  expect_result(state, 3, CommandResult::InvalidArgument);
  TEST_ASSERT_EQUAL_UINT32(2, backend.calls);
}

void only_active_quittable_alarms() {
  backend.alarm.quittable = 0x10;
  command(state, 8, 1, 0x13);
  expect_result(state, 8, CommandResult::Ok);
  TEST_ASSERT_EQUAL_HEX32(0x10, backend.requested);
  command(state, 9, 1, 1);
  expect_result(state, 9, CommandResult::Rejected);
  backend.alarm.ack_supported = false;
  command(state, 10, 1, 0x10);
  expect_result(state, 10, CommandResult::Rejected);
  TEST_ASSERT_EQUAL_UINT32(3, backend.calls);
}

void no_fake_ack() {
  command(no_backend, 0, 1, 0x11);
  expect_result(no_backend, 0, CommandResult::Rejected);
  no_backend.ready(100);
  uint16_t words[6]{};
  TEST_ASSERT_TRUE(no_backend.read_inputs(0x0070, 6, words, 100));
  for (const auto word : words) {
    TEST_ASSERT_EQUAL_UINT16(0, word);
  }
  command(no_backend, 0, 1, 0x11);
  expect_result(no_backend, 0, CommandResult::Rejected);
}

void register_ranges_and_atomic_command() {
  uint16_t words[6]{};
  TEST_ASSERT_FALSE(state.read_inputs(0x0003, 2, words, 0));
  TEST_ASSERT_FALSE(state.read_inputs(0x006f, 2, words, 0));
  TEST_ASSERT_FALSE(state.read_inputs(0xffff, 2, words, 0));
  TEST_ASSERT_FALSE(state.read_inputs(0, 0, words, 0));
  TEST_ASSERT_FALSE(state.write_command(0x1000, 1, words));
  TEST_ASSERT_FALSE(state.write_command(0x1001, 3, words));
  TEST_ASSERT_FALSE(state.read_holding(0x1003, 2, words));
  TEST_ASSERT_TRUE(state.read_holding(0x1000, 4, words));
}

void status_and_uptime() {
  uint16_t words[5]{};
  TEST_ASSERT_TRUE(no_backend.read_inputs(0, 4, words, 100));
  TEST_ASSERT_EQUAL_UINT16(1, words[0]);
  TEST_ASSERT_EQUAL_UINT16(1, words[1]);
  TEST_ASSERT_EQUAL_HEX16(0x11, words[2]);
  TEST_ASSERT_EQUAL_UINT16(0, words[3]);
  TEST_ASSERT_TRUE(no_backend.read_inputs(0x0092, 3, words, 100 + 0x12345678ULL));
  TEST_ASSERT_EQUAL_UINT16(2, words[0]);
  TEST_ASSERT_EQUAL_HEX16(0x1234, words[1]);
  TEST_ASSERT_EQUAL_HEX16(0x5678, words[2]);
  TEST_ASSERT_TRUE(no_backend.read_inputs(0x0093, 2, words, 100 + 0x100000000ULL));
  TEST_ASSERT_EQUAL_UINT16(0, words[0]);
  TEST_ASSERT_EQUAL_UINT16(0, words[1]);
  no_backend.fault();
  TEST_ASSERT_TRUE(no_backend.read_inputs(0x0002, 1, words, 100));
  TEST_ASSERT_EQUAL_HEX16(0x8001, words[0]);
}
}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(mask_words);
  RUN_TEST(valid_ack_and_halmet_owned_state);
  RUN_TEST(invalid_commands);
  RUN_TEST(sequence_replay_and_new_sequence);
  RUN_TEST(only_active_quittable_alarms);
  RUN_TEST(no_fake_ack);
  RUN_TEST(register_ranges_and_atomic_command);
  RUN_TEST(status_and_uptime);
  return UNITY_END();
}
