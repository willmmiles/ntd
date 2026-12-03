// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

#include <ntd.h>

#include "heap.h"

#include <memory>
#include <utility>

#include <unity.h>

namespace {

struct Widget {
  static int alive;
  int a;
  std::unique_ptr<int> b;
  int &c;
  Widget(int a, std::unique_ptr<int> &&b, int &c) : a(a), b(std::move(b)), c(c) {
    ++alive;
  }
  ~Widget() {
    --alive;
  }
};
int Widget::alive;

struct Self : std::enable_shared_from_this<Self> {};

#ifdef __cpp_exceptions
struct Throws {
  Throws() {
    throw 42;
  }
};
#endif

static void test_make_shared_nothrow_constructs_from_arguments(void) {
  int c = 3;
  auto p = ntd::make_shared_nothrow<Widget>(1, std::unique_ptr<int>(new int(2)), c);
  TEST_ASSERT_NOT_NULL(p.get());
  TEST_ASSERT_EQUAL_INT(1, p.use_count());
  TEST_ASSERT_EQUAL_INT(1, p->a);
  TEST_ASSERT_EQUAL_INT(2, *p->b);
  TEST_ASSERT_EQUAL_PTR(&c, &p->c);
  p.reset();
  TEST_ASSERT_EQUAL_INT(0, Widget::alive);
}

static void test_make_shared_nothrow_constructs_const(void) {
  std::shared_ptr<const volatile int> p = ntd::make_shared_nothrow<const volatile int>(5);
  TEST_ASSERT_EQUAL_INT(5, *p);
}

static void test_make_shared_nothrow_supports_shared_from_this(void) {
  auto p = ntd::make_shared_nothrow<Self>();
  TEST_ASSERT_EQUAL_PTR(p.get(), p->shared_from_this().get());
}

static void test_make_shared_nothrow_allocates_as_make_shared_does(void) {
  if (!HEAP_REPLACED) {
    TEST_IGNORE_MESSAGE("operator new is not replaceable");
  }
  int c = 0;
  heap::watch();
  auto expected = std::make_shared<Widget>(1, nullptr, c);
  const heap::stats std_seen = heap::seen();
  heap::watch();
  auto actual = ntd::make_shared_nothrow<Widget>(1, nullptr, c);
  const heap::stats ntd_seen = heap::seen();
  heap::stop();
  TEST_ASSERT_EQUAL_size_t(1, std_seen.allocations + std_seen.array_allocations);
  TEST_ASSERT_EQUAL_size_t(1, ntd_seen.allocations + ntd_seen.array_allocations);
  TEST_ASSERT_EQUAL_size_t(std_seen.last_size, ntd_seen.last_size);
}

static void test_make_shared_nothrow_returns_null_when_allocation_fails(void) {
  if (!HEAP_REPLACED) {
    TEST_IGNORE_MESSAGE("operator new is not replaceable");
  }
  int c = 0;
  heap::watch();
  heap::fail(true);
  auto p = ntd::make_shared_nothrow<Widget>(1, nullptr, c);
  const heap::stats seen = heap::seen();
  heap::stop();
  TEST_ASSERT_NULL(p.get());
  TEST_ASSERT_EQUAL_INT(0, Widget::alive);
  TEST_ASSERT_EQUAL_size_t(0, seen.live);
}

static void test_make_shared_nothrow_frees_after_the_last_weak_ptr(void) {
  if (!HEAP_REPLACED) {
    TEST_IGNORE_MESSAGE("operator new is not replaceable");
  }
  int c = 0;
  heap::watch();
  auto p = ntd::make_shared_nothrow<Widget>(1, nullptr, c);
  std::weak_ptr<Widget> w = p;
  p.reset();
  const std::size_t live_with_weak = heap::seen().live;
  const int alive_with_weak = Widget::alive;
  w.reset();
  const std::size_t live_after = heap::seen().live;
  heap::stop();
  TEST_ASSERT_EQUAL_INT(0, alive_with_weak);
  TEST_ASSERT_EQUAL_size_t(1, live_with_weak);
  TEST_ASSERT_EQUAL_size_t(0, live_after);
}

#ifdef __cpp_exceptions
static void test_make_shared_nothrow_frees_when_the_constructor_throws(void) {
  heap::watch();
  int thrown = 0;
  try {
    (void)ntd::make_shared_nothrow<Throws>();
  } catch (int e) {
    thrown = e;
  }
  const heap::stats seen = heap::seen();
  heap::stop();
  TEST_ASSERT_EQUAL_INT(42, thrown);
  TEST_ASSERT_EQUAL_size_t(1, seen.allocations + seen.array_allocations);
  TEST_ASSERT_EQUAL_size_t(0, seen.live);
}
#endif

}  // namespace

void run_make_shared_nothrow_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_make_shared_nothrow_constructs_from_arguments);
  RUN_TEST(test_make_shared_nothrow_constructs_const);
  RUN_TEST(test_make_shared_nothrow_supports_shared_from_this);
  RUN_TEST(test_make_shared_nothrow_allocates_as_make_shared_does);
  RUN_TEST(test_make_shared_nothrow_returns_null_when_allocation_fails);
  RUN_TEST(test_make_shared_nothrow_frees_after_the_last_weak_ptr);
#ifdef __cpp_exceptions
  RUN_TEST(test_make_shared_nothrow_frees_when_the_constructor_throws);
#endif
}
