#include <unity.h>

#include <functional>
#include <vector>

#include "../native_support/clock.h"
#include "../../src/alarm_backend.h"
#include "../../src/engine_rpm.h"
#include "../../src/n2k_receiver.h"

using namespace halmet;
using namespace halmet::modbus;

void setUp() {}
void tearDown() {}

namespace {

struct Fixture {
  std::vector<bool> horn;
  std::vector<bool> light;
  AlarmBackend alarm{
      [this](bool active) { horn.push_back(active); },
      [this](bool active) { light.push_back(active); }};
  EngineRpm engine;

  void levels(std::array<bool, 5> high, uint64_t now) {
    for (size_t i = 0; i < high.size(); ++i)
      alarm.input(static_cast<AlarmInput>(i),
                  (i == 0 || i == 3 || i == 4) ? !high[i] : high[i], now);
  }
  void idle(uint64_t now = 0) { levels({true, false, false, true, true}, now); }
  Outcome button(bool high, uint64_t now) { return alarm.button(!high, now); }
  void motor(bool running, uint64_t now) {
    engine.update(running ? 600 : 0, now);
    alarm.motor(engine.running(now), now);
  }
  void enabled(uint64_t start = 0) {
    for (uint64_t now = start; now <= start + 5000; now += 500) motor(true, now);
  }
};

class Backend : public CommandBackend {
 public:
  explicit Backend(AlarmBackend& alarm) : alarm_(alarm) {}
  std::function<void()> before_ack;
  AlarmSnapshot alarms(uint64_t now) const override { return alarm_.snapshot(now); }
  Outcome acknowledge(uint32_t mask, uint16_t generation, uint64_t now) override {
    if (before_ack) before_ack();
    return alarm_.acknowledge(mask, generation, now);
  }
  Outcome rpm_command(uint16_t, uint32_t, uint64_t) override {
    return {CommandResult::Rejected};
  }
  RawTank raw_tank(uint16_t, uint64_t) const override { return {}; }
  uint32_t tank_revision(uint16_t) const override { return 0; }
  uint16_t tank_flags(uint16_t) const override { return 0; }
  Outcome commit_tank(uint16_t, uint32_t, const std::array<float, 4>&,
                      uint32_t, uint64_t) override {
    return {CommandResult::Rejected};
  }
 private:
  AlarmBackend& alarm_;
};

constexpr uint32_t kBoot = 123;

void command(DisplayModbusState& state, uint16_t sequence, uint16_t code,
             uint32_t mask, uint16_t generation, uint64_t now) {
  const std::array<uint16_t, kCommandWords> words{
      sequence, code, high_word(mask), low_word(mask),
      high_word(kBoot), low_word(kBoot), 0, 1, generation};
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(
      state.write_command(kCommandStart, words.size(), words.data(), now)));
  state.tick(now);
}

void initial_availability_and_valid_zero() {
  Fixture f;
  auto snapshot = f.alarm.snapshot(0);
  TEST_ASSERT_TRUE(snapshot.present && snapshot.ack_supported);
  TEST_ASSERT_EQUAL(Quality::Unavailable, snapshot.quality);
  TEST_ASSERT_EQUAL_HEX32(kNever32, snapshot.age);
  TEST_ASSERT_FALSE(snapshot.horn);
  TEST_ASSERT_TRUE(f.horn.empty());
  for (size_t i = 0; i < 4; ++i)
    f.alarm.input(static_cast<AlarmInput>(i), false, 0);
  TEST_ASSERT_EQUAL(Quality::Unavailable, f.alarm.snapshot(0).quality);
  f.alarm.input(AlarmInput::Bilge, false, 0);
  snapshot = f.alarm.snapshot(0);
  TEST_ASSERT_EQUAL(Quality::Valid, snapshot.quality);
  TEST_ASSERT_EQUAL_HEX32(0, snapshot.active);
  TEST_ASSERT_EQUAL_UINT32(0, snapshot.age);
  TEST_ASSERT_FALSE(snapshot.horn);
}

