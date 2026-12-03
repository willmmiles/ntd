// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

#include "heap.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>

namespace heap {

static bool watching;
static bool failing;
static stats counts;

void watch() {
  counts = stats{};
  watching = true;
}

const stats &seen() {
  return counts;
}

void stop() {
  watching = false;
  failing = false;
}

void fail(bool on) {
  failing = on;
}

#if HEAP_REPLACED

static void *allocate(std::size_t size, bool array) {
  if (failing || size > PTRDIFF_MAX) {
    return nullptr;
  }
  void *p = std::malloc(size ? size : 1);
  if (p) {
    std::memset(p, pattern, size);
  }
  if (p && watching) {
    ++(array ? counts.array_allocations : counts.allocations);
    ++counts.live;
    counts.last_size = size;
  }
  return p;
}

static void release(void *p) {
  if (p && watching) {
    --counts.live;
  }
  std::free(p);
}

static void *allocate_or_fail(std::size_t size, bool array) {
  void *p = allocate(size, array);
  if (!p) {
#ifdef __cpp_exceptions
    throw std::bad_alloc();
#else
    std::abort();
#endif
  }
  return p;
}

#endif

}  // namespace heap

#if HEAP_REPLACED

void *operator new(std::size_t size) {
  return heap::allocate_or_fail(size, false);
}

void *operator new[](std::size_t size) {
  return heap::allocate_or_fail(size, true);
}

void *operator new(std::size_t size, const std::nothrow_t &) noexcept {
  return heap::allocate(size, false);
}

void *operator new[](std::size_t size, const std::nothrow_t &) noexcept {
  return heap::allocate(size, true);
}

void operator delete(void *p) noexcept {
  heap::release(p);
}

void operator delete[](void *p) noexcept {
  heap::release(p);
}

void operator delete(void *p, const std::nothrow_t &) noexcept {
  heap::release(p);
}

void operator delete[](void *p, const std::nothrow_t &) noexcept {
  heap::release(p);
}

#if __cpp_sized_deallocation
void operator delete(void *p, std::size_t) noexcept {
  heap::release(p);
}

void operator delete[](void *p, std::size_t) noexcept {
  heap::release(p);
}
#endif

#endif
