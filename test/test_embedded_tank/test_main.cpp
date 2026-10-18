#include <Arduino.h>
#include <unity.h>

#include "../../src/calibrated_tank.cpp"
#define main existing_tank_tests
#include "../cases/calibrated_tank_test.cpp"
#undef main

void setUp() {}
void tearDown() {}
void tank_tests() { existing_tank_tests(); }

void setup() {
  UNITY_BEGIN();
  RUN_TEST(tank_tests);
  UNITY_END();
}

void loop() {}
