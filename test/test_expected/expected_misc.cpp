//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/utilities/expected/expected.expected: dtor, observers, equality
// and swap.

#include "types.h"

#include <memory>

namespace {

template<class T1, class T2 = T1, class = void> struct HasOperatorEqual : std::false_type {};
template<class T1, class T2> struct HasOperatorEqual<T1, T2, decltype((void)(std::declval<T1 &>() == std::declval<T2 &>()))> : std::true_type {};

struct NonComparable {};

class EqualityComparable {
public:
  TEST_CONSTEXPR20 EqualityComparable(int value) : value_(value) {}

  TEST_CONSTEXPR20 friend bool operator==(const EqualityComparable &lhs, const EqualityComparable &rhs) noexcept {
    return lhs.value_ == rhs.value_;
  }

  TEST_CONSTEXPR20 friend bool operator!=(const EqualityComparable &lhs, const EqualityComparable &rhs) noexcept {
    return !(lhs == rhs);
  }

private:
  int value_;
};

struct ImplicitBool {
  bool val;
  TEST_CONSTEXPR20 operator bool() const {
    return val;
  };
  explicit operator bool() = delete;

  struct E1 {
    int x;
  };

  struct E2 {
    int y;
  };
};

TEST_CONSTEXPR20 ImplicitBool operator==(ImplicitBool::E1 lhs, ImplicitBool::E2 rhs) {
  return {lhs.x == rhs.y};
}

// constexpr ~expected();
//
// Effects: If has_value() is true, destroys val, otherwise destroys unex.
//
// Remarks: If is_trivially_destructible_v<T> is true, and is_trivially_destructible_v<E> is true,
// then this destructor is a trivial destructor.
namespace dtor {
struct NonTrivial {
  TEST_CONSTEXPR20 ~NonTrivial() {}
};

static_assert(std::is_trivially_destructible<expected<int, int>>::value, "");
static_assert(!std::is_trivially_destructible<expected<NonTrivial, int>>::value, "");
static_assert(!std::is_trivially_destructible<expected<int, NonTrivial>>::value, "");
static_assert(!std::is_trivially_destructible<expected<NonTrivial, NonTrivial>>::value, "");

struct TrackedDestroy {
  bool &destroyed;
  TEST_CONSTEXPR20 TrackedDestroy(bool &b) : destroyed(b) {}
  TEST_CONSTEXPR20 ~TrackedDestroy() {
    destroyed = true;
  }
};
}  // namespace dtor

TEST_CONSTEXPR20 bool expected_dtor() {
  using namespace dtor;
  // has value
  {
    bool valueDestroyed = false;
    {
      expected<TrackedDestroy, TrackedDestroy> e(in_place, valueDestroyed);
      (void)e;
    }
    CHECK(valueDestroyed);
  }

  // has error
  {
    bool errorDestroyed = false;
    {
      expected<TrackedDestroy, TrackedDestroy> e(unexpect, errorDestroyed);
      (void)e;
    }
    CHECK(errorDestroyed);
  }
  return true;
}

static void test_expected_dtor(void) {
  expected_dtor();
  CONSTEXPR_TEST(expected_dtor);
}

// unique_ptr is constexpr only from C++23.
static void test_expected_dtor_runtime(void) {
  expected<std::unique_ptr<int>, int> a = std::unique_ptr<int>(new int(42));
  CHECK(**a == 42);
}

// constexpr const T* operator->() const noexcept;
// constexpr T* operator->() noexcept;
static_assert(noexcept(std::declval<expected<int, int> &>().operator->()), "");
static_assert(noexcept(std::declval<const expected<int, int> &>().operator->()), "");

TEST_CONSTEXPR20 bool expected_arrow() {
  // const
  {
    const expected<int, int> e(5);
    ASSERT_SAME_TYPE(decltype(e.operator->()), const int *);
    auto x = e.operator->();
    CHECK(x == &(*e));
    CHECK(*x == 5);
  }

  // non-const
  {
    expected<int, int> e(5);
    ASSERT_SAME_TYPE(decltype(e.operator->()), int *);
    auto x = e.operator->();
    CHECK(x == &(*e));
    CHECK(*x == 5);
  }
  return true;
}

static void test_expected_arrow(void) {
  expected_arrow();
  CONSTEXPR_TEST(expected_arrow);
}

// constexpr explicit operator bool() const noexcept;
static_assert(noexcept(static_cast<bool>(std::declval<expected<int, int>>())), "");
static_assert(noexcept(static_cast<bool>(std::declval<const expected<int, int>>())), "");

// Test explicit
static_assert(!std::is_convertible<expected<int, int>, bool>::value, "");

TEST_CONSTEXPR20 bool expected_bool() {
  // has_value
  {
    const expected<int, int> e(5);
    CHECK(static_cast<bool>(e));
  }

  // !has_value
  {
    const expected<int, int> e(unexpect, 5);
    CHECK(!static_cast<bool>(e));
  }
  return true;
}

static void test_expected_bool(void) {
  expected_bool();
  CONSTEXPR_TEST(expected_bool);
}

// constexpr const T& operator*() const & noexcept;
// constexpr T& operator*() & noexcept;
// constexpr T&& operator*() && noexcept;
// constexpr const T&& operator*() const && noexcept;
static_assert(noexcept(*std::declval<expected<int, int> &>()), "");
static_assert(noexcept(*std::declval<const expected<int, int> &>()), "");
static_assert(noexcept(*std::declval<expected<int, int> &&>()), "");
static_assert(noexcept(*std::declval<const expected<int, int> &&>()), "");

TEST_CONSTEXPR20 bool expected_deref() {
  // non-const &
  {
    expected<int, int> e(5);
    ASSERT_SAME_TYPE(decltype(*e), int &);
    auto &&x = *e;
    CHECK(&x == &(*e));
    CHECK(x == 5);
  }

  // const &
  {
    const expected<int, int> e(5);
    ASSERT_SAME_TYPE(decltype(*e), const int &);
    auto &&x = *e;
    CHECK(&x == &(*e));
    CHECK(x == 5);
  }

  // non-const &&
  {
    expected<int, int> e(5);
    ASSERT_SAME_TYPE(decltype(*std::move(e)), int &&);
    auto &&x = *std::move(e);
    CHECK(&x == &(*e));
    CHECK(x == 5);
  }

  // const &&
  {
    const expected<int, int> e(5);
    ASSERT_SAME_TYPE(decltype(*std::move(e)), const int &&);
    auto &&x = *std::move(e);
    CHECK(&x == &(*e));
    CHECK(x == 5);
  }
  return true;
}

static void test_expected_deref(void) {
  expected_deref();
  CONSTEXPR_TEST(expected_deref);
}

// constexpr const E& error() const & noexcept;
// constexpr E& error() & noexcept;
// constexpr E&& error() && noexcept;
// constexpr const E&& error() const && noexcept;
static_assert(noexcept(std::declval<expected<int, int> &>().error()), "");
static_assert(noexcept(std::declval<const expected<int, int> &>().error()), "");
static_assert(noexcept(std::declval<expected<int, int> &&>().error()), "");
static_assert(noexcept(std::declval<const expected<int, int> &&>().error()), "");

TEST_CONSTEXPR20 bool expected_error() {
  // non-const &
  {
    expected<int, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(e.error()), int &);
    CHECK(e.error() == 5);
  }

