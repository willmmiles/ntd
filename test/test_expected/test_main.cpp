// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

#include <unity.h>

void run_unexpected_tests();
void run_expected_ctor_tests();
void run_expected_assign_tests();
void run_expected_misc_tests();
void run_void_tests();
void run_ntd_expected_tests();

void setUp() {}
void tearDown() {}

static int run_tests() {
  UNITY_BEGIN();
  run_unexpected_tests();
  run_expected_ctor_tests();
  run_expected_assign_tests();
  run_expected_misc_tests();
  run_void_tests();
  run_ntd_expected_tests();
  return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>

void setup() {
  delay(2000);  // time for the host to open the serial port after the reset
  run_tests();
}

void loop() {}
#else
int main() {
  return run_tests();
}
#endif
