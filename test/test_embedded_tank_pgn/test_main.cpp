#include <Arduino.h>
#include <unity.h>

#define main existing_tank_pgn_tests
#include "../cases/n2k_tank_sender_test.cpp"
#undef main

void setUp() {}
void tearDown() {}
void tank_pgn_tests() {
  TEST_ASSERT_TRUE(sending_conditions());
  existing_tank_pgn_tests();
}

void setup() {
  UNITY_BEGIN();
  RUN_TEST(tank_pgn_tests);
  UNITY_END();
}

void loop() {}