void each_gpio_polarity_and_independent_bit() {
  for (size_t i = 0; i < 5; ++i) {
    Fixture f;
    f.idle();
    f.enabled();
    auto levels = std::array<bool, 5>{true, false, false, true, true};
    f.levels(levels, 5000);
    TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(5000).active);
    levels[i] = i == 1 || i == 2;
    f.levels(levels, 5100);
    const auto snapshot = f.alarm.snapshot(5100);
    TEST_ASSERT_EQUAL_HEX32(1u << i, snapshot.active);
    TEST_ASSERT_EQUAL_HEX32(1u << i, snapshot.quittable);
    TEST_ASSERT_TRUE(snapshot.horn);
    levels[i] = i == 0 || i == 3 || i == 4;
    f.levels(levels, 5200);
    TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(5200).active);
    TEST_ASSERT_FALSE(f.alarm.snapshot(5200).horn);
  }
}

void five_second_start_and_immediate_pending_motor_alarms() {
  Fixture f;
  f.levels({true, true, true, false, true}, 0);
  for (uint64_t now = 0; now < 5000; now += 500) {
    f.motor(true, now);
    TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(now).active);
  }
  f.motor(true, 4999);
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(4999).active);
  f.motor(true, 5000);
  TEST_ASSERT_EQUAL_HEX32(0x000e, f.alarm.snapshot(5000).active);
}

void interrupted_start_requires_five_new_seconds() {
  Fixture f;
  f.levels({true, true, true, false, true}, 0);
  f.motor(true, 0);
  f.motor(true, 4000);
  f.motor(false, 4500);
  f.motor(true, 4600);
  f.motor(true, 9599);
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(9599).active);
  f.motor(true, 9600);
  TEST_ASSERT_EQUAL_HEX32(0x000e, f.alarm.snapshot(9600).active);
}

void five_second_stop_and_return_during_run_on() {
  Fixture f;
  f.levels({true, true, true, false, true}, 0);
  f.enabled();
  f.motor(false, 6000);
  f.motor(false, 10999);
  TEST_ASSERT_EQUAL_HEX32(0x000e, f.alarm.snapshot(10999).active);
  f.motor(true, 10999);
  f.motor(false, 12000);
  f.motor(false, 16999);
  TEST_ASSERT_EQUAL_HEX32(0x000e, f.alarm.snapshot(16999).active);
  f.motor(false, 17000);
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(17000).active);
  f.motor(true, 17100);
  f.motor(true, 22099);
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(22099).active);
  f.motor(true, 22100);
  TEST_ASSERT_EQUAL_HEX32(0x000e, f.alarm.snapshot(22100).active);
}

void existing_calibration_threshold_and_rpm_quality_are_used() {
  Fixture f;
  f.levels({true, true, false, true, true}, 0);
  TEST_ASSERT_TRUE(f.engine.set_factor(2, 0));
  TEST_ASSERT_TRUE(f.engine.set_running_threshold(100, 0));
  f.engine.update(50, 0);
  f.alarm.motor(f.engine.running(0), 0);
  f.engine.update(50, 5000);
  f.alarm.motor(f.engine.running(5000), 5000);
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(5000).active);
  for (uint64_t now = 6000; now <= 11000; now += 500) {
    f.engine.update(60, now);
    f.alarm.motor(f.engine.running(now), now);
  }
  TEST_ASSERT_EQUAL_HEX32(2, f.alarm.snapshot(11000).active);
  TEST_ASSERT_FALSE(f.engine.running(13000));
  f.alarm.motor(f.engine.running(13000), 13000);
  f.alarm.motor(f.engine.running(17999), 17999);
  TEST_ASSERT_EQUAL_HEX32(2, f.alarm.snapshot(17999).active);
  f.alarm.motor(f.engine.running(18000), 18000);
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(18000).active);
}

void fire_and_bilge_are_independent_in_every_motor_phase() {
  Fixture f;
  f.levels({false, true, true, false, false}, 0);
  TEST_ASSERT_EQUAL_HEX32(0x11, f.alarm.snapshot(0).active);
  f.motor(true, 0);
  f.motor(true, 4999);
  TEST_ASSERT_EQUAL_HEX32(0x11, f.alarm.snapshot(4999).active);
  f.motor(true, 5000);
  TEST_ASSERT_EQUAL_HEX32(0x1f, f.alarm.snapshot(5000).active);
  f.motor(false, 6000);
  f.motor(false, 10999);
  TEST_ASSERT_EQUAL_HEX32(0x1f, f.alarm.snapshot(10999).active);
  f.motor(false, 11000);
  TEST_ASSERT_EQUAL_HEX32(0x11, f.alarm.snapshot(11000).active);
  f.levels({true, true, true, false, true}, 11100);
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(11100).active);
}

