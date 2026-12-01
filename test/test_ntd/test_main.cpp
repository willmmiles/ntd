// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// First, so the test fails to build if ntd.h does not compile on its own.
#include <ntd.h>

#include <unity.h>

void setUp() {}
void tearDown() {}

static void test_ntd_h_is_self_contained(void) {}

static int run_tests() {
  UNITY_BEGIN();
  RUN_TEST(test_ntd_h_is_self_contained);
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