  // const &
  {
    const expected<int, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(e.error()), const int &);
    CHECK(e.error() == 5);
  }

  // non-const &&
  {
    expected<int, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(std::move(e).error()), int &&);
    CHECK(std::move(e).error() == 5);
  }

  // const &&
  {
    const expected<int, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(std::move(e).error()), const int &&);
    CHECK(std::move(e).error() == 5);
  }
  return true;
}

static void test_expected_error(void) {
  expected_error();
  CONSTEXPR_TEST(expected_error);
}

// constexpr bool has_value() const noexcept;
static_assert(noexcept(std::declval<expected<int, int>>().has_value()), "");
static_assert(noexcept(std::declval<const expected<int, int>>().has_value()), "");

TEST_CONSTEXPR20 bool expected_has_value() {
  // has_value
  {
    const expected<int, int> e(5);
    CHECK(e.has_value());
  }

  // !has_value
  {
    const expected<int, int> e(unexpect, 5);
    CHECK(!e.has_value());
  }

  // The following test checks that the "has_value" flag is not overwritten
  // by the constructor of the value. This could happen because the flag is
  // stored in the tail padding of the value.
  //
  // See https://llvm.org/PR68552 and the linked PR.
  {
    const expected<TailClobberer<0>, bool> e = {};
    CHECK(e.has_value());
  }
  return true;
}

