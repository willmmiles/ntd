// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// Observes and fails allocations made through the global operator new, by replacing it.

#pragma once

#include <cstddef>

// The ESP8266 core defines operator new itself when built without exceptions.
#if defined(ARDUINO_ARCH_ESP8266) && !defined(__cpp_exceptions)
#define HEAP_REPLACED 0
#else
#define HEAP_REPLACED 1
#endif

namespace heap {

// Counts and sizes of allocations since watch() was called; only one task allocates meanwhile.
struct stats {
  std::size_t allocations;        // through operator new
  std::size_t array_allocations;  // through operator new[]
  std::size_t live;               // allocations not yet freed
  std::size_t last_size;          // of the last allocation of either kind
};

void watch();
const stats &seen();
void stop();

// While set, every allocation fails.
void fail(bool on);

}  // namespace heap
