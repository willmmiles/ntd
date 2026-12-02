// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// Where ntd::expected departs from std::expected; see docs/expected.md.

#include <ntd.h>

#include <string>
#include <type_traits>
#include <utility>

#include <unity.h>

using ntd::errc;
using ntd::expected;

namespace {

static_assert(std::is_same<expected<int>::error_type, errc>::value, "E defaults to errc");
static_assert(sizeof(errc) == 1, "errc is one byte");

// expected<T, E> is trivially copyable and trivially destructible whenever T and E are.
struct Trivial {
  int a;
  char b;
};
static_assert(std::is_trivially_copyable<expected<void>>::value, "");
static_assert(std::is_trivially_copyable<expected<int>>::value, "");
static_assert(std::is_trivially_copyable<expected<Trivial, Trivial>>::value, "");
static_assert(std::is_trivially_destructible<expected<void>>::value, "");
static_assert(std::is_trivially_destructible<expected<Trivial, Trivial>>::value, "");
static_assert(!std::is_trivially_copyable<expected<std::string>>::value, "");
static_assert(!std::is_trivially_copyable<expected<void, std::string>>::value, "");

// expected<void, E> with a one-byte E costs two bytes.
static_assert(sizeof(expected<void>) == 2, "");

// value() is absent, because std::expected::value() throws.
template<class T, class = void> struct has_value_member : std::false_type {};
template<class T> struct has_value_member<T, decltype((void)std::declval<T &>().value())> : std::true_type {};
static_assert(!has_value_member<expected<int>>::value, "");
static_assert(!has_value_member<expected<void>>::value, "");

expected<int> half(int x) {
  if (x % 2) {
    return ntd::make_unexpected(errc::out_of_range);
  }
  return x / 2;
}

// make_unexpected deduces the decayed error type.
const errc oom = errc::out_of_memory;
static_assert(std::is_same<decltype(ntd::make_unexpected(oom)), ntd::unexpected<errc>>::value, "");

static void test_make_unexpected(void) {
  expected<int> odd = half(3);
  TEST_ASSERT(!odd.has_value());
  TEST_ASSERT(odd.error() == errc::out_of_range);

  expected<int> even = half(4);
  TEST_ASSERT(even.has_value());
  TEST_ASSERT(*even == 2);
}

// constexpr in C++11: construction and the const observers.  The tests ported from libc++ run in
// constant evaluation under C++20.
constexpr expected<int> five(5);
constexpr expected<int> failed = ntd::make_unexpected(errc::length_error);
static_assert(five.has_value() && *five == 5 && five == 5 && five.value_or(3) == 5, "");
static_assert(!failed && failed.error() == errc::length_error && failed.value_or(3) == 3, "");
static_assert(failed == ntd::make_unexpected(errc::length_error) && five != failed, "");
constexpr expected<void> void_failed(ntd::unexpect, errc::out_of_range);
static_assert(expected<void>().has_value() && void_failed.error() == errc::out_of_range, "");

constexpr int answer = 42;
constexpr expected<const int &> ref(answer);
static_assert(ref.has_value() && &*ref == &answer && ref == 42, "");

#if __cpp_constexpr >= 201304L
// constexpr in C++14: the non-const observers, and assignment that keeps the alternative.
constexpr int assign_in_place() {
  expected<int> e(1);
  e = 2;
  *e += 1;
  expected<int> f = ntd::make_unexpected(errc::out_of_memory);
  f = ntd::make_unexpected(errc::length_error);
  return *e + static_cast<int>(f.error());
}
static_assert(assign_in_place() == 3 + static_cast<int>(errc::length_error), "");
#endif

// expected<T &, E> refers to an object and never to a temporary.
static_assert(std::is_constructible<expected<int &>, int &>::value, "");
static_assert(!std::is_constructible<expected<int &>, const int &>::value, "");
static_assert(!std::is_constructible<expected<int &>, int &&>::value, "");
static_assert(!std::is_constructible<expected<const int &>, int &&>::value, "binding an rvalue would dangle");
static_assert(!std::is_constructible<expected<const long &>, int &>::value, "binding would make a temporary");
static_assert(!std::is_default_constructible<expected<int &>>::value, "");
static_assert(std::is_same<expected<int &>::value_type, int>::value, "");
static_assert(std::is_trivially_copyable<expected<int &>>::value, "");
static_assert(sizeof(expected<int &>) == 2 * sizeof(void *), "a pointer beside the error and a flag");

struct Base {
  int i;
};
struct Derived : Base {};
static_assert(std::is_convertible<expected<Derived &>, expected<Base &>>::value, "");
static_assert(!std::is_convertible<expected<Base &>, expected<Derived &>>::value, "");

static void test_reference_binds(void) {
  int x = 1;
  expected<int &> e = x;
  TEST_ASSERT(e.has_value());
  TEST_ASSERT(&*e == &x);
  *e = 2;
  TEST_ASSERT(x == 2);

  // const applies to the expected, not to the object.
  const expected<int &> c = x;
  *c = 3;
  TEST_ASSERT(x == 3);

  Derived d;
  d.i = 4;
  expected<Base &> b = expected<Derived &>(d);
  TEST_ASSERT(b->i == 4);
  TEST_ASSERT(&*b == &d);
}

static void test_reference_rebinds(void) {
  int x = 1, y = 2;
  expected<int &> e = x;
  e = expected<int &>(y);
  TEST_ASSERT(&*e == &y);
  TEST_ASSERT(x == 1);

  int &r = e.emplace(x);
  TEST_ASSERT(&r == &x);
  TEST_ASSERT(&*e == &x);
  TEST_ASSERT(y == 2);

  e = ntd::make_unexpected(errc::out_of_range);
  TEST_ASSERT(!e.has_value());
  TEST_ASSERT(e.error() == errc::out_of_range);
  e.emplace(y);
  TEST_ASSERT(&*e == &y);
}

static void test_reference_swap(void) {
  int x = 1, y = 2;
  expected<int &> a = x, b = y;
  swap(a, b);
  TEST_ASSERT(&*a == &y);
  TEST_ASSERT(&*b == &x);

  expected<int &> c = ntd::make_unexpected(errc::length_error);
  a.swap(c);
  TEST_ASSERT(!a.has_value());
  TEST_ASSERT(a.error() == errc::length_error);
  TEST_ASSERT(&*c == &y);
}

static void test_reference_compares_referents(void) {
  int x = 1, y = 1, z = 2;
  expected<int &> ex = x, ey = y, ez = z;
  expected<int &> failed = ntd::make_unexpected(errc::out_of_range);
  TEST_ASSERT(ex == ey);
  TEST_ASSERT(ex != ez);
  TEST_ASSERT(ex == 1);
  TEST_ASSERT(1 == ex);
  TEST_ASSERT(ex == expected<int>(1));
  TEST_ASSERT(failed != ex);
  TEST_ASSERT(failed == ntd::make_unexpected(errc::out_of_range));
  TEST_ASSERT(failed.value_or(7) == 7);
  TEST_ASSERT(ex.value_or(7) == 1);
}

}  // namespace

void run_ntd_expected_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_make_unexpected);
  RUN_TEST(test_reference_binds);
  RUN_TEST(test_reference_rebinds);
  RUN_TEST(test_reference_swap);
  RUN_TEST(test_reference_compares_referents);
}