static void test_expected_has_value(void) {
  expected_has_value();
  CONSTEXPR_TEST(expected_has_value);
}

// template<class U> constexpr T value_or(U&& v) const &;
// template<class U> constexpr T value_or(U&& v) &&;
TEST_CONSTEXPR20 bool expected_value_or() {
  // const &, has_value()
  {
    const expected<int, int> e(5);
    ASSERT_SAME_TYPE(decltype(e.value_or(10)), int);
    CHECK(e.value_or(10) == 5);
  }

  // const &, !has_value()
  {
    const expected<int, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(e.value_or(10)), int);
    CHECK(e.value_or(10) == 10);
  }

  // &&, has_value()
  {
    expected<MoveOnly, int> e(in_place, 5);
    ASSERT_SAME_TYPE(decltype(std::move(e).value_or(10)), MoveOnly);
    MoveOnly x = std::move(e).value_or(10);
    CHECK(x == 5);
  }

  // &&, !has_value()
  {
    expected<MoveOnly, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(std::move(e).value_or(10)), MoveOnly);
    MoveOnly x = std::move(e).value_or(10);
    CHECK(x == 10);
  }
  return true;
}

static void test_expected_value_or(void) {
  expected_value_or();
  CONSTEXPR_TEST(expected_value_or);
}

// template<class T2> friend constexpr bool operator==(const expected& x, const T2& v);
//
// https://wg21.link/P3379R0
static_assert(HasOperatorEqual<expected<int, int>, int>::value, "");
static_assert(HasOperatorEqual<expected<int, int>, EqualityComparable>::value, "");
static_assert(!HasOperatorEqual<expected<int, int>, NonComparable>::value, "");

TEST_CONSTEXPR20 bool expected_equality_t2() {
  // x.has_value()
  {
    const expected<EqualityComparable, int> e1(in_place, 5);
    int i2 = 10;
    int i3 = 5;
    CHECK(e1 != i2);
    CHECK(e1 == i3);
  }

  // !x.has_value()
  {
    const expected<EqualityComparable, int> e1(unexpect, 5);
    int i2 = 10;
    int i3 = 5;
    CHECK(e1 != i2);
    CHECK(e1 != i3);
  }

  // Regression test for https://llvm.org/PR160431: the constraint of this overload
  // would recurse when ADL on the comparison found the same hidden friend through a
  // type whose associated namespaces reach expected.
  {
    std::pair<int, expected<int, int>> p1, p2;
    CHECK(p1 == p2);
  }

  // LWG4366
  {  // x.has_value()
    const expected<ImplicitBool::E1, int> e1(ImplicitBool::E1{1});
    CHECK(e1 == ImplicitBool::E2{1});
    CHECK(e1 != ImplicitBool::E2{3});
  }
  {  // !x.has_value()
    const expected<ImplicitBool::E1, int> e1(unexpect, 1);
    CHECK(e1 != ImplicitBool::E2{1});
    CHECK(e1 != ImplicitBool::E2{2});
  }
  return true;
}

static void test_expected_equality_t2(void) {
  expected_equality_t2();
  CONSTEXPR_TEST(expected_equality_t2);
}

// template<class T2, class E2> requires (!is_void_v<T2>)
//   friend constexpr bool operator==(const expected& x, const expected<T2, E2>& y);
static_assert(!HasOperatorEqual<NonComparable, NonComparable>::value, "");
static_assert(HasOperatorEqual<expected<int, int>, expected<int, int>>::value, "");
static_assert(HasOperatorEqual<expected<int, int>, expected<short, short>>::value, "");

// https://wg21.link/P3379R0
static_assert(!HasOperatorEqual<expected<int, int>, expected<void, int>>::value, "");
static_assert(!HasOperatorEqual<expected<NonComparable, int>, expected<NonComparable, int>>::value, "");
static_assert(!HasOperatorEqual<expected<int, NonComparable>, expected<int, NonComparable>>::value, "");
static_assert(!HasOperatorEqual<expected<NonComparable, int>, expected<int, NonComparable>>::value, "");
static_assert(!HasOperatorEqual<expected<int, NonComparable>, expected<NonComparable, int>>::value, "");

