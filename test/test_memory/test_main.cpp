// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

#include <unity.h>

void run_make_shared_nothrow_tests();

void setUp() {}
void tearDown() {}

static int run_tests() {
  UNITY_BEGIN();
  run_make_shared_nothrow_tests();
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
