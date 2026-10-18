#include "../../src/n2k_tank_sender.h"

#include <cassert>
#include <cmath>
#include <limits>

namespace {

constexpr bool sending_conditions() {
  halmet::Measurement<float> percent{2000};
  if (halmet::tank_level_for_n2k(percent, true, 0)) {
    return false;
  }
  percent.update(0, 100);
  const auto empty = halmet::tank_level_for_n2k(percent, true, 100);
  if (!empty || *empty != 0 ||
      halmet::tank_level_for_n2k(percent, false, 100) ||
      halmet::tank_level_for_n2k(percent, true, 2100)) {
    return false;
  }
  percent.mark_invalid();
  if (halmet::tank_level_for_n2k(percent, true, 100)) {
    return false;
  }
  percent.mark_unavailable();
  if (halmet::tank_level_for_n2k(percent, true, 100)) {
    return false;
  }
  percent.update(std::numeric_limits<float>::quiet_NaN(), 100);
  if (halmet::tank_level_for_n2k(percent, true, 100)) {
    return false;
  }
  percent.update(std::numeric_limits<float>::infinity(), 100);
  if (halmet::tank_level_for_n2k(percent, true, 100)) {
    return false;
  }
  percent.update(-1, 100);
  if (*halmet::tank_level_for_n2k(percent, true, 100) != 0) {
    return false;
  }
  percent.update(101, 100);
  if (*halmet::tank_level_for_n2k(percent, true, 100) != 100) {
    return false;
  }
  percent.update(37.5f, 100);
  return *halmet::tank_level_for_n2k(percent, true, 100) == 37.5f;
}

static_assert(sending_conditions());

void packet(bool freshwater, float level) {
  halmet::Measurement<float> percent{2000};
  percent.update(level, 100);
  tN2kMsg msg;
  assert(halmet::build_tank_fluid_level(msg, percent, true, freshwater, 100));
  assert(msg.PGN == 127505);
  unsigned char instance;
  tN2kFluidType fluid;
  double decoded_level, capacity;
  assert(ParseN2kFluidLevel(msg, instance, fluid, decoded_level, capacity));
  assert(instance == (freshwater ? 1 : 0));
  assert(fluid == (freshwater ? N2kft_Water : N2kft_Fuel));
  assert(std::abs(decoded_level - level) < 0.01);
  assert(std::abs(capacity - 150) < 0.01);
}

}  // namespace

int main() {
  for (bool freshwater : {false, true}) {
    packet(freshwater, 0);
    packet(freshwater, 100);
    packet(freshwater, 37.5f);
  }
  return 0;
}
