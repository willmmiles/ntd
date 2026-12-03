// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// Where ntd::make_unique_nothrow departs from std::make_unique: failure returns null.

#include <ntd.h>

#include "heap.h"

#include <cstddef>
#include <cstdint>

#include <unity.h>

using ntd::make_unique_for_overwrite_nothrow;
using ntd::make_unique_nothrow;

namespace {

struct Counted {
  static int constructed;
  static int alive;
  Counted() {
    ++constructed;
    ++alive;
  }
  ~Counted() {
    --alive;
  }
};
int Counted::constructed;
int Counted::alive;

#ifdef __cpp_exceptions
// Throws from the constructor of its third instance.
struct ThrowsThird {
  static int count;
  ThrowsThird() {
    if (++count == 3) {
      throw 42;
    }
  }
};
int ThrowsThird::count;
#endif

static void test_make_unique_nothrow_returns_null_when_allocation_fails(void) {
  if (!HEAP_REPLACED) {
    TEST_IGNORE_MESSAGE("operator new is not replaceable");
  }
  Counted::constructed = 0;
  heap::watch();
  heap::fail(true);
  auto single = make_unique_nothrow<Counted>();
  auto array = make_unique_nothrow<Counted[]>(3);
  auto single_overwrite = make_unique_for_overwrite_nothrow<Counted>();
  auto array_overwrite = make_unique_for_overwrite_nothrow<Counted[]>(3);
  heap::stop();
  TEST_ASSERT_NULL(single.get());
  TEST_ASSERT_NULL(array.get());
  TEST_ASSERT_NULL(single_overwrite.get());
  TEST_ASSERT_NULL(array_overwrite.get());
  TEST_ASSERT_EQUAL_INT(0, Counted::constructed);
}

// std::make_unique throws std::bad_array_new_length.
static void test_make_unique_nothrow_returns_null_when_the_size_overflows(void) {
  TEST_ASSERT_NULL(make_unique_nothrow<std::int32_t[]>(SIZE_MAX / 2).get());
  TEST_ASSERT_NULL(make_unique_for_overwrite_nothrow<std::int32_t[]>(SIZE_MAX / 2).get());
}

#ifdef __cpp_exceptions
static void test_make_unique_nothrow_frees_when_a_constructor_throws(void) {
  heap::watch();
  int thrown_single = 0;
  int thrown_array = 0;
  ThrowsThird::count = 2;
  try {
    (void)make_unique_nothrow<ThrowsThird>();
  } catch (int e) {
    thrown_single = e;
  }
  ThrowsThird::count = 0;
  try {
    (void)make_unique_nothrow<ThrowsThird[]>(5);
  } catch (int e) {
    thrown_array = e;
  }
  const heap::stats seen = heap::seen();
  heap::stop();
  TEST_ASSERT_EQUAL_INT(42, thrown_single);
  TEST_ASSERT_EQUAL_INT(42, thrown_array);
  TEST_ASSERT_EQUAL_size_t(2, seen.allocations + seen.array_allocations);
  TEST_ASSERT_EQUAL_size_t(0, seen.live);
}
#endif

}  // namespace

void run_ntd_make_unique_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_make_unique_nothrow_returns_null_when_allocation_fails);
  RUN_TEST(test_make_unique_nothrow_returns_null_when_the_size_overflows);
#ifdef __cpp_exceptions
  RUN_TEST(test_make_unique_nothrow_frees_when_a_constructor_throws);
#endif
}