TEST_CONSTEXPR20 bool expected_equality_other_expected() {
  // x.has_value() && y.has_value()
  {
    const expected<int, int> e1(5);
    const expected<int, int> e2(10);
    const expected<int, int> e3(5);
    CHECK(e1 != e2);
    CHECK(e1 == e3);
  }

  // !x.has_value() && y.has_value()
  {
    const expected<int, int> e1(unexpect, 5);
    const expected<int, int> e2(10);
    const expected<int, int> e3(5);
    CHECK(e1 != e2);
    CHECK(e1 != e3);
  }

  // x.has_value() && !y.has_value()
  {
    const expected<int, int> e1(5);
    const expected<int, int> e2(unexpect, 10);
    const expected<int, int> e3(unexpect, 5);
    CHECK(e1 != e2);
    CHECK(e1 != e3);
  }

  // !x.has_value() && !y.has_value()
  {
    const expected<int, int> e1(unexpect, 5);
    const expected<int, int> e2(unexpect, 10);
    const expected<int, int> e3(unexpect, 5);
    CHECK(e1 != e2);
    CHECK(e1 == e3);
  }
  return true;
}

static void test_expected_equality_other_expected(void) {
  expected_equality_other_expected();
  CONSTEXPR_TEST(expected_equality_other_expected);
}

// template<class E2> friend constexpr bool operator==(const expected& x, const unexpected<E2>& e);
//
// https://wg21.link/P3379R0
static_assert(HasOperatorEqual<expected<EqualityComparable, EqualityComparable>, unexpected<int>>::value, "");
static_assert(HasOperatorEqual<expected<EqualityComparable, int>, unexpected<EqualityComparable>>::value, "");
static_assert(!HasOperatorEqual<expected<EqualityComparable, NonComparable>, unexpected<int>>::value, "");

TEST_CONSTEXPR20 bool expected_equality_unexpected() {
  // x.has_value()
  {
    const expected<EqualityComparable, EqualityComparable> e1(in_place, 5);
    unexpected<int> un2(10);
    unexpected<int> un3(5);
    CHECK(e1 != un2);
    CHECK(e1 != un3);
  }

  // !x.has_value()
  {
    const expected<EqualityComparable, EqualityComparable> e1(unexpect, 5);
    unexpected<int> un2(10);
    unexpected<int> un3(5);
    CHECK(e1 != un2);
    CHECK(e1 == un3);
  }

  // LWG4366
  {  // x.has_value()
    const expected<int, ImplicitBool::E1> e1(in_place, 1);
    const unexpected<ImplicitBool::E2> u2{ImplicitBool::E2{1}};
    const unexpected<ImplicitBool::E2> u3{ImplicitBool::E2{2}};
    CHECK(e1 != u2);
    CHECK(e1 != u3);
  }
  {  // !x.has_value()
    const unexpected<ImplicitBool::E1> u1{ImplicitBool::E1{1}};
    const unexpected<ImplicitBool::E2> u2{ImplicitBool::E2{1}};
    const unexpected<ImplicitBool::E2> u3{ImplicitBool::E2{2}};
    const expected<int, ImplicitBool::E1> e1(u1);
    CHECK(e1 == u2);
    CHECK(e1 != u3);
  }
  return true;
}

static void test_expected_equality_unexpected(void) {
  expected_equality_unexpected();
  CONSTEXPR_TEST(expected_equality_unexpected);
}