void simultaneous_masks_and_physical_acknowledgement() {
  Fixture f;
  f.levels({false, false, false, true, false}, 0);
  TEST_ASSERT_EQUAL_HEX32(0x11, f.alarm.snapshot(0).active);
  f.levels({false, true, true, false, false}, 0);
  f.enabled();
  TEST_ASSERT_EQUAL_HEX32(0x1f, f.alarm.snapshot(5000).active);
  TEST_ASSERT_EQUAL(CommandResult::Idle, f.button(true, 5000).result);
  const auto result = f.button(false, 5100);
  TEST_ASSERT_EQUAL(CommandResult::Ok, result.result);
  TEST_ASSERT_EQUAL_HEX32(0x1f, result.value);
  const auto snapshot = f.alarm.snapshot(5100);
  TEST_ASSERT_EQUAL_HEX32(0x1f, snapshot.active);
  TEST_ASSERT_EQUAL_HEX32(0x1f, snapshot.acknowledged);
  TEST_ASSERT_FALSE(snapshot.horn);
  TEST_ASSERT_EQUAL_UINT(2, f.horn.size());
  TEST_ASSERT_TRUE(f.horn[0]);
  TEST_ASSERT_FALSE(f.horn[1]);
}

void new_alarm_preserves_existing_ack_and_restarts_horn() {
  Fixture f;
  f.idle();
  f.alarm.input(AlarmInput::Fire, true, 100);
  f.button(true, 100);
  TEST_ASSERT_EQUAL(CommandResult::Ok, f.button(false, 200).result);
  f.alarm.input(AlarmInput::Bilge, true, 300);
  auto snapshot = f.alarm.snapshot(300);
  TEST_ASSERT_EQUAL_HEX32(0x11, snapshot.active);
  TEST_ASSERT_EQUAL_HEX32(1, snapshot.acknowledged);
  TEST_ASSERT_TRUE(snapshot.horn);
  TEST_ASSERT_EQUAL(CommandResult::Idle, f.button(false, 400).result);
  TEST_ASSERT_EQUAL_HEX32(1, f.alarm.snapshot(400).acknowledged);
  TEST_ASSERT_EQUAL(CommandResult::Idle, f.button(true, 500).result);
  TEST_ASSERT_EQUAL_HEX32(0x10, f.button(false, 600).value);
  f.alarm.input(AlarmInput::Fire, false, 700);
  TEST_ASSERT_EQUAL_HEX32(0x10, f.alarm.snapshot(700).acknowledged);
  f.alarm.input(AlarmInput::Fire, true, 800);
  snapshot = f.alarm.snapshot(800);
  TEST_ASSERT_EQUAL_HEX32(0x11, snapshot.active);
  TEST_ASSERT_EQUAL_HEX32(0x10, snapshot.acknowledged);
  TEST_ASSERT_TRUE(snapshot.horn);
  f.alarm.input(AlarmInput::Fire, false, 900);
  f.alarm.input(AlarmInput::Bilge, false, 900);
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(900).acknowledged);
  TEST_ASSERT_FALSE(f.alarm.snapshot(900).horn);
}

void button_boot_high_and_hold_never_acknowledge_new_alarms() {
  for (bool initial_high : {false, true}) {
    Fixture f;
    f.idle();
    f.alarm.input(AlarmInput::Fire, true, 0);
    TEST_ASSERT_EQUAL(CommandResult::Idle, f.button(initial_high, 0).result);
    TEST_ASSERT_TRUE(f.alarm.snapshot(0).horn);
    TEST_ASSERT_EQUAL(CommandResult::Idle, f.button(true, 100).result);
    TEST_ASSERT_TRUE(f.alarm.snapshot(100).horn);
    TEST_ASSERT_EQUAL(CommandResult::Ok, f.button(false, 200).result);
    const auto generation = f.alarm.snapshot(200).generation;
    TEST_ASSERT_EQUAL(CommandResult::Idle, f.button(false, 300).result);
    TEST_ASSERT_EQUAL_UINT16(generation, f.alarm.snapshot(300).generation);
    f.alarm.input(AlarmInput::Bilge, true, 400);
    TEST_ASSERT_EQUAL(CommandResult::Idle, f.button(false, 500).result);
    TEST_ASSERT_EQUAL_HEX32(1, f.alarm.snapshot(500).acknowledged);
    TEST_ASSERT_TRUE(f.alarm.snapshot(500).horn);
    TEST_ASSERT_EQUAL(CommandResult::Idle, f.button(true, 600).result);
    TEST_ASSERT_EQUAL_HEX32(1, f.alarm.snapshot(600).acknowledged);
    TEST_ASSERT_TRUE(f.alarm.snapshot(600).horn);
    TEST_ASSERT_EQUAL(CommandResult::Ok, f.button(false, 700).result);
    TEST_ASSERT_EQUAL_HEX32(0x11, f.alarm.snapshot(700).acknowledged);
    TEST_ASSERT_FALSE(f.alarm.snapshot(700).horn);
  }
}

