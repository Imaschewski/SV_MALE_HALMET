#include "../../src/freshwater_tank.h"
#include "../../src/diesel_tank.h"

#include <cassert>
#include <cmath>

using halmet::FreshwaterCalibration;
using halmet::FreshwaterTank;
using halmet::DieselTank;
using halmet::Measurement;
using halmet::MeasurementQuality;

static_assert(FreshwaterCalibration::valid_capacity(150));
static_assert(!FreshwaterCalibration::valid_capacity(80));
static_assert(!FreshwaterCalibration::valid_capacity(0));
static_assert(!FreshwaterCalibration::valid_capacity(-1));
static_assert(FreshwaterCalibration::valid_points({1, 2, 3, 4}));
static_assert(FreshwaterCalibration::valid_points({4, 3, 2, 1}));
static_assert(FreshwaterCalibration::valid_points({1, 1.000001f, 2, 3}));
static_assert(!FreshwaterCalibration::valid_points({1, 3, 2, 4}));
static_assert(!FreshwaterCalibration::valid_points({1, 2, 2, 4}));
static_assert(!FreshwaterCalibration::valid_points(
    {1, 2, 3, std::numeric_limits<float>::infinity()}));
static_assert(!FreshwaterCalibration::valid_points(
    {1, 2, 3, std::numeric_limits<float>::quiet_NaN()}));

template <typename Tank>
class MemoryTank : public Tank {
 public:
  MemoryTank() : Tank("") {}
  bool save() override {
    if (fail_save) {
      return false;
    }
    saved.clear();
    auto root = saved.to<JsonObject>();
    return this->to_json(root);
  }
  JsonDocument saved;
  bool fail_save = false;
};

template <typename Tank>
void ExpectValue(MemoryTank<Tank>& tank, float raw_value,
                 float expected_liters) {
  Measurement<float> raw(1000);
  raw.update(raw_value, 100);
  tank.update(raw, 100);
  assert(tank.liters().quality(100) == MeasurementQuality::VALID);
  assert(tank.percent().quality(100) == MeasurementQuality::VALID);
  assert(std::abs(*tank.liters().value() - expected_liters) < 0.001f);
  assert(std::abs(*tank.percent().value() -
                  expected_liters / tank.capacity_liters() * 100) <
         0.001f);
}

template <typename Tank>
void TestTank() {
  MemoryTank<Tank> tank;
  Measurement<float> raw(1000);
  raw.update(2, 100);
  tank.update(raw, 100);
  assert(!tank.calibrated());
  assert(tank.liters().quality(100) ==
         MeasurementQuality::UNAVAILABLE);
  assert(tank.set_capacity_liters(150));

  assert(tank.calibrate({1, 2, 3, 4}));
  for (const auto& sample :
       std::array<std::array<float, 2>, 9>{{
           {-10, 150}, {1, 150}, {1.5f, 130}, {2, 110}, {2.5f, 90},
           {3, 70}, {3.5f, 35}, {4, 0}, {10, 0}}}) {
    ExpectValue(tank, sample[0], sample[1]);
  }
  assert(tank.calibrate({4, 3, 2, 1}));
  for (const auto& sample :
       std::array<std::array<float, 2>, 9>{{
           {-10, 0}, {1, 0}, {1.5f, 35}, {2, 70}, {2.5f, 90},
           {3, 110}, {3.5f, 130}, {4, 150}, {10, 150}}}) {
    ExpectValue(tank, sample[0], sample[1]);
  }

  assert(!tank.calibrate({1, 3, 2, 4}));
  assert(!tank.calibrate({1, 2, 2, 4}));
  assert(tank.calibrated() && tank.raw_points()[0] == 4);
  assert(!tank.set_capacity_liters(80));
  assert(tank.capacity_liters() == 150);
  ExpectValue(tank, 2, 70);

  raw.update(2, 100);
  tank.update(raw, 1100);
  assert(tank.liters().quality(1100) == MeasurementQuality::STALE);
  assert(tank.percent().quality(1100) == MeasurementQuality::STALE);
  assert(tank.liters().age_ms(1100) == 1000);
  raw.mark_invalid();
  tank.update(raw, 1200);
  assert(tank.liters().quality(1200) == MeasurementQuality::INVALID);
  assert(tank.percent().quality(1200) == MeasurementQuality::INVALID);
  raw.mark_unavailable();
  tank.update(raw, 1300);
  assert(tank.liters().quality(1300) ==
         MeasurementQuality::UNAVAILABLE);
  ExpectValue(tank, 4, 150);

  assert(tank.set_capacity_liters(200));
  ExpectValue(tank, 3, 160);
  MemoryTank<Tank> restored;
  assert(restored.from_json(tank.saved.template as<JsonObject>()));
  assert(restored.capacity_liters() == 200 && restored.calibrated());
  ExpectValue(restored, 3, 160);
  tank.fail_save = true;
  assert(!tank.calibrate({1, 2, 3, 4}));
  assert(tank.raw_points()[0] == 4);
  assert(!tank.set_capacity_liters(250));
  assert(tank.capacity_liters() == 200);
  ExpectValue(tank, 3, 160);
  auto invalid = tank.saved.template as<JsonObject>();
  invalid["raw_points"][1] = invalid["raw_points"][0];
  assert(!restored.from_json(invalid));
  ExpectValue(restored, 3, 160);
}

int main() {
  MemoryTank<DieselTank> diesel;
  assert(diesel.capacity_liters() == 150);
  assert(!diesel.set_capacity_liters(80));
  assert(diesel.capacity_liters() == 150);
  assert(diesel.diesel_liters().quality(0) == MeasurementQuality::UNAVAILABLE);
  assert(diesel.diesel_percent().quality(0) == MeasurementQuality::UNAVAILABLE);
  MemoryTank<FreshwaterTank> freshwater;
  assert(freshwater.capacity_liters() == 150);
  assert(freshwater.freshwater_liters().quality(0) ==
         MeasurementQuality::UNAVAILABLE);
  TestTank<FreshwaterTank>();
  TestTank<DieselTank>();
  return 0;
}
