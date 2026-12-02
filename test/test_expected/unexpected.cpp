//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/utilities/expected/expected.unexpected.

#include "types.h"

#include <algorithm>

namespace {

// constexpr unexpected& operator=(const unexpected&) = default;
namespace assign_copy {
struct Error {
  int i;
  TEST_CONSTEXPR20 Error(int ii) : i(ii) {}
};
}  // namespace assign_copy

TEST_CONSTEXPR20 bool unexpected_assign_copy() {
  using namespace assign_copy;
  unexpected<Error> unex1(4);
  const unexpected<Error> unex2(5);
  unex1 = unex2;
  CHECK(unex1.error().i == 5);
  return true;
}

static void test_unexpected_assign_copy(void) {
  unexpected_assign_copy();
  CONSTEXPR_TEST(unexpected_assign_copy);
}

// constexpr unexpected& operator=(unexpected&&) = default;
namespace assign_move {
struct Error {
  int i;
  TEST_CONSTEXPR20 Error(int ii) : i(ii) {}
  TEST_CONSTEXPR20 Error &operator=(Error &&other) {
    i = other.i;
    other.i = 0;
    return *this;
  }
};
}  // namespace assign_move

TEST_CONSTEXPR20 bool unexpected_assign_move() {
  using namespace assign_move;
  unexpected<Error> unex1(4);
  unexpected<Error> unex2(5);
  unex1 = std::move(unex2);
  CHECK(unex1.error().i == 5);
  CHECK(unex2.error().i == 0);
  return true;
}

static void test_unexpected_assign_move(void) {
  unexpected_assign_move();
  CONSTEXPR_TEST(unexpected_assign_move);
}

// constexpr unexpected(const unexpected&) = default;
namespace ctor_copy {
struct Error {
  int i;
  TEST_CONSTEXPR20 Error(int ii) : i(ii) {}
};
}  // namespace ctor_copy

TEST_CONSTEXPR20 bool unexpected_ctor_copy() {
  using namespace ctor_copy;
  const unexpected<Error> unex(5);
  auto unex2 = unex;
  CHECK(unex2.error().i == 5);
  return true;
}

static void test_unexpected_ctor_copy(void) {
  unexpected_ctor_copy();
  CONSTEXPR_TEST(unexpected_ctor_copy);
}

// template<class Err = E>
//   constexpr explicit unexpected(Err&& e);
//
// Constraints:
// - is_same_v<remove_cvref_t<Err>, unexpected> is false; and
// - is_same_v<remove_cvref_t<Err>, in_place_t> is false; and
// - is_constructible_v<E, Err> is true.
//
// Effects: Direct-non-list-initializes unex with std::forward<Err>(e).
// Throws: Any exception thrown by the initialization of unex.
namespace ctor_error {
// Test Constraints:
static_assert(std::is_constructible<unexpected<int>, int>::value, "");

// is_same_v<remove_cvref_t<Err>, unexpected>
struct CstrFromUnexpected {
  CstrFromUnexpected(CstrFromUnexpected const &) = delete;
  CstrFromUnexpected(unexpected<CstrFromUnexpected> const &);
};
static_assert(!std::is_constructible<unexpected<CstrFromUnexpected>, unexpected<CstrFromUnexpected>>::value, "");

// is_same_v<remove_cvref_t<Err>, in_place_t>
struct CstrFromInplace {
  CstrFromInplace(in_place_t);
};
static_assert(!std::is_constructible<unexpected<CstrFromInplace>, in_place_t>::value, "");

// !is_constructible_v<E, Err>
struct Foo {};
static_assert(!std::is_constructible<unexpected<Foo>, int>::value, "");

// test explicit
static_assert(std::is_convertible<int, int>::value, "");
static_assert(!std::is_convertible<int, unexpected<int>>::value, "");

struct Error {
  int i;
  TEST_CONSTEXPR20 Error(int ii) : i(ii) {}
  TEST_CONSTEXPR20 Error(const Error &other) : i(other.i) {}
  TEST_CONSTEXPR20 Error(Error &&other) : i(other.i) {
    other.i = 0;
  }
  Error(std::initializer_list<Error>) {
    TEST_FAIL();
  }
};

struct Bar {
  int i;
  int j;
  TEST_CONSTEXPR20 Bar(int ii, int jj) : i(ii), j(jj) {}
};
}  // namespace ctor_error

TEST_CONSTEXPR20 bool unexpected_ctor_error() {
  using namespace ctor_error;
  // lvalue
  {
    Error e(5);
    unexpected<Error> unex(e);
    CHECK(unex.error().i == 5);
    CHECK(e.i == 5);
  }

  // rvalue
  {
    Error e(5);
    unexpected<Error> unex(std::move(e));
    CHECK(unex.error().i == 5);
    CHECK(e.i == 0);
  }

  // Direct-non-list-initializes: does not trigger initializer_list overload
  {
    Error e(5);
    unexpected<Error> unex(e);
    (void)unex;
  }

  // Test default template argument.
  // Without it, the template parameter cannot be deduced from an initializer list
  {
    unexpected<Bar> unex({5, 6});
    CHECK(unex.error().i == 5);
    CHECK(unex.error().j == 6);
  }
  return true;
}

static void test_unexpected_ctor_error(void) {
  unexpected_ctor_error();
  CONSTEXPR_TEST(unexpected_ctor_error);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_unexpected_ctor_error_exceptions(void) {
  struct Throwing {
    Throwing() = default;
    Throwing(const Throwing &) {
      throw Except{};
    }
  };

  Throwing t;
  try {
    unexpected<Throwing> u(t);
    TEST_FAIL();
  } catch (Except) {}
}
#endif

// template<class... Args>
//   constexpr explicit unexpected(in_place_t, Args&&... args);
//
// Constraints: is_constructible_v<E, Args...> is true.
//
// Effects: Direct-non-list-initializes unex with std::forward<Args>(args)....
//
// Throws: Any exception thrown by the initialization of unex.
namespace ctor_inplace {
// Test Constraints:
static_assert(std::is_constructible<unexpected<int>, in_place_t, int>::value, "");

// !is_constructible_v<E, Args...>
struct Foo {};
static_assert(!std::is_constructible<unexpected<Foo>, in_place_t, int>::value, "");

// test explicit
static_assert(ImplicitlyConstructible<int, int>::value, "");
static_assert(!ImplicitlyConstructible<unexpected<int>, in_place_t, int>::value, "");

struct Arg {
  int i;
  TEST_CONSTEXPR20 Arg(int ii) : i(ii) {}
  TEST_CONSTEXPR20 Arg(const Arg &other) : i(other.i) {}
  TEST_CONSTEXPR20 Arg(Arg &&other) : i(other.i) {
    other.i = 0;
  }
};

struct Error {
  Arg arg;
  TEST_CONSTEXPR20 explicit Error(const Arg &a) : arg(a) {}
  TEST_CONSTEXPR20 explicit Error(Arg &&a) : arg(std::move(a)) {}
  Error(std::initializer_list<Error>) : arg(0) {
    TEST_FAIL();
  }
};
}  // namespace ctor_inplace

TEST_CONSTEXPR20 bool unexpected_ctor_inplace() {
  using namespace ctor_inplace;
  // lvalue
  {
    Arg a{5};
    unexpected<Error> unex(in_place, a);
    CHECK(unex.error().arg.i == 5);
    CHECK(a.i == 5);
  }

  // rvalue
  {
    Arg a{5};
    unexpected<Error> unex(in_place, std::move(a));
    CHECK(unex.error().arg.i == 5);
    CHECK(a.i == 0);
  }

  // Direct-non-list-initializes: does not trigger initializer_list overload
  {
    Error e(5);
    unexpected<Error> unex(in_place, e);
    (void)unex;
  }
  return true;
}

static void test_unexpected_ctor_inplace(void) {
  unexpected_ctor_inplace();
  CONSTEXPR_TEST(unexpected_ctor_inplace);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_unexpected_ctor_inplace_exceptions(void) {
  struct Throwing {
    Throwing(int) {
      throw Except{};
    }
  };

  try {
    unexpected<Throwing> u(in_place, 5);
    TEST_FAIL();
  } catch (Except) {}
}
#endif

// template<class U, class... Args>
//   constexpr explicit unexpected(in_place_t, initializer_list<U> il, Args&&... args);
//
// Constraints: is_constructible_v<E, initializer_list<U>&, Args...> is true.
//
// Effects: Direct-non-list-initializes unex with il, std::forward<Args>(args)....
//
// Throws: Any exception thrown by the initialization of unex.
namespace ctor_inplace_init_list {
struct Arg {
  int i;
  TEST_CONSTEXPR20 Arg(int ii) : i(ii) {}
  TEST_CONSTEXPR20 Arg(const Arg &other) : i(other.i) {}
  TEST_CONSTEXPR20 Arg(Arg &&other) : i(other.i) {
    other.i = 0;
  }
};

struct Error {
  std::initializer_list<int> list;
  Arg arg;
  TEST_CONSTEXPR20 explicit Error(std::initializer_list<int> l, const Arg &a) : list(l), arg(a) {}
  TEST_CONSTEXPR20 explicit Error(std::initializer_list<int> l, Arg &&a) : list(l), arg(std::move(a)) {}
};

// Test Constraints:
static_assert(std::is_constructible<unexpected<Error>, in_place_t, std::initializer_list<int>, Arg>::value, "");

// !is_constructible_v<E, initializer_list<U>&, Args...>
static_assert(!std::is_constructible<unexpected<Error>, in_place_t, std::initializer_list<double>, Arg>::value, "");

// test explicit
static_assert(!ImplicitlyConstructible<unexpected<Error>, in_place_t, std::initializer_list<int>, Arg>::value, "");

TEST_CONSTEXPR20 bool equal(std::initializer_list<int> a, std::initializer_list<int> b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
}
}  // namespace ctor_inplace_init_list

TEST_CONSTEXPR20 bool unexpected_ctor_inplace_init_list() {
  using namespace ctor_inplace_init_list;
  // lvalue
  {
    Arg a{5};
    auto l = {1, 2, 3};
    unexpected<Error> unex(in_place, l, a);
    CHECK(unex.error().arg.i == 5);
    CHECK(equal(unex.error().list, l));
    CHECK(a.i == 5);
  }

  // rvalue
  {
    Arg a{5};
    auto l = {1, 2, 3};
    unexpected<Error> unex(in_place, l, std::move(a));
    CHECK(unex.error().arg.i == 5);
    CHECK(equal(unex.error().list, l));
    CHECK(a.i == 0);
  }
  return true;
}

static void test_unexpected_ctor_inplace_init_list(void) {
  unexpected_ctor_inplace_init_list();
  CONSTEXPR_TEST(unexpected_ctor_inplace_init_list);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_unexpected_ctor_inplace_init_list_exceptions(void) {
  struct Throwing {
    Throwing(std::initializer_list<int>, int) {
      throw Except{};
    }
  };

  try {
    unexpected<Throwing> u(in_place, {1, 2}, 5);
    TEST_FAIL();
  } catch (Except) {}
}
#endif

// constexpr unexpected(unexpected&&) = default;
namespace ctor_move {
struct Error {
  int i;
  TEST_CONSTEXPR20 Error(int ii) : i(ii) {}
  TEST_CONSTEXPR20 Error(Error &&other) : i(other.i) {
    other.i = 0;
  }
};
}  // namespace ctor_move

TEST_CONSTEXPR20 bool unexpected_ctor_move() {
  using namespace ctor_move;
  unexpected<Error> unex(5);
  auto unex2 = std::move(unex);
  CHECK(unex2.error().i == 5);
  CHECK(unex.error().i == 0);
  return true;
}

static void test_unexpected_ctor_move(void) {
  unexpected_ctor_move();
  CONSTEXPR_TEST(unexpected_ctor_move);
}

// template<class E2>
// friend constexpr bool operator==(const unexpected& x, const unexpected<E2>& y);
//
// Mandates: The expression x.error() == y.error() is well-formed and its result is convertible to bool.
//
// Returns: x.error() == y.error().
namespace equality {
struct Error {
  int i;
  TEST_CONSTEXPR20 friend bool operator==(const Error &lhs, const Error &rhs) {
    return lhs.i == rhs.i;
  }
  TEST_CONSTEXPR20 friend bool operator==(const Error &lhs, int rhs) noexcept {
    return lhs.i == rhs;
  }
  TEST_CONSTEXPR20 friend bool operator==(int lhs, const Error &rhs) noexcept {
    return lhs == rhs.i;
  }
};
}  // namespace equality

TEST_CONSTEXPR20 bool unexpected_equality() {
  using namespace equality;
  unexpected<Error> unex1(Error{2});
  unexpected<Error> unex2(Error{3});
  unexpected<Error> unex3(Error{2});
  CHECK(unex1 == unex3);
  CHECK(unex1 != unex2);
  CHECK(unex2 != unex3);

  unexpected<int> unex_i1(1);
  unexpected<int> unex_i2(2);

  CHECK(unex1 != unex_i1);
  CHECK(unex_i1 != unex1);
  CHECK(unex1 == unex_i2);
  CHECK(unex_i2 == unex1);
  return true;
}

static void test_unexpected_equality(void) {
  unexpected_equality();
  CONSTEXPR_TEST(unexpected_equality);
}

// constexpr const E& error() const & noexcept;
// constexpr E& error() & noexcept;
// constexpr const E&& error() const && noexcept;
// constexpr E&& error() && noexcept;
static_assert(noexcept(std::declval<const unexpected<int> &>().error()), "");
static_assert(noexcept(std::declval<unexpected<int> &>().error()), "");
static_assert(noexcept(std::declval<const unexpected<int> &&>().error()), "");
static_assert(noexcept(std::declval<unexpected<int> &&>().error()), "");

TEST_CONSTEXPR20 bool unexpected_error_const_ref() {
  const unexpected<int> unex(5);
  ASSERT_SAME_TYPE(decltype(unex.error()), const int &);
  CHECK(unex.error() == 5);
  return true;
}

static void test_unexpected_error_const_ref(void) {
  unexpected_error_const_ref();
  CONSTEXPR_TEST(unexpected_error_const_ref);
}

TEST_CONSTEXPR20 bool unexpected_error_const_ref_ref() {
  const unexpected<int> unex(5);
  ASSERT_SAME_TYPE(decltype(std::move(unex).error()), const int &&);
  CHECK(std::move(unex).error() == 5);
  return true;
}

static void test_unexpected_error_const_ref_ref(void) {
  unexpected_error_const_ref_ref();
  CONSTEXPR_TEST(unexpected_error_const_ref_ref);
}

TEST_CONSTEXPR20 bool unexpected_error_ref() {
  unexpected<int> unex(5);
  ASSERT_SAME_TYPE(decltype(unex.error()), int &);
  CHECK(unex.error() == 5);
  return true;
}

static void test_unexpected_error_ref(void) {
  unexpected_error_ref();
  CONSTEXPR_TEST(unexpected_error_ref);
}

TEST_CONSTEXPR20 bool unexpected_error_ref_ref() {
  unexpected<int> unex(5);
  ASSERT_SAME_TYPE(decltype(std::move(unex).error()), int &&);
  CHECK(std::move(unex).error() == 5);
  return true;
}

static void test_unexpected_error_ref_ref(void) {
  unexpected_error_ref_ref();
  CONSTEXPR_TEST(unexpected_error_ref_ref);
}

// friend constexpr void swap(unexpected& x, unexpected& y) noexcept(noexcept(x.swap(y)));
//
// Constraints: is_swappable_v<E> is true.
//
// Effects: Equivalent to x.swap(y).
//
// constexpr void swap(unexpected& other) noexcept(is_nothrow_swappable_v<E>);
//
// Mandates: is_swappable_v<E> is true.
//
// Effects: Equivalent to: using std::swap; swap(unex, other.unex);
namespace swap_test {
// test noexcept
struct NoexceptSwap {
  TEST_CONSTEXPR20 friend void swap(NoexceptSwap &, NoexceptSwap &) noexcept {}
};

struct MayThrowSwap {
  TEST_CONSTEXPR20 friend void swap(MayThrowSwap &, MayThrowSwap &) {}
};

static_assert(noexcept(swap(std::declval<unexpected<NoexceptSwap> &>(), std::declval<unexpected<NoexceptSwap> &>())), "");
static_assert(!noexcept(swap(std::declval<unexpected<MayThrowSwap> &>(), std::declval<unexpected<MayThrowSwap> &>())), "");
static_assert(noexcept(std::declval<unexpected<NoexceptSwap> &>().swap(std::declval<unexpected<NoexceptSwap> &>())), "");
static_assert(!noexcept(std::declval<unexpected<MayThrowSwap> &>().swap(std::declval<unexpected<MayThrowSwap> &>())), "");

// test constraint
struct NonSwappable {
  NonSwappable &operator=(const NonSwappable &) = delete;
};

static_assert(ntd::detail::is_swappable<unexpected<int>>::value, "");
static_assert(ntd::detail::is_swappable<unexpected<MayThrowSwap>>::value, "");
static_assert(!ntd::detail::is_swappable<unexpected<NonSwappable>>::value, "");

struct UnassignableADLSwap {
  TEST_CONSTEXPR20 UnassignableADLSwap(int ii) : i(ii) {}
  UnassignableADLSwap &operator=(const UnassignableADLSwap &) = delete;
  int i;
  TEST_CONSTEXPR20 friend void swap(UnassignableADLSwap &x, UnassignableADLSwap &y) {
    std::swap(x.i, y.i);
  }
};
}  // namespace swap_test

TEST_CONSTEXPR20 bool unexpected_swap_free() {
  using namespace swap_test;
  unexpected<UnassignableADLSwap> unex1(5);
  unexpected<UnassignableADLSwap> unex2(6);
  swap(unex1, unex2);
  CHECK(unex1.error().i == 6);
  CHECK(unex2.error().i == 5);
  return true;
}

static void test_unexpected_swap_free(void) {
  unexpected_swap_free();
  CONSTEXPR_TEST(unexpected_swap_free);
}

TEST_CONSTEXPR20 bool unexpected_swap_member() {
  using namespace swap_test;
  // using std::swap;
  {
    unexpected<int> unex1(5);
    unexpected<int> unex2(6);
    unex1.swap(unex2);
    CHECK(unex1.error() == 6);
    CHECK(unex2.error() == 5);
  }

  // adl swap
  {
    unexpected<UnassignableADLSwap> unex1(5);
    unexpected<UnassignableADLSwap> unex2(6);
    unex1.swap(unex2);
    CHECK(unex1.error().i == 6);
    CHECK(unex2.error().i == 5);
  }
  return true;
}

static void test_unexpected_swap_member(void) {
  unexpected_swap_member();
  CONSTEXPR_TEST(unexpected_swap_member);
}

}  // namespace

void run_unexpected_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_unexpected_assign_copy);
  RUN_TEST(test_unexpected_assign_move);
  RUN_TEST(test_unexpected_ctor_copy);
  RUN_TEST(test_unexpected_ctor_error);
  RUN_TEST(test_unexpected_ctor_inplace);
  RUN_TEST(test_unexpected_ctor_inplace_init_list);
  RUN_TEST(test_unexpected_ctor_move);
  RUN_TEST(test_unexpected_equality);
  RUN_TEST(test_unexpected_error_const_ref);
  RUN_TEST(test_unexpected_error_const_ref_ref);
  RUN_TEST(test_unexpected_error_ref);
  RUN_TEST(test_unexpected_error_ref_ref);
  RUN_TEST(test_unexpected_swap_free);
  RUN_TEST(test_unexpected_swap_member);
#ifndef TEST_HAS_NO_EXCEPTIONS
  RUN_TEST(test_unexpected_ctor_error_exceptions);
  RUN_TEST(test_unexpected_ctor_inplace_exceptions);
  RUN_TEST(test_unexpected_ctor_inplace_init_list_exceptions);
#endif
}