void generation_and_age_are_not_refreshed_by_snapshot_or_motor_polling() {
  Fixture f;
  f.idle(1000);
  const auto generation = f.alarm.snapshot(1000).generation;
  f.alarm.motor(false, 2500);
  TEST_ASSERT_EQUAL_UINT16(generation, f.alarm.snapshot(2500).generation);
  TEST_ASSERT_EQUAL_UINT32(1, f.alarm.snapshot(2999).age);
  TEST_ASSERT_EQUAL_UINT32(2, f.alarm.snapshot(3000).age);
  f.idle(4000);
  TEST_ASSERT_EQUAL_UINT16(generation, f.alarm.snapshot(4000).generation);
  TEST_ASSERT_EQUAL_UINT32(0, f.alarm.snapshot(4000).age);
  f.alarm.input(AlarmInput::Oil, true, 4100);
  TEST_ASSERT_EQUAL_UINT16(generation, f.alarm.snapshot(4100).generation);
  f.alarm.input(AlarmInput::Fire, true, 4200);
  TEST_ASSERT_EQUAL_UINT16(generation + 1, f.alarm.snapshot(4200).generation);
  f.alarm.acknowledge(1, generation + 1, 4300);
  TEST_ASSERT_EQUAL_UINT16(generation + 2, f.alarm.snapshot(4300).generation);
  TEST_ASSERT_EQUAL_HEX32(0xfffffffe, f.alarm.snapshot(UINT64_MAX).age);
}

void unavailable_sources_preserve_alarm_masks_and_age() {
  Fixture f;
  f.idle(1000);
  f.alarm.input(AlarmInput::Fire, true, 1100);
  const auto previous = f.alarm.snapshot(1100);
  f.alarm.unavailable(AlarmInput::Fire);
  const auto unavailable = f.alarm.snapshot(3000);
  TEST_ASSERT_EQUAL(Quality::Unavailable, unavailable.quality);
  TEST_ASSERT_EQUAL_HEX32(1, unavailable.active);
  TEST_ASSERT_TRUE(unavailable.horn);
  TEST_ASSERT_EQUAL_UINT16(previous.generation + 1, unavailable.generation);
  TEST_ASSERT_EQUAL_UINT32(2, unavailable.age);
  f.button(true, 3000);
  TEST_ASSERT_EQUAL(CommandResult::DataUnavailable,
                    f.button(false, 3100).result);
  TEST_ASSERT_EQUAL(CommandResult::DataUnavailable,
                    f.alarm.acknowledge(1, unavailable.generation, 3100).result);
  f.alarm.input(AlarmInput::Bilge, true, 3200);
  TEST_ASSERT_EQUAL_HEX32(0x11, f.alarm.snapshot(3200).active);
  f.alarm.input(AlarmInput::Fire, false, 3300);
  TEST_ASSERT_EQUAL(Quality::Valid, f.alarm.snapshot(3300).quality);
  TEST_ASSERT_EQUAL_HEX32(0x10, f.alarm.snapshot(3300).active);
}