// constexpr void swap(expected& rhs) noexcept(see below);
//
// Constraints:
// is_swappable_v<T> is true and
// is_swappable_v<E> is true and
// is_move_constructible_v<T> && is_move_constructible_v<E> is true, and
// is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E> is true.
//
// Throws: Any exception thrown by the expressions in the Effects.
// Remarks: The exception specification is equivalent to:
// is_nothrow_move_constructible_v<T> && is_nothrow_swappable_v<T> &&
// is_nothrow_move_constructible_v<E> && is_nothrow_swappable_v<E>
//
// friend constexpr void swap(expected& x, expected& y) noexcept(noexcept(x.swap(y)));
namespace swap_test {
using ntd::detail::is_nothrow_swappable;
using ntd::detail::is_swappable;

template<class T, class E, class = void> struct HasMemberSwap : std::false_type {};
template<class T, class E> struct HasMemberSwap<T, E, decltype(std::declval<expected<T, E> &>().swap(std::declval<expected<T, E> &>()))> : std::true_type {};

template<class T, class E>
struct MemberSwapNoexcept : std::integral_constant<bool, noexcept(std::declval<expected<T, E> &>().swap(std::declval<expected<T, E> &>()))> {};

// Test Constraints:
static_assert(HasMemberSwap<int, int>::value, "");
static_assert(is_swappable<expected<int, int>>::value, "");

// In a namespace of its own, so that GCC before 11 does not pick the deleted swap() for the
// dependent call in FreeSwap below.
namespace not_swappable {
struct NotSwappable {
  NotSwappable operator=(const NotSwappable &) = delete;
};
void swap(NotSwappable &, NotSwappable &) = delete;
}  // namespace not_swappable
using not_swappable::NotSwappable;

// !is_swappable_v<T>
static_assert(!HasMemberSwap<NotSwappable, int>::value, "");
static_assert(!is_swappable<expected<NotSwappable, int>>::value, "");

// !is_swappable_v<E>
static_assert(!HasMemberSwap<int, NotSwappable>::value, "");
static_assert(!is_swappable<expected<int, NotSwappable>>::value, "");

struct NotMoveConstructible {
  NotMoveConstructible(NotMoveConstructible &&) = delete;
  TEST_CONSTEXPR20 friend void swap(NotMoveConstructible &, NotMoveConstructible &) {}
};

// !is_move_constructible_v<T>
static_assert(!HasMemberSwap<NotMoveConstructible, int>::value, "");
static_assert(!is_swappable<expected<NotMoveConstructible, int>>::value, "");

// !is_move_constructible_v<E>
static_assert(!HasMemberSwap<int, NotMoveConstructible>::value, "");
static_assert(!is_swappable<expected<int, NotMoveConstructible>>::value, "");

struct MoveMayThrow {
  MoveMayThrow(MoveMayThrow &&) noexcept(false);
  TEST_CONSTEXPR20 friend void swap(MoveMayThrow &, MoveMayThrow &) noexcept {}
};

// !is_nothrow_move_constructible_v<T> && is_nothrow_move_constructible_v<E>
static_assert(HasMemberSwap<MoveMayThrow, int>::value, "");
static_assert(is_swappable<expected<MoveMayThrow, int>>::value, "");

// is_nothrow_move_constructible_v<T> && !is_nothrow_move_constructible_v<E>
static_assert(HasMemberSwap<int, MoveMayThrow>::value, "");
static_assert(is_swappable<expected<int, MoveMayThrow>>::value, "");

// !is_nothrow_move_constructible_v<T> && !is_nothrow_move_constructible_v<E>
static_assert(!HasMemberSwap<MoveMayThrow, MoveMayThrow>::value, "");
static_assert(!is_swappable<expected<MoveMayThrow, MoveMayThrow>>::value, "");

// Test noexcept
static_assert(MemberSwapNoexcept<int, int>::value, "");
static_assert(is_nothrow_swappable<expected<int, int>>::value, "");

// !is_nothrow_move_constructible_v<T>
static_assert(!MemberSwapNoexcept<MoveMayThrow, int>::value, "");
static_assert(!is_nothrow_swappable<expected<MoveMayThrow, int>>::value, "");

// !is_nothrow_move_constructible_v<E>
static_assert(!MemberSwapNoexcept<int, MoveMayThrow>::value, "");
static_assert(!is_nothrow_swappable<expected<int, MoveMayThrow>>::value, "");

struct SwapMayThrow {
  TEST_CONSTEXPR20 friend void swap(SwapMayThrow &, SwapMayThrow &) noexcept(false) {}
};

// !is_nothrow_swappable_v<T>
static_assert(!MemberSwapNoexcept<SwapMayThrow, int>::value, "");
static_assert(!is_nothrow_swappable<expected<SwapMayThrow, int>>::value, "");

// !is_nothrow_swappable_v<E>
static_assert(!MemberSwapNoexcept<int, SwapMayThrow>::value, "");
static_assert(!is_nothrow_swappable<expected<int, SwapMayThrow>>::value, "");

struct MemberSwap {
  template<class X> TEST_CONSTEXPR20 void operator()(X &x, X &y) const {
    x.swap(y);
  }
};

struct FreeSwap {
  template<class X> TEST_CONSTEXPR20 void operator()(X &x, X &y) const {
    swap(x, y);
  }
};

template<class Swap> TEST_CONSTEXPR20 void test(Swap swapper) {
  // this->has_value() && rhs.has_value()
  {
    expected<ADLSwap, int> x(in_place, 5);
    expected<ADLSwap, int> y(in_place, 10);
    swapper(x, y);

    CHECK(x.has_value());
    CHECK(x->i == 10);
    CHECK(x->adlSwapCalled);
    CHECK(y.has_value());
    CHECK(y->i == 5);
    CHECK(y->adlSwapCalled);
  }

  // !this->has_value() && !rhs.has_value()
  {
    expected<int, ADLSwap> x(unexpect, 5);
    expected<int, ADLSwap> y(unexpect, 10);
    swapper(x, y);

    CHECK(!x.has_value());
    CHECK(x.error().i == 10);
    CHECK(x.error().adlSwapCalled);
    CHECK(!y.has_value());
    CHECK(y.error().i == 5);
    CHECK(y.error().adlSwapCalled);
  }

  // this->has_value() && !rhs.has_value()
  // && is_nothrow_move_constructible_v<E>
  {
    expected<TrackedMove<true>, TrackedMove<true>> e1(in_place, 5);
    expected<TrackedMove<true>, TrackedMove<true>> e2(unexpect, 10);

    swapper(e1, e2);

    CHECK(!e1.has_value());
    CHECK(e1.error().i == 10);
    CHECK(e2.has_value());
    CHECK(e2->i == 5);

    CHECK(e1.error().numberOfMoves == 2);
    CHECK(!e1.error().swapCalled);
    CHECK(e2->numberOfMoves == 1);
    CHECK(!e2->swapCalled);
  }

  // this->has_value() && !rhs.has_value()
  // && !is_nothrow_move_constructible_v<E>
  {
    expected<TrackedMove<true>, TrackedMove<false>> e1(in_place, 5);
    expected<TrackedMove<true>, TrackedMove<false>> e2(unexpect, 10);

    swapper(e1, e2);

    CHECK(!e1.has_value());
    CHECK(e1.error().i == 10);
    CHECK(e2.has_value());
    CHECK(e2->i == 5);

    CHECK(e1.error().numberOfMoves == 1);
    CHECK(!e1.error().swapCalled);
    CHECK(e2->numberOfMoves == 2);
    CHECK(!e2->swapCalled);
  }

  // !this->has_value() && rhs.has_value()
  // && is_nothrow_move_constructible_v<E>
  {
    expected<TrackedMove<true>, TrackedMove<true>> e1(unexpect, 10);
    expected<TrackedMove<true>, TrackedMove<true>> e2(in_place, 5);

    swapper(e1, e2);

    CHECK(e1.has_value());
    CHECK(e1->i == 5);
    CHECK(!e2.has_value());
    CHECK(e2.error().i == 10);

    CHECK(e1->numberOfMoves == 1);
    CHECK(!e1->swapCalled);
    CHECK(e2.error().numberOfMoves == 2);
    CHECK(!e2.error().swapCalled);
  }

  // !this->has_value() && rhs.has_value()
  // && !is_nothrow_move_constructible_v<E>
  {
    expected<TrackedMove<true>, TrackedMove<false>> e1(unexpect, 10);
    expected<TrackedMove<true>, TrackedMove<false>> e2(in_place, 5);

    swapper(e1, e2);

    CHECK(e1.has_value());
    CHECK(e1->i == 5);
    CHECK(!e2.has_value());
    CHECK(e2.error().i == 10);

    CHECK(e1->numberOfMoves == 2);
    CHECK(!e1->swapCalled);
    CHECK(e2.error().numberOfMoves == 1);
    CHECK(!e2.error().swapCalled);
  }

  // TailClobberer
  {
    // is_nothrow_move_constructible_v<E>
    {
      expected<TailClobbererNonTrivialMove<0, true>, TailClobbererNonTrivialMove<1, true>> x(in_place);
      expected<TailClobbererNonTrivialMove<0, true>, TailClobbererNonTrivialMove<1, true>> y(unexpect);

      swapper(x, y);

      // Both of these would fail if adjusting the "has value" flags happened
      // _before_ constructing the member objects inside the `swap`.
      CHECK(!x.has_value());
      CHECK(y.has_value());
    }

    // !is_nothrow_move_constructible_v<E>
    {
      expected<TailClobbererNonTrivialMove<0, true>, TailClobbererNonTrivialMove<1, false>> x(in_place);
      expected<TailClobbererNonTrivialMove<0, true>, TailClobbererNonTrivialMove<1, false>> y(unexpect);

      swapper(x, y);

      // Both of these would fail if adjusting the "has value" flags happened
      // _before_ constructing the member objects inside the `swap`.
      CHECK(!x.has_value());
      CHECK(y.has_value());
    }
  }

  // CheckForInvalidWrites
  {
    {
      CheckForInvalidWrites<true> x(unexpect);
      CheckForInvalidWrites<true> y;

      x.swap(y);

      CHECK(x.check());
      CHECK(y.check());
    }
    {
      CheckForInvalidWrites<false> x(unexpect);
      CheckForInvalidWrites<false> y;

      x.swap(y);

      CHECK(x.check());
      CHECK(y.check());
    }
  }
}

#ifndef TEST_HAS_NO_EXCEPTIONS
template<class Swap> TEST_CONSTEXPR20 void testException(Swap swapper) {
  // !e1.has_value() && e2.has_value()
  {
    expected<ThrowOnMoveConstruct, int> e1(unexpect, 5);
    expected<ThrowOnMoveConstruct, int> e2(in_place);
    try {
      swapper(e1, e2);
      TEST_FAIL();
    } catch (Except) {
      CHECK(!e1.has_value());
      CHECK(e1.error() == 5);
    }
  }

  // e1.has_value() && !e2.has_value()
  {
    expected<int, ThrowOnMoveConstruct> e1(5);
    expected<int, ThrowOnMoveConstruct> e2(unexpect);
    try {
      swapper(e1, e2);
      TEST_FAIL();
    } catch (Except) {
      CHECK(e1.has_value());
      CHECK(*e1 == 5);
    }
  }

  // TailClobberer
  {
    // is_nothrow_move_constructible_v<E>
    {
      expected<TailClobbererNonTrivialMove<0, false, true>, TailClobbererNonTrivialMove<1>> x(in_place);
      expected<TailClobbererNonTrivialMove<0, false, true>, TailClobbererNonTrivialMove<1>> y(unexpect);
      try {
        swapper(x, y);
        TEST_FAIL();
      } catch (Except) {
        CHECK(x.has_value());
        // This would fail if `TailClobbererNonTrivialMove<1>` clobbered the
        // flag when rolling back the swap.
        CHECK(!y.has_value());
      }
    }

    // !is_nothrow_move_constructible_v<E>
    {
      expected<TailClobbererNonTrivialMove<0>, TailClobbererNonTrivialMove<1, false, true>> x(in_place);
      expected<TailClobbererNonTrivialMove<0>, TailClobbererNonTrivialMove<1, false, true>> y(unexpect);
      try {
        swapper(x, y);
        TEST_FAIL();
      } catch (Except) {
        // This would fail if `TailClobbererNonTrivialMove<0>` clobbered the
        // flag when rolling back the swap.
        CHECK(x.has_value());
        CHECK(!y.has_value());
      }
    }
  }
}
#endif
}  // namespace swap_test