void modbus_masks_generation_and_physical_button_share_backend() {
  Fixture f;
  f.levels({false, true, false, true, false}, 0);
  f.enabled();
  Backend backend(f.alarm);
  DisplayModbusState state(&backend);
  state.ready(0, kBoot);
  command(state, 0, 2, 0, 0, 5000);
  const auto generation = f.alarm.snapshot(5000).generation;
  command(state, 1, 1, 2, generation, 5100);
  TEST_ASSERT_EQUAL(CommandResult::Ok, state.result());
  TEST_ASSERT_EQUAL_HEX32(2, f.alarm.snapshot(5100).acknowledged);
  TEST_ASSERT_EQUAL_HEX32(0x13, f.alarm.snapshot(5100).active);
  TEST_ASSERT_TRUE(f.alarm.snapshot(5100).horn);
  command(state, 2, 1, 1, generation, 5200);
  TEST_ASSERT_EQUAL(CommandResult::Conflict, state.result());
  TEST_ASSERT_EQUAL_HEX32(2, f.alarm.snapshot(5200).acknowledged);
  f.button(true, 5200);
  TEST_ASSERT_EQUAL_HEX32(0x11, f.button(false, 5300).value);
  TEST_ASSERT_EQUAL_HEX32(0x13, f.alarm.snapshot(5300).acknowledged);
  TEST_ASSERT_FALSE(f.alarm.snapshot(5300).horn);
  command(state, 3, 1, 2, f.alarm.snapshot(5300).generation, 5400);
  TEST_ASSERT_EQUAL(CommandResult::Ok, state.result());
  command(state, 4, 1, 4, f.alarm.snapshot(5400).generation, 5500);
  TEST_ASSERT_EQUAL(CommandResult::NotActive, state.result());
  command(state, 5, 1, 0x20, f.alarm.snapshot(5500).generation, 5600);
  TEST_ASSERT_EQUAL(CommandResult::InvalidArgument, state.result());
}

void backend_rechecks_generation_before_actual_acknowledgement() {
  Fixture f;
  f.idle();
  f.alarm.input(AlarmInput::Fire, true, 100);
  Backend backend(f.alarm);
  DisplayModbusState state(&backend);
  state.ready(0, kBoot);
  command(state, 0, 2, 0, 0, 100);
  const auto generation = f.alarm.snapshot(100).generation;
  backend.before_ack = [&f]() { f.alarm.input(AlarmInput::Bilge, true, 200); };
  command(state, 1, 1, 1, generation, 200);
  TEST_ASSERT_EQUAL(CommandResult::Conflict, state.result());
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(200).acknowledged);
  TEST_ASSERT_EQUAL_HEX32(0x11, f.alarm.snapshot(200).active);
}

void exact_registers_status_quality_age_and_generation_wrap() {
  Fixture f;
  f.idle(1000);
  Backend backend(f.alarm);
  DisplayModbusState state(&backend);
  state.ready(1000, kBoot);
  uint16_t words[11]{};
  TEST_ASSERT_TRUE(state.read_inputs(0x0070, 11, words, 3000));
  TEST_ASSERT_EQUAL_HEX32(0, join_words(words[0], words[1]));
  TEST_ASSERT_EQUAL_HEX16(0x11, words[5]);
  TEST_ASSERT_EQUAL_UINT16(0, words[6]);
  TEST_ASSERT_EQUAL_UINT32(2, join_words(words[7], words[8]));
  f.levels({false, true, true, false, false}, 3000);
  f.enabled(3000);
  TEST_ASSERT_TRUE(state.read_inputs(0x0070, 11, words, 8000));
  TEST_ASSERT_EQUAL_HEX16(0, words[0]);
  TEST_ASSERT_EQUAL_HEX16(0x1f, words[1]);
  TEST_ASSERT_EQUAL_HEX16(0x1f, words[5]);
  TEST_ASSERT_EQUAL_HEX32(0x1f, join_words(words[9], words[10]));
  f.button(true, 8000);
  f.button(false, 8100);
  TEST_ASSERT_TRUE(state.read_inputs(0x0070, 11, words, 8100));
  TEST_ASSERT_EQUAL_HEX32(0x1f, join_words(words[2], words[3]));
  TEST_ASSERT_EQUAL_HEX16(0x13, words[5]);
  const auto generation = f.alarm.snapshot(8100).generation;
  for (uint32_t i = 0; i < 65536; ++i)
    f.alarm.input(AlarmInput::Fire, (i & 1) != 0, 8200 + i);
  TEST_ASSERT_EQUAL_UINT16(generation, f.alarm.snapshot(74000).generation);
}