TEST_CONSTEXPR20 bool expected_swap_member() {
  swap_test::test(swap_test::MemberSwap{});
  return true;
}

static void test_expected_swap_member(void) {
  expected_swap_member();
  CONSTEXPR_TEST(expected_swap_member);
}

TEST_CONSTEXPR20 bool expected_swap_free() {
  swap_test::test(swap_test::FreeSwap{});
  return true;
}

static void test_expected_swap_free(void) {
  expected_swap_free();
  CONSTEXPR_TEST(expected_swap_free);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_swap_member_exceptions(void) {
  swap_test::testException(swap_test::MemberSwap{});
}

static void test_expected_swap_free_exceptions(void) {
  swap_test::testException(swap_test::FreeSwap{});
}
#endif

}  // namespace

void run_expected_misc_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_expected_dtor);
  RUN_TEST(test_expected_dtor_runtime);
  RUN_TEST(test_expected_arrow);
  RUN_TEST(test_expected_bool);
  RUN_TEST(test_expected_deref);
  RUN_TEST(test_expected_error);
  RUN_TEST(test_expected_has_value);
  RUN_TEST(test_expected_value_or);
  RUN_TEST(test_expected_equality_t2);
  RUN_TEST(test_expected_equality_other_expected);
  RUN_TEST(test_expected_equality_unexpected);
  RUN_TEST(test_expected_swap_member);
  RUN_TEST(test_expected_swap_free);
#ifndef TEST_HAS_NO_EXCEPTIONS
  RUN_TEST(test_expected_swap_member_exceptions);
  RUN_TEST(test_expected_swap_free_exceptions);
#endif
}