void received_n2k_data_cannot_supply_local_alarms() {
  Fixture f;
  N2kReceiver receiver;
  tN2kMsg message;
  tN2kEngineDiscreteStatus1 status = 0;
  status.Bits.LowOilPressure = true;
  status.Bits.OverTemperature = true;
  SetN2kEngineDynamicParam(message, 0, N2kDoubleNA, N2kDoubleNA, N2kDoubleNA,
                          N2kDoubleNA, N2kDoubleNA, N2kDoubleNA, N2kDoubleNA,
                          N2kDoubleNA, N2kInt8NA, N2kInt8NA, status);
  TEST_ASSERT_EQUAL_UINT32(127489, message.PGN);
  message.Source = 20;
  receiver.receive(message, 0);
  TEST_ASSERT_EQUAL(Quality::Unavailable, f.alarm.snapshot(0).quality);
  f.idle();
  receiver.receive(message, 100);
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(100).active);
  TEST_ASSERT_EQUAL(Quality::Valid, f.alarm.snapshot(100).quality);
}

void ack_light_no_alarm_is_off() {
  Fixture f;
  f.idle();
  TEST_ASSERT_FALSE(f.light.back());
  TEST_ASSERT_EQUAL_UINT(1, f.light.size());
}

void ack_light_new_fire_is_on() {
  Fixture f;
  f.idle();
  f.levels({false, false, false, true, true}, 100);
  TEST_ASSERT_EQUAL_HEX32(1, f.alarm.snapshot(100).active);
  TEST_ASSERT_TRUE(f.light.back());
}

void ack_light_new_bilge_is_on() {
  Fixture f;
  f.idle();
  f.levels({true, false, false, true, false}, 100);
  TEST_ASSERT_EQUAL_HEX32(0x10, f.alarm.snapshot(100).active);
  TEST_ASSERT_TRUE(f.light.back());
}

void ack_light_two_unacknowledged_alarms_are_on() {
  Fixture f;
  f.idle();
  f.levels({false, false, false, true, false}, 100);
  const auto snapshot = f.alarm.snapshot(100);
  TEST_ASSERT_EQUAL_HEX32(0x11, snapshot.active);
  TEST_ASSERT_EQUAL_HEX32(0, snapshot.acknowledged);
  TEST_ASSERT_TRUE(f.light.back());
  TEST_ASSERT_EQUAL_UINT(2, f.light.size());
}

void ack_light_acknowledgement_turns_off_without_clearing_alarm() {
  Fixture f;
  f.idle();
  f.alarm.input(AlarmInput::Fire, true, 100);
  f.button(true, 100);
  TEST_ASSERT_EQUAL(CommandResult::Ok, f.button(false, 200).result);
  const auto snapshot = f.alarm.snapshot(200);
  TEST_ASSERT_EQUAL_HEX32(1, snapshot.active);
  TEST_ASSERT_EQUAL_HEX32(1, snapshot.acknowledged);
  TEST_ASSERT_FALSE(f.light.back());
}

void ack_light_collective_acknowledgement_turns_off() {
  Fixture f;
  f.idle();
  f.levels({false, false, false, true, false}, 100);
  f.button(true, 100);
  TEST_ASSERT_EQUAL_HEX32(0x11, f.button(false, 200).value);
  const auto snapshot = f.alarm.snapshot(200);
  TEST_ASSERT_EQUAL_HEX32(0x11, snapshot.active);
  TEST_ASSERT_EQUAL_HEX32(0x11, snapshot.acknowledged);
  TEST_ASSERT_FALSE(f.light.back());
}

void ack_light_acknowledged_active_alarm_stays_off() {
  Fixture f;
  f.idle();
  f.alarm.input(AlarmInput::Fire, true, 100);
  f.button(true, 100);
  TEST_ASSERT_EQUAL(CommandResult::Ok, f.button(false, 200).result);
  const auto writes = f.light.size();
  f.alarm.input(AlarmInput::Fire, true, 300);
  f.alarm.input(AlarmInput::Fire, true, 400);
  TEST_ASSERT_EQUAL_HEX32(1, f.alarm.snapshot(400).active);
  TEST_ASSERT_EQUAL_HEX32(1, f.alarm.snapshot(400).acknowledged);
  TEST_ASSERT_FALSE(f.light.back());
  TEST_ASSERT_EQUAL_UINT(writes, f.light.size());
}

void ack_light_new_episode_after_acknowledgement_turns_on() {
  Fixture f;
  f.idle();
  f.alarm.input(AlarmInput::Fire, true, 100);
  f.button(true, 100);
  TEST_ASSERT_EQUAL(CommandResult::Ok, f.button(false, 200).result);
  TEST_ASSERT_FALSE(f.light.back());
  f.alarm.input(AlarmInput::Fire, false, 300);
  f.alarm.input(AlarmInput::Fire, true, 400);
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(400).acknowledged);
  TEST_ASSERT_TRUE(f.light.back());
}

void ack_light_old_acknowledged_and_new_unacknowledged_alarm_are_on() {
  Fixture f;
  f.idle();
  f.alarm.input(AlarmInput::Fire, true, 100);
  f.button(true, 100);
  TEST_ASSERT_EQUAL(CommandResult::Ok, f.button(false, 200).result);
  TEST_ASSERT_FALSE(f.light.back());
  f.alarm.input(AlarmInput::Bilge, true, 300);
  const auto snapshot = f.alarm.snapshot(300);
  TEST_ASSERT_EQUAL_HEX32(0x11, snapshot.active);
  TEST_ASSERT_EQUAL_HEX32(1, snapshot.acknowledged);
  TEST_ASSERT_TRUE(f.light.back());
}

void ack_light_last_unacknowledged_alarm_clears_and_turns_off() {
  Fixture f;
  f.idle();
  f.alarm.input(AlarmInput::Fire, true, 100);
  f.button(true, 100);
  TEST_ASSERT_EQUAL(CommandResult::Ok, f.button(false, 200).result);
  f.alarm.input(AlarmInput::Bilge, true, 300);
  TEST_ASSERT_TRUE(f.light.back());
  f.alarm.input(AlarmInput::Bilge, false, 400);
  const auto snapshot = f.alarm.snapshot(400);
  TEST_ASSERT_EQUAL_HEX32(1, snapshot.active);
  TEST_ASSERT_EQUAL_HEX32(1, snapshot.acknowledged);
  TEST_ASSERT_FALSE(f.light.back());
}

void ack_light_boot_without_alarm_initializes_low() {
  Fixture f;
  TEST_ASSERT_EQUAL_UINT(1, f.light.size());
  TEST_ASSERT_FALSE(f.light.front());
  TEST_ASSERT_EQUAL_HEX32(0, f.alarm.snapshot(0).active);
  TEST_ASSERT_TRUE(f.horn.empty());
}

}  // namespace

int main() {
  UNITY_BEGIN();
  RUN_TEST(initial_availability_and_valid_zero);
  RUN_TEST(each_gpio_polarity_and_independent_bit);
  RUN_TEST(five_second_start_and_immediate_pending_motor_alarms);
  RUN_TEST(interrupted_start_requires_five_new_seconds);
  RUN_TEST(five_second_stop_and_return_during_run_on);
  RUN_TEST(existing_calibration_threshold_and_rpm_quality_are_used);
  RUN_TEST(fire_and_bilge_are_independent_in_every_motor_phase);
  RUN_TEST(simultaneous_masks_and_physical_acknowledgement);
  RUN_TEST(new_alarm_preserves_existing_ack_and_restarts_horn);
  RUN_TEST(button_boot_high_and_hold_never_acknowledge_new_alarms);
  RUN_TEST(generation_and_age_are_not_refreshed_by_snapshot_or_motor_polling);
  RUN_TEST(unavailable_sources_preserve_alarm_masks_and_age);
  RUN_TEST(modbus_masks_generation_and_physical_button_share_backend);
  RUN_TEST(backend_rechecks_generation_before_actual_acknowledgement);
  RUN_TEST(exact_registers_status_quality_age_and_generation_wrap);
  RUN_TEST(received_n2k_data_cannot_supply_local_alarms);
  RUN_TEST(ack_light_no_alarm_is_off);
  RUN_TEST(ack_light_new_fire_is_on);
  RUN_TEST(ack_light_new_bilge_is_on);
  RUN_TEST(ack_light_two_unacknowledged_alarms_are_on);
  RUN_TEST(ack_light_acknowledgement_turns_off_without_clearing_alarm);
  RUN_TEST(ack_light_collective_acknowledgement_turns_off);
  RUN_TEST(ack_light_acknowledged_active_alarm_stays_off);
  RUN_TEST(ack_light_new_episode_after_acknowledgement_turns_on);
  RUN_TEST(ack_light_old_acknowledged_and_new_unacknowledged_alarm_are_on);
  RUN_TEST(ack_light_last_unacknowledged_alarm_clears_and_turns_off);
  RUN_TEST(ack_light_boot_without_alarm_initializes_low);
  return UNITY_END();
}
