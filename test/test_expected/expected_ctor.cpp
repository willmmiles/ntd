//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/utilities/expected/expected.expected/ctor.

#include "types.h"

#include <tuple>
#include <vector>

using ntd::detail::enable_if_t;

namespace {

// constexpr expected();
// Constraints: is_default_constructible_v<T> is true.
//
// Effects: Value-initializes val.
// Postconditions: has_value() is true.
//
// Throws: Any exception thrown by the initialization of val.
namespace ctor_default {
struct NoDedefaultCtor {
  NoDedefaultCtor() = delete;
};

// Test constraints
static_assert(std::is_default_constructible<expected<int, int>>::value, "");
static_assert(!std::is_default_constructible<expected<NoDedefaultCtor, int>>::value, "");

struct MyInt {
  int i;
  TEST_CONSTEXPR20 friend bool operator==(const MyInt &x, const MyInt &y) {
    return x.i == y.i;
  }
};

template<class T, class E> TEST_CONSTEXPR20 void testDefaultCtor() {
  expected<T, E> e;
  CHECK(e.has_value());
  CHECK(*e == T());
}

template<class T> TEST_CONSTEXPR20 void testTypes() {
  testDefaultCtor<T, bool>();
  testDefaultCtor<T, int>();
  testDefaultCtor<T, NoDedefaultCtor>();
}
}  // namespace ctor_default

TEST_CONSTEXPR20 bool expected_ctor_default() {
  using namespace ctor_default;
  testTypes<int>();
  testTypes<MyInt>();
  testTypes<TailClobberer<0>>();
  return true;
}

static void test_expected_ctor_default(void) {
  expected_ctor_default();
  CONSTEXPR_TEST(expected_ctor_default);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_default_exceptions(void) {
  struct Throwing {
    Throwing() {
      throw Except{};
    };
  };

  try {
    expected<Throwing, int> u;
    TEST_FAIL();
  } catch (Except) {}
}
#endif

// constexpr expected(const expected& rhs);
//
// Effects: If rhs.has_value() is true, direct-non-list-initializes val with *rhs.
// Otherwise, direct-non-list-initializes unex with rhs.error().
//
// Postconditions: rhs.has_value() == this->has_value().
//
// Throws: Any exception thrown by the initialization of val or unex.
//
// Remarks: This constructor is defined as deleted unless
// - is_copy_constructible_v<T> is true and
// - is_copy_constructible_v<E> is true.
//
// This constructor is trivial if
// - is_trivially_copy_constructible_v<T> is true and
// - is_trivially_copy_constructible_v<E> is true.
namespace ctor_copy {
struct NonCopyable {
  NonCopyable(const NonCopyable &) = delete;
};

struct CopyableNonTrivial {
  int i;
  TEST_CONSTEXPR20 CopyableNonTrivial(int ii) : i(ii) {}
  TEST_CONSTEXPR20 CopyableNonTrivial(const CopyableNonTrivial &o) {
    i = o.i;
  }
};

// Test: This constructor is defined as deleted unless
// - is_copy_constructible_v<T> is true and
// - is_copy_constructible_v<E> is true.
static_assert(std::is_copy_constructible<expected<int, int>>::value, "");
static_assert(std::is_copy_constructible<expected<CopyableNonTrivial, int>>::value, "");
static_assert(std::is_copy_constructible<expected<int, CopyableNonTrivial>>::value, "");
static_assert(std::is_copy_constructible<expected<CopyableNonTrivial, CopyableNonTrivial>>::value, "");
static_assert(!std::is_copy_constructible<expected<NonCopyable, int>>::value, "");
static_assert(!std::is_copy_constructible<expected<int, NonCopyable>>::value, "");
static_assert(!std::is_copy_constructible<expected<NonCopyable, NonCopyable>>::value, "");

// Test: This constructor is trivial if
// - is_trivially_copy_constructible_v<T> is true and
// - is_trivially_copy_constructible_v<E> is true.
static_assert(std::is_trivially_copy_constructible<expected<int, int>>::value, "");
static_assert(!std::is_trivially_copy_constructible<expected<CopyableNonTrivial, int>>::value, "");
static_assert(!std::is_trivially_copy_constructible<expected<int, CopyableNonTrivial>>::value, "");
static_assert(!std::is_trivially_copy_constructible<expected<CopyableNonTrivial, CopyableNonTrivial>>::value, "");

struct Any {
  Any() = default;
  Any(const Any &) = default;
  Any &operator=(const Any &) = default;
  template<class T, enable_if_t<!std::is_same<Any, typename std::decay<T>::type>::value && std::is_copy_constructible<typename std::decay<T>::type>::value> = 0>
  TEST_CONSTEXPR20 Any(T &&) {}
};
}  // namespace ctor_copy

TEST_CONSTEXPR20 bool expected_ctor_copy() {
  using namespace ctor_copy;
  // copy the value non-trivial
  {
    const expected<CopyableNonTrivial, int> e1(5);
    auto e2 = e1;
    CHECK(e2.has_value());
    CHECK(e2->i == 5);
  }

  // copy the error non-trivial
  {
    const expected<int, CopyableNonTrivial> e1(unexpect, 5);
    auto e2 = e1;
    CHECK(!e2.has_value());
    CHECK(e2.error().i == 5);
  }

  // copy the value trivial
  {
    const expected<int, int> e1(5);
    auto e2 = e1;
    CHECK(e2.has_value());
    CHECK(*e2 == 5);
  }

  // copy the error trivial
  {
    const expected<int, int> e1(unexpect, 5);
    auto e2 = e1;
    CHECK(!e2.has_value());
    CHECK(e2.error() == 5);
  }

  // copy TailClobberer as value
  {
    const expected<TailClobberer<0>, bool> e1;
    auto e2 = e1;
    CHECK(e2.has_value());
  }

  // copy TailClobberer as error
  {
    const expected<bool, TailClobberer<1>> e1(unexpect);
    auto e2 = e1;
    CHECK(!e2.has_value());
  }

  {
    // https://llvm.org/PR92676
    expected<Any, int> e1;
    auto e2 = e1;
    CHECK(e2.has_value());
  }
  return true;
}

static void test_expected_ctor_copy(void) {
  expected_ctor_copy();
  CONSTEXPR_TEST(expected_ctor_copy);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_copy_exceptions(void) {
  struct Throwing {
    Throwing() = default;
    Throwing(const Throwing &) {
      throw Except{};
    }
  };

  // throw on copying value
  {
    const expected<Throwing, int> e1;
    try {
      auto e2 = e1;
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }

  // throw on copying error
  {
    const expected<int, Throwing> e1(unexpect);
    try {
      auto e2 = e1;
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

// constexpr expected(expected&& rhs) noexcept(see below);
//
// Constraints:
// - is_move_constructible_v<T> is true and
// - is_move_constructible_v<E> is true.
//
// Effects: If rhs.has_value() is true, direct-non-list-initializes val with std::move(*rhs).
// Otherwise, direct-non-list-initializes unex with std::move(rhs.error()).
//
// Postconditions: rhs.has_value() is unchanged; rhs.has_value() == this->has_value() is true.
//
// Throws: Any exception thrown by the initialization of val or unex.
//
// Remarks: The exception specification is equivalent to is_nothrow_move_constructible_v<T> && is_nothrow_move_constructible_v<E>.
//
// This constructor is trivial if
// - is_trivially_move_constructible_v<T> is true and
// - is_trivially_move_constructible_v<E> is true.
namespace ctor_move {
struct NonMovable {
  NonMovable(NonMovable &&) = delete;
};

struct MovableNonTrivial {
  int i;
  TEST_CONSTEXPR20 MovableNonTrivial(int ii) : i(ii) {}
  TEST_CONSTEXPR20 MovableNonTrivial(MovableNonTrivial &&o) : i(o.i) {
    o.i = 0;
  }
};

struct MoveMayThrow {
  TEST_CONSTEXPR20 MoveMayThrow(MoveMayThrow &&) {}
};

// Test Constraints:
// - is_move_constructible_v<T> is true and
// - is_move_constructible_v<E> is true.
static_assert(std::is_move_constructible<expected<int, int>>::value, "");
static_assert(std::is_move_constructible<expected<MovableNonTrivial, int>>::value, "");
static_assert(std::is_move_constructible<expected<int, MovableNonTrivial>>::value, "");
static_assert(std::is_move_constructible<expected<MovableNonTrivial, MovableNonTrivial>>::value, "");
static_assert(!std::is_move_constructible<expected<NonMovable, int>>::value, "");
static_assert(!std::is_move_constructible<expected<int, NonMovable>>::value, "");
static_assert(!std::is_move_constructible<expected<NonMovable, NonMovable>>::value, "");

// Test: This constructor is trivial if
// - is_trivially_move_constructible_v<T> is true and
// - is_trivially_move_constructible_v<E> is true.
static_assert(std::is_trivially_move_constructible<expected<int, int>>::value, "");
static_assert(!std::is_trivially_move_constructible<expected<MovableNonTrivial, int>>::value, "");
static_assert(!std::is_trivially_move_constructible<expected<int, MovableNonTrivial>>::value, "");
static_assert(!std::is_trivially_move_constructible<expected<MovableNonTrivial, MovableNonTrivial>>::value, "");

// Test: The exception specification is equivalent to
// is_nothrow_move_constructible_v<T> && is_nothrow_move_constructible_v<E>.
static_assert(std::is_nothrow_move_constructible<expected<int, int>>::value, "");
static_assert(!std::is_nothrow_move_constructible<expected<MoveMayThrow, int>>::value, "");
static_assert(!std::is_nothrow_move_constructible<expected<int, MoveMayThrow>>::value, "");
static_assert(!std::is_nothrow_move_constructible<expected<MoveMayThrow, MoveMayThrow>>::value, "");
}  // namespace ctor_move

TEST_CONSTEXPR20 bool expected_ctor_move() {
  using namespace ctor_move;
  // move the value non-trivial
  {
    expected<MovableNonTrivial, int> e1(5);
    auto e2 = std::move(e1);
    CHECK(e2.has_value());
    CHECK(e2->i == 5);
    CHECK(e1.has_value());
    CHECK(e1->i == 0);
  }

  // move the error non-trivial
  {
    expected<int, MovableNonTrivial> e1(unexpect, 5);
    auto e2 = std::move(e1);
    CHECK(!e2.has_value());
    CHECK(e2.error().i == 5);
    CHECK(!e1.has_value());
    CHECK(e1.error().i == 0);
  }

  // move the value trivial
  {
    expected<int, int> e1(5);
    auto e2 = std::move(e1);
    CHECK(e2.has_value());
    CHECK(*e2 == 5);
    CHECK(e1.has_value());
  }

  // move the error trivial
  {
    expected<int, int> e1(unexpect, 5);
    auto e2 = std::move(e1);
    CHECK(!e2.has_value());
    CHECK(e2.error() == 5);
    CHECK(!e1.has_value());
  }

  // move TailClobbererNonTrivialMove as value
  {
    expected<TailClobbererNonTrivialMove<0>, bool> e1;
    auto e2 = std::move(e1);
    CHECK(e2.has_value());
    CHECK(e1.has_value());
  }

  // move TailClobbererNonTrivialMove as error
  {
    expected<bool, TailClobbererNonTrivialMove<1>> e1(unexpect);
    auto e2 = std::move(e1);
    CHECK(!e2.has_value());
    CHECK(!e1.has_value());
  }
  return true;
}

static void test_expected_ctor_move(void) {
  expected_ctor_move();
  CONSTEXPR_TEST(expected_ctor_move);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_move_exceptions(void) {
  struct Throwing {
    Throwing() = default;
    Throwing(Throwing &&) {
      throw Except{};
    }
  };

  // throw on moving value
  {
    expected<Throwing, int> e1;
    try {
      auto e2 = std::move(e1);
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }

  // throw on moving error
  {
    expected<int, Throwing> e1(unexpect);
    try {
      auto e2 = std::move(e1);
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

// Shared by the converting constructor tests.
namespace ctor_convert {
struct CtorFromInt {
  CtorFromInt(int);
};

struct NoCtorFromInt {};

template<class T> struct CtorFrom {
  template<class X = T, enable_if_t<!std::is_same<X, int>::value> = 0> explicit CtorFrom(int);
  explicit CtorFrom(T);
  template<class U> explicit CtorFrom(U &&) = delete;
};

template<class T> struct ConvertFrom {
  template<class X = T, enable_if_t<!std::is_same<X, int>::value> = 0> ConvertFrom(int);
  ConvertFrom(T);
  template<class U> ConvertFrom(U &&) = delete;
};
}  // namespace ctor_convert

//  template<class U, class G>
//    constexpr explicit(see below) expected(const expected<U, G>&);
//
// Let:
// - UF be const U&
// - GF be const G&
//
// Constraints:
// - is_constructible_v<T, UF> is true; and
// - is_constructible_v<E, GF> is true; and
// - is_constructible_v<T, expected<U, G>&> is false; and
// - is_constructible_v<T, expected<U, G>> is false; and
// - is_constructible_v<T, const expected<U, G>&> is false; and
// - is_constructible_v<T, const expected<U, G>> is false; and
// - is_convertible_v<expected<U, G>&, T> is false; and
// - is_convertible_v<expected<U, G>&&, T> is false; and
// - is_convertible_v<const expected<U, G>&, T> is false; and
// - is_convertible_v<const expected<U, G>&&, T> is false; and
// - is_constructible_v<unexpected<E>, expected<U, G>&> is false; and
// - is_constructible_v<unexpected<E>, expected<U, G>> is false; and
// - is_constructible_v<unexpected<E>, const expected<U, G>&> is false; and
// - is_constructible_v<unexpected<E>, const expected<U, G>> is false.
//
// Effects: If rhs.has_value(), direct-non-list-initializes val with std::forward<UF>(*rhs). Otherwise, direct-non-list-initializes unex with std::forward<GF>(rhs.error()).
//
// Postconditions: rhs.has_value() is unchanged; rhs.has_value() == this->has_value() is true.
//
// Throws: Any exception thrown by the initialization of val or unex.
//
// Remarks: The expression inside explicit is equivalent to !is_convertible_v<UF, T> || !is_convertible_v<GF, E>.
namespace ctor_convert_copy {
using namespace ctor_convert;

// Test Constraints:
template<class T1, class Err1, class T2, class Err2> using canCstrFromExpected = std::is_constructible<expected<T1, Err1>, const expected<T2, Err2> &>;

static_assert(canCstrFromExpected<CtorFromInt, int, int, int>::value, "");

// !is_constructible_v<T, UF>
static_assert(!canCstrFromExpected<NoCtorFromInt, int, int, int>::value, "");

// !is_constructible_v<E, GF>
static_assert(!canCstrFromExpected<int, NoCtorFromInt, int, int>::value, "");

// is_constructible_v<T, expected<U, G>&>
static_assert(!canCstrFromExpected<CtorFrom<expected<int, int> &>, int, int, int>::value, "");

// is_constructible_v<T, expected<U, G>>
static_assert(!canCstrFromExpected<CtorFrom<expected<int, int> &&>, int, int, int>::value, "");

// is_constructible_v<T, expected<U, G>&>
// note that this is true because it is covered by the other overload
//   template<class U = T> constexpr explicit(see below) expected(U&& v);
// The fact that it is not ambiguous proves that the overload under testing is removed
static_assert(canCstrFromExpected<CtorFrom<expected<int, int> const &>, int, int, int>::value, "");

// is_constructible_v<T, expected<U, G>>
static_assert(!canCstrFromExpected<CtorFrom<expected<int, int> const &&>, int, int, int>::value, "");

// is_convertible_v<expected<U, G>&, T>
static_assert(!canCstrFromExpected<ConvertFrom<expected<int, int> &>, int, int, int>::value, "");

// is_convertible_v<expected<U, G>&&, T>
static_assert(!canCstrFromExpected<ConvertFrom<expected<int, int> &&>, int, int, int>::value, "");

// is_convertible_v<const expected<U, G>&, T>
// note that this is true because it is covered by the other overload
//   template<class U = T> constexpr explicit(see below) expected(U&& v);
// The fact that it is not ambiguous proves that the overload under testing is removed
static_assert(canCstrFromExpected<ConvertFrom<expected<int, int> const &>, int, int, int>::value, "");

// is_convertible_v<const expected<U, G>&&, T>
static_assert(!canCstrFromExpected<ConvertFrom<expected<int, int> const &&>, int, int, int>::value, "");

// Note for below 4 tests, because their E is constructible from cvref of expected<int, int>,
// unexpected<E> will be constructible from cvref of expected<int, int>
// is_constructible_v<unexpected<E>, expected<U, G>&>
static_assert(!canCstrFromExpected<int, CtorFrom<expected<int, int> &>, int, int>::value, "");

// is_constructible_v<unexpected<E>, expected<U, G>>
static_assert(!canCstrFromExpected<int, CtorFrom<expected<int, int> &&>, int, int>::value, "");

// is_constructible_v<unexpected<E>, const expected<U, G>&> is false
static_assert(!canCstrFromExpected<int, CtorFrom<expected<int, int> const &>, int, int>::value, "");

// is_constructible_v<unexpected<E>, const expected<U, G>>
static_assert(!canCstrFromExpected<int, CtorFrom<expected<int, int> const &&>, int, int>::value, "");

// test explicit
static_assert(std::is_convertible<const expected<int, int> &, expected<short, long>>::value, "");

// !is_convertible_v<UF, T>
static_assert(std::is_constructible<expected<CtorFrom<int>, int>, const expected<int, int> &>::value, "");
static_assert(!std::is_convertible<const expected<int, int> &, expected<CtorFrom<int>, int>>::value, "");

// !is_convertible_v<GF, E>.
static_assert(std::is_constructible<expected<int, CtorFrom<int>>, const expected<int, int> &>::value, "");
static_assert(!std::is_convertible<const expected<int, int> &, expected<int, CtorFrom<int>>>::value, "");

struct Data {
  int i;
  TEST_CONSTEXPR20 Data(int ii) : i(ii) {}
};
}  // namespace ctor_convert_copy

TEST_CONSTEXPR20 bool expected_ctor_convert_copy() {
  using namespace ctor_convert_copy;
  // convert the value
  {
    const expected<int, int> e1(5);
    expected<Data, int> e2 = e1;
    CHECK(e2.has_value());
    CHECK(e2->i == 5);
    CHECK(e1.has_value());
    CHECK(*e1 == 5);
  }

  // convert the error
  {
    const expected<int, int> e1(unexpect, 5);
    expected<int, Data> e2 = e1;
    CHECK(!e2.has_value());
    CHECK(e2.error().i == 5);
    CHECK(!e1.has_value());
    CHECK(e1.error() == 5);
  }

  // convert TailClobberer
  {
    const expected<TailClobbererNonTrivialMove<0>, char> e1;
    expected<TailClobberer<0>, char> e2 = e1;
    CHECK(e2.has_value());
    CHECK(e1.has_value());
  }
  return true;
}

static void test_expected_ctor_convert_copy(void) {
  expected_ctor_convert_copy();
  CONSTEXPR_TEST(expected_ctor_convert_copy);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_convert_copy_exceptions(void) {
  struct ThrowingInt {
    ThrowingInt(int) {
      throw Except{};
    }
  };

  // throw on converting value
  {
    const expected<int, int> e1;
    try {
      expected<ThrowingInt, int> e2 = e1;
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }

  // throw on converting error
  {
    const expected<int, int> e1(unexpect);
    try {
      expected<int, ThrowingInt> e2 = e1;
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

//  template<class U, class G>
//    constexpr explicit(see below) expected(expected<U, G>&&);
//
// Let:
// - UF be const U
// - GF be const G
//
// Constraints: as for the copy version above.
//
// Effects: If rhs.has_value(), direct-non-list-initializes val with std::forward<UF>(*rhs). Otherwise, direct-non-list-initializes unex with std::forward<GF>(rhs.error()).
//
// Postconditions: rhs.has_value() is unchanged; rhs.has_value() == this->has_value() is true.
//
// Throws: Any exception thrown by the initialization of val or unex.
//
// Remarks: The expression inside explicit is equivalent to !is_convertible_v<UF, T> || !is_convertible_v<GF, E>.
namespace ctor_convert_move {
using namespace ctor_convert;

// Test Constraints:
template<class T1, class Err1, class T2, class Err2> using canCstrFromExpected = std::is_constructible<expected<T1, Err1>, expected<T2, Err2> &&>;

static_assert(canCstrFromExpected<CtorFromInt, int, int, int>::value, "");

// !is_constructible_v<T, UF>
static_assert(!canCstrFromExpected<NoCtorFromInt, int, int, int>::value, "");

// !is_constructible_v<E, GF>
static_assert(!canCstrFromExpected<int, NoCtorFromInt, int, int>::value, "");

// is_constructible_v<T, expected<U, G>&>
static_assert(!canCstrFromExpected<CtorFrom<expected<int, int> &>, int, int, int>::value, "");

// is_constructible_v<T, expected<U, G>>
// note that this is true because it is covered by the other overload
//   template<class U = T> constexpr explicit(see below) expected(U&& v);
// The fact that it is not ambiguous proves that the overload under testing is removed
static_assert(canCstrFromExpected<CtorFrom<expected<int, int> &&>, int, int, int>::value, "");

// is_constructible_v<T, expected<U, G>&>
static_assert(!canCstrFromExpected<CtorFrom<expected<int, int> const &>, int, int, int>::value, "");

// is_constructible_v<T, expected<U, G>>
static_assert(!canCstrFromExpected<CtorFrom<expected<int, int> const &&>, int, int, int>::value, "");

// is_convertible_v<expected<U, G>&, T>
static_assert(!canCstrFromExpected<ConvertFrom<expected<int, int> &>, int, int, int>::value, "");

// is_convertible_v<expected<U, G>&&, T>
// note that this is true because it is covered by the other overload
//   template<class U = T> constexpr explicit(see below) expected(U&& v);
// The fact that it is not ambiguous proves that the overload under testing is removed
static_assert(canCstrFromExpected<ConvertFrom<expected<int, int> &&>, int, int, int>::value, "");

// is_convertible_v<const expected<U, G>&, T>
static_assert(!canCstrFromExpected<ConvertFrom<expected<int, int> const &>, int, int, int>::value, "");

// is_convertible_v<const expected<U, G>&&, T>
static_assert(!canCstrFromExpected<ConvertFrom<expected<int, int> const &&>, int, int, int>::value, "");

// is_constructible_v<unexpected<E>, expected<U, G>&>
static_assert(!canCstrFromExpected<int, CtorFrom<expected<int, int> &>, int, int>::value, "");

// is_constructible_v<unexpected<E>, expected<U, G>>
static_assert(!canCstrFromExpected<int, CtorFrom<expected<int, int> &&>, int, int>::value, "");

// is_constructible_v<unexpected<E>, const expected<U, G>&> is false
static_assert(!canCstrFromExpected<int, CtorFrom<expected<int, int> const &>, int, int>::value, "");

// is_constructible_v<unexpected<E>, const expected<U, G>>
static_assert(!canCstrFromExpected<int, CtorFrom<expected<int, int> const &&>, int, int>::value, "");

// test explicit
static_assert(std::is_convertible<expected<int, int> &&, expected<short, long>>::value, "");

// !is_convertible_v<UF, T>
static_assert(std::is_constructible<expected<CtorFrom<int>, int>, expected<int, int> &&>::value, "");
static_assert(!std::is_convertible<expected<int, int> &&, expected<CtorFrom<int>, int>>::value, "");

// !is_convertible_v<GF, E>.
static_assert(std::is_constructible<expected<int, CtorFrom<int>>, expected<int, int> &&>::value, "");
static_assert(!std::is_convertible<expected<int, int> &&, expected<int, CtorFrom<int>>>::value, "");

struct Data {
  MoveOnly data;
  TEST_CONSTEXPR20 Data(MoveOnly &&m) : data(std::move(m)) {}
};
}  // namespace ctor_convert_move

TEST_CONSTEXPR20 bool expected_ctor_convert_move() {
  using namespace ctor_convert_move;
  // convert the value
  {
    expected<MoveOnly, int> e1(5);
    expected<Data, int> e2 = std::move(e1);
    CHECK(e2.has_value());
    CHECK(e2->data.get() == 5);
    CHECK(e1.has_value());
    CHECK(e1->get() == 0);
  }

  // convert the error
  {
    expected<int, MoveOnly> e1(unexpect, 5);
    expected<int, Data> e2 = std::move(e1);
    CHECK(!e2.has_value());
    CHECK(e2.error().data.get() == 5);
    CHECK(!e1.has_value());
    CHECK(e1.error().get() == 0);
  }

  // convert TailClobberer
  {
    expected<TailClobbererNonTrivialMove<0>, char> e1;
    expected<TailClobberer<0>, char> e2 = std::move(e1);
    CHECK(e2.has_value());
    CHECK(e1.has_value());
  }
  return true;
}

static void test_expected_ctor_convert_move(void) {
  expected_ctor_convert_move();
  CONSTEXPR_TEST(expected_ctor_convert_move);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_convert_move_exceptions(void) {
  struct ThrowingInt {
    ThrowingInt(int) {
      throw Except{};
    }
  };

  // throw on converting value
  {
    expected<int, int> e1;
    try {
      expected<ThrowingInt, int> e2 = std::move(e1);
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }

  // throw on converting error
  {
    expected<int, int> e1(unexpect);
    try {
      expected<int, ThrowingInt> e2 = std::move(e1);
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

// Shared by the in_place, unexpect and value constructor tests.
namespace ctor_value {
struct CopyOnly {
  int i;
  TEST_CONSTEXPR20 CopyOnly(int ii) : i(ii) {}
  CopyOnly(const CopyOnly &) = default;
  CopyOnly(CopyOnly &&) = delete;
  TEST_CONSTEXPR20 friend bool operator==(const CopyOnly &mi, int ii) {
    return mi.i == ii;
  }
};

template<class... Ts> struct Data {
  std::vector<int> vec_;
  std::tuple<Ts...> tuple_;

  template<class... Us, enable_if_t<std::is_constructible<std::tuple<Ts...>, Us &&...>::value> = 0>
  TEST_CONSTEXPR20 Data(std::initializer_list<int> il, Us &&...us) : vec_(il), tuple_(std::forward<Us>(us)...) {}
};
}  // namespace ctor_value

// template<class... Args>
//   constexpr explicit expected(in_place_t, Args&&... args);
//
// Constraints: is_constructible_v<T, Args...> is true.
//
// Effects: Direct-non-list-initializes val with std::forward<Args>(args)....
//
// Postconditions: has_value() is true.
//
// Throws: Any exception thrown by the initialization of val.
namespace ctor_inplace {
using namespace ctor_value;

// Test Constraints:
static_assert(std::is_constructible<expected<int, int>, in_place_t>::value, "");
static_assert(std::is_constructible<expected<int, int>, in_place_t, int>::value, "");

// !is_constructible_v<T, Args...>
struct foo {};
static_assert(!std::is_constructible<expected<foo, int>, in_place_t, int>::value, "");

// test explicit
static_assert(ImplicitlyConstructible<int, int>::value, "");
static_assert(!ImplicitlyConstructible<expected<int, int>, in_place_t>::value, "");
static_assert(!ImplicitlyConstructible<expected<int, int>, in_place_t, int>::value, "");

template<class T, class E = int> TEST_CONSTEXPR20 void testInt() {
  expected<T, E> e(in_place, 5);
  CHECK(e.has_value());
  CHECK(*e == 5);
}

template<class T, class E = int> TEST_CONSTEXPR20 void testLValue() {
  T t(5);
  expected<T, E> e(in_place, t);
  CHECK(e.has_value());
  CHECK(*e == 5);
}

template<class T, class E = int> TEST_CONSTEXPR20 void testRValue() {
  expected<T, E> e(in_place, T(5));
  CHECK(e.has_value());
  CHECK(*e == 5);
}
}  // namespace ctor_inplace

TEST_CONSTEXPR20 bool expected_ctor_inplace() {
  using namespace ctor_inplace;
  testInt<int>();
  testInt<CopyOnly>();
  testInt<MoveOnly>();
  testInt<TailClobberer<0>, bool>();
  testLValue<int>();
  testLValue<CopyOnly>();
  testLValue<TailClobberer<0>, bool>();
  testRValue<int>();
  testRValue<MoveOnly>();
  testRValue<TailClobberer<0>, bool>();

  // no arg
  {
    expected<int, int> e(in_place);
    CHECK(e.has_value());
    CHECK(*e == 0);
  }

  // one arg
  {
    expected<int, int> e(in_place, 5);
    CHECK(e.has_value());
    CHECK(*e == 5);
  }

  // multi args
  {
    expected<std::tuple<int, short, MoveOnly>, int> e(in_place, 1, short{2}, MoveOnly(3));
    CHECK(e.has_value());
    CHECK((*e == std::tuple<int, short, MoveOnly>(1, short{2}, MoveOnly(3))));
  }
  return true;
}

static void test_expected_ctor_inplace(void) {
  expected_ctor_inplace();
  CONSTEXPR_TEST(expected_ctor_inplace);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_inplace_exceptions(void) {
  struct Throwing {
    Throwing(int) {
      throw Except{};
    };
  };

  try {
    expected<Throwing, int> u(in_place, 5);
    TEST_FAIL();
  } catch (Except) {}
}
#endif

// template<class U, class... Args>
//   constexpr explicit expected(in_place_t, initializer_list<U> il, Args&&... args);
//
// Constraints: is_constructible_v<T, initializer_list<U>&, Args...> is true.
//
// Effects: Direct-non-list-initializes val with il, std::forward<Args>(args)....
//
// Postconditions: has_value() is true.
//
// Throws: Any exception thrown by the initialization of val.
namespace ctor_inplace_init_list {
using namespace ctor_value;

// Test Constraints:
static_assert(std::is_constructible<expected<std::vector<int>, int>, in_place_t, std::initializer_list<int>>::value, "");

// !is_constructible_v<T, initializer_list<U>&, Args...>
static_assert(!std::is_constructible<expected<int, int>, in_place_t, std::initializer_list<int>>::value, "");

// test explicit
static_assert(!ImplicitlyConstructible<expected<std::vector<int>, int>, in_place_t, std::initializer_list<int>>::value, "");
}  // namespace ctor_inplace_init_list

TEST_CONSTEXPR20 bool expected_ctor_inplace_init_list() {
  using namespace ctor_inplace_init_list;
  // no arg
  {
    expected<Data<>, int> e(in_place, {1, 2, 3});
    CHECK(e.has_value());
    auto expectedList = {1, 2, 3};
    CHECK(range_equal(e->vec_, expectedList));
  }

  // one arg
  {
    expected<Data<MoveOnly>, int> e(in_place, {4, 5, 6}, MoveOnly(5));
    CHECK(e.has_value());
    auto expectedList = {4, 5, 6};
    CHECK((range_equal(e->vec_, expectedList)));
    CHECK(std::get<0>(e->tuple_) == 5);
  }

  // multi args
  {
    int i = 5;
    int j = 6;
    MoveOnly m(7);
    expected<Data<int &, int &&, MoveOnly>, int> e(in_place, {1, 2}, i, std::move(j), std::move(m));
    CHECK(e.has_value());
    auto expectedList = {1, 2};
    CHECK((range_equal(e->vec_, expectedList)));
    CHECK(&std::get<0>(e->tuple_) == &i);
    CHECK(&std::get<1>(e->tuple_) == &j);
    CHECK(std::get<2>(e->tuple_) == 7);
    CHECK(m.get() == 0);
  }

  // TailClobberer
  {
    expected<TailClobberer<0>, bool> e(in_place, {1, 2, 3});
    CHECK(e.has_value());
  }
  return true;
}

static void test_expected_ctor_inplace_init_list(void) {
  expected_ctor_inplace_init_list();
  CONSTEXPR_TEST(expected_ctor_inplace_init_list);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_inplace_init_list_exceptions(void) {
  struct Throwing {
    Throwing(std::initializer_list<int>, int) {
      throw Except{};
    };
  };

  try {
    expected<Throwing, int> u(in_place, {1, 2}, 5);
    TEST_FAIL();
  } catch (Except) {}
}
#endif

// template<class U = T>
//   constexpr explicit(!is_convertible_v<U, T>) expected(U&& v);
//
// Constraints:
// - is_same_v<remove_cvref_t<U>, in_place_t> is false; and
// - is_same_v<expected, remove_cvref_t<U>> is false; and
// - is_same_v<remove_cvref_t<U>, unexpect_t> is false; and
// - remove_cvref_t<U> is not a specialization of unexpected; and
// - is_constructible_v<T, U> is true.
//
// Effects: Direct-non-list-initializes val with std::forward<U>(v).
//
// Postconditions: has_value() is true.
//
// Throws: Any exception thrown by the initialization of val.
namespace ctor_u {
using namespace ctor_value;

// Test Constraints:
static_assert(std::is_constructible<expected<int, int>, int>::value, "");

// is_same_v<remove_cvref_t<U>, in_place_t>
struct FromJustInplace {
  FromJustInplace(in_place_t);
};
static_assert(!std::is_constructible<expected<FromJustInplace, int>, in_place_t>::value, "");
static_assert(!std::is_constructible<expected<FromJustInplace, int>, in_place_t const &>::value, "");

// is_same_v<expected, remove_cvref_t<U>>
// Note that result is true because it is covered by the constructors that take expected
static_assert(std::is_constructible<expected<int, int>, expected<int, int> &>::value, "");

struct T {
  template<class X> TEST_CONSTEXPR20 explicit T(X) {}
};
struct E {
  TEST_CONSTEXPR20 E(int) {}
};

// is_same_v<remove_cvref_t<U>, unexpect_t> is false;
static_assert(!std::is_constructible<expected<T, E>, unexpect_t>::value, "");

// remove_cvref_t<U> is a specialization of unexpected
// Note that result is true because it is covered by the constructors that take unexpected
static_assert(std::is_constructible<expected<int, int>, unexpected<int> &>::value, "");

// !is_constructible_v<T, U>
struct foo {};
static_assert(!std::is_constructible<expected<int, int>, foo>::value, "");

// test explicit(!is_convertible_v<U, T>)
struct NotConvertible {
  explicit NotConvertible(int);
};
static_assert(std::is_convertible<int, expected<int, int>>::value, "");
static_assert(!std::is_convertible<int, expected<NotConvertible, int>>::value, "");

struct MoveOnly2 {
  int j;
  bool used_move1 = false;
  bool used_move2 = false;

  TEST_CONSTEXPR20 explicit MoveOnly2(int jj) : j(jj) {}
  MoveOnly2(const MoveOnly2 &) = delete;
  TEST_CONSTEXPR20 MoveOnly2(MoveOnly2 &&m) : j(m.j), used_move1(true) {}
  TEST_CONSTEXPR20 MoveOnly2(const MoveOnly2 &&m) : j(m.j), used_move2(true) {}
};

struct BaseError {};
struct DerivedError : BaseError {};

template<class T, class E = int> TEST_CONSTEXPR20 void testInt() {
  expected<T, E> e(5);
  CHECK(e.has_value());
  CHECK(*e == 5);
}

template<class T, class E = int> TEST_CONSTEXPR20 void testLValue() {
  T t(5);
  expected<T, E> e(t);
  CHECK(e.has_value());
  CHECK(*e == 5);
}

template<class T, class E = int> TEST_CONSTEXPR20 void testRValue() {
  expected<T, E> e(T(5));
  CHECK(e.has_value());
  CHECK(*e == 5);
}

struct Bar {
  int i;
  int j;
  TEST_CONSTEXPR20 Bar(int ii, int jj) : i(ii), j(jj) {}
};
}  // namespace ctor_u

TEST_CONSTEXPR20 bool expected_ctor_u() {
  using namespace ctor_u;
  testInt<int>();
  testInt<CopyOnly>();
  testInt<MoveOnly>();
  testInt<TailClobberer<0>, bool>();
  testLValue<int>();
  testLValue<CopyOnly>();
  testLValue<TailClobberer<0>, bool>();
  testRValue<int>();
  testRValue<MoveOnly>();
  testRValue<TailClobberer<0>, bool>();

  // Test default template argument.
  // Without it, the template parameter cannot be deduced from an initializer list
  {
    expected<Bar, int> e({5, 6});
    CHECK(e->i == 5);
    CHECK(e->j == 6);
  }

  // https://cplusplus.github.io/LWG/issue3836

  // Test &
  {
    expected<bool, DerivedError> e1(false);
    expected<bool, BaseError> e2(e1);
    CHECK(e2.has_value());
    CHECK(!*e2);  // yes, e2 holds "false" since LWG3836
  }

  // Test &&
  {
    expected<bool, DerivedError> e1(false);
    expected<bool, BaseError> e2(std::move(e1));
    CHECK(e2.has_value());
    CHECK(!*e2);  // yes, e2 holds "false" since LWG3836
  }

  // Test const&
  {
    const expected<bool, DerivedError> e1(false);
    expected<bool, BaseError> e2(e1);
    CHECK(e2.has_value());
    CHECK(!*e2);  // yes, e2 holds "false" since LWG3836
  }

  // Test const&&
  {
    const expected<bool, DerivedError> e1(false);
    expected<bool, BaseError> e2(std::move(e1));
    CHECK(e2.has_value());
    CHECK(!*e2);  // yes, e2 holds "false" since LWG3836
  }

  // Check move constructor selection
  {
    MoveOnly2 t{1};
    expected<MoveOnly2, BaseError> e1(std::move(t));
    CHECK(e1.has_value());
    CHECK(e1->used_move1 == true);
    CHECK(e1->j == 1);
  }
  {
    const MoveOnly2 t2{2};
    expected<MoveOnly2, BaseError> e1(std::move(t2));
    CHECK(e1.has_value());
    CHECK(e1->used_move2 == true);
    CHECK(e1->j == 2);
  }
  return true;
}

static void test_expected_ctor_u(void) {
  expected_ctor_u();
  CONSTEXPR_TEST(expected_ctor_u);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_u_exceptions(void) {
  struct Throwing {
    Throwing(int) {
      throw Except{};
    };
  };

  try {
    expected<Throwing, int> u(5);
    TEST_FAIL();
  } catch (Except) {}
}
#endif

// template<class... Args>
//   constexpr explicit expected(unexpect_t, Args&&... args);
//
// Constraints: is_constructible_v<E, Args...> is true.
//
// Effects: Direct-non-list-initializes unex with std::forward<Args>(args)....
//
// Postconditions: has_value() is false.
//
// Throws: Any exception thrown by the initialization of unex.
namespace ctor_unexpect {
using namespace ctor_value;

// Test Constraints:
static_assert(std::is_constructible<expected<int, int>, unexpect_t>::value, "");
static_assert(std::is_constructible<expected<int, int>, unexpect_t, int>::value, "");

// !is_constructible_v<T, Args...>
struct foo {};
static_assert(!std::is_constructible<expected<int, foo>, unexpect_t, int>::value, "");

// test explicit
static_assert(!ImplicitlyConstructible<expected<int, int>, unexpect_t>::value, "");
static_assert(!ImplicitlyConstructible<expected<int, int>, unexpect_t, int>::value, "");

template<class T, class V = int> TEST_CONSTEXPR20 void testInt() {
  expected<V, T> e(unexpect, 5);
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
}

template<class T, class V = int> TEST_CONSTEXPR20 void testLValue() {
  T t(5);
  expected<V, T> e(unexpect, t);
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
}

template<class T, class V = int> TEST_CONSTEXPR20 void testRValue() {
  expected<V, T> e(unexpect, T(5));
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
}
}  // namespace ctor_unexpect

TEST_CONSTEXPR20 bool expected_ctor_unexpect() {
  using namespace ctor_unexpect;
  testInt<int>();
  testInt<CopyOnly>();
  testInt<MoveOnly>();
  testInt<TailClobberer<1>, bool>();
  testLValue<int>();
  testLValue<CopyOnly>();
  testLValue<TailClobberer<1>, bool>();
  testRValue<int>();
  testRValue<MoveOnly>();
  testRValue<TailClobberer<1>, bool>();

  // no arg
  {
    expected<int, int> e(unexpect);
    CHECK(!e.has_value());
    CHECK(e.error() == 0);
  }

  // one arg
  {
    expected<int, int> e(unexpect, 5);
    CHECK(!e.has_value());
    CHECK(e.error() == 5);
  }

  // multi args
  {
    expected<int, std::tuple<int, short, MoveOnly>> e(unexpect, 1, short{2}, MoveOnly(3));
    CHECK(!e.has_value());
    CHECK((e.error() == std::tuple<int, short, MoveOnly>(1, short{2}, MoveOnly(3))));
  }
  return true;
}

static void test_expected_ctor_unexpect(void) {
  expected_ctor_unexpect();
  CONSTEXPR_TEST(expected_ctor_unexpect);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_unexpect_exceptions(void) {
  struct Throwing {
    Throwing(int) {
      throw Except{};
    };
  };

  try {
    expected<int, Throwing> u(unexpect, 5);
    TEST_FAIL();
  } catch (Except) {}
}
#endif

// template<class U, class... Args>
//   constexpr explicit expected(unexpect_t, initializer_list<U> il, Args&&... args);
//
// Constraints: is_constructible_v<E, initializer_list<U>&, Args...> is true.
//
// Effects: Direct-non-list-initializes unex with il, std::forward<Args>(args)....
//
// Postconditions: has_value() is false.
//
// Throws: Any exception thrown by the initialization of unex.
namespace ctor_unexpect_init_list {
using namespace ctor_value;

// Test Constraints:
static_assert(std::is_constructible<expected<int, std::vector<int>>, unexpect_t, std::initializer_list<int>>::value, "");

// !is_constructible_v<T, initializer_list<U>&, Args...>
static_assert(!std::is_constructible<expected<int, int>, unexpect_t, std::initializer_list<int>>::value, "");

// test explicit
static_assert(!ImplicitlyConstructible<expected<int, std::vector<int>>, unexpect_t, std::initializer_list<int>>::value, "");
}  // namespace ctor_unexpect_init_list

TEST_CONSTEXPR20 bool expected_ctor_unexpect_init_list() {
  using namespace ctor_unexpect_init_list;
  // no arg
  {
    expected<int, Data<>> e(unexpect, {1, 2, 3});
    CHECK(!e.has_value());
    auto expectedList = {1, 2, 3};
    CHECK(range_equal(e.error().vec_, expectedList));
  }

  // one arg
  {
    expected<int, Data<MoveOnly>> e(unexpect, {4, 5, 6}, MoveOnly(5));
    CHECK(!e.has_value());
    auto expectedList = {4, 5, 6};
    CHECK((range_equal(e.error().vec_, expectedList)));
    CHECK(std::get<0>(e.error().tuple_) == 5);
  }

  // multi args
  {
    int i = 5;
    int j = 6;
    MoveOnly m(7);
    expected<int, Data<int &, int &&, MoveOnly>> e(unexpect, {1, 2}, i, std::move(j), std::move(m));
    CHECK(!e.has_value());
    auto expectedList = {1, 2};
    CHECK((range_equal(e.error().vec_, expectedList)));
    CHECK(&std::get<0>(e.error().tuple_) == &i);
    CHECK(&std::get<1>(e.error().tuple_) == &j);
    CHECK(std::get<2>(e.error().tuple_) == 7);
    CHECK(m.get() == 0);
  }

  // TailClobberer
  {
    expected<bool, TailClobberer<1>> e(unexpect, {1, 2, 3});
    CHECK(!e.has_value());
  }
  return true;
}

static void test_expected_ctor_unexpect_init_list(void) {
  expected_ctor_unexpect_init_list();
  CONSTEXPR_TEST(expected_ctor_unexpect_init_list);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_unexpect_init_list_exceptions(void) {
  struct Throwing {
    Throwing(std::initializer_list<int>, int) {
      throw Except{};
    };
  };

  try {
    expected<int, Throwing> u(unexpect, {1, 2}, 5);
    TEST_FAIL();
  } catch (Except) {}
}
#endif

// Shared by the unexpected constructor tests.
namespace ctor_unexpected {
struct foo {};

struct NotConvertible {
  explicit NotConvertible(int);
};

struct MyInt {
  int i;
  TEST_CONSTEXPR20 MyInt(int ii) : i(ii) {}
  TEST_CONSTEXPR20 friend bool operator==(const MyInt &x, const MyInt &y) {
    return x.i == y.i;
  }
};
}  // namespace ctor_unexpected

// template<class G>
//   constexpr explicit(!is_convertible_v<const G&, E>) expected(const unexpected<G>& e);
//
// Let GF be const G&
//
// Constraints: is_constructible_v<E, GF> is true.
//
// Effects: Direct-non-list-initializes unex with std::forward<GF>(e.error()).
//
// Postconditions: has_value() is false.
//
// Throws: Any exception thrown by the initialization of unex.
namespace ctor_unexpected_copy {
using namespace ctor_unexpected;

// Test Constraints
static_assert(std::is_constructible<expected<int, int>, const unexpected<int> &>::value, "");

// !is_constructible_v<E, GF>
static_assert(!std::is_constructible<expected<int, int>, const unexpected<foo> &>::value, "");
static_assert(!std::is_constructible<expected<int, MoveOnly>, const unexpected<MoveOnly> &>::value, "");

// explicit(!is_convertible_v<const G&, E>)
static_assert(std::is_convertible<const unexpected<int> &, expected<int, int>>::value, "");
static_assert(!std::is_convertible<const unexpected<int> &, expected<int, NotConvertible>>::value, "");

template<class T, class V = int> TEST_CONSTEXPR20 void testUnexpected() {
  const unexpected<int> u(5);
  expected<V, T> e(u);
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
}
}  // namespace ctor_unexpected_copy

TEST_CONSTEXPR20 bool expected_ctor_unexpected_copy() {
  using namespace ctor_unexpected_copy;
  testUnexpected<int>();
  testUnexpected<MyInt>();
  testUnexpected<TailClobberer<1>, bool>();
  return true;
}

static void test_expected_ctor_unexpected_copy(void) {
  expected_ctor_unexpected_copy();
  CONSTEXPR_TEST(expected_ctor_unexpected_copy);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_unexpected_copy_exceptions(void) {
  struct Throwing {
    Throwing(int) {
      throw Except{};
    }
  };

  {
    const unexpected<int> u(5);
    try {
      expected<int, Throwing> e(u);
      (void)e;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

// template<class G>
//   constexpr explicit(!is_convertible_v<G, E>) expected(unexpected<G>&& e);
//
// Let GF be G
//
// Constraints: is_constructible_v<E, GF> is true.
//
// Effects: Direct-non-list-initializes unex with std::forward<GF>(e.error()).
//
// Postconditions: has_value() is false.
//
// Throws: Any exception thrown by the initialization of unex.
namespace ctor_unexpected_move {
using namespace ctor_unexpected;

// Test Constraints
static_assert(std::is_constructible<expected<int, int>, unexpected<int>>::value, "");
static_assert(std::is_constructible<expected<int, MoveOnly>, unexpected<MoveOnly>>::value, "");

// !is_constructible_v<E, GF>
static_assert(!std::is_constructible<expected<int, int>, unexpected<foo>>::value, "");

// explicit(!is_convertible_v<G, E>)
static_assert(std::is_convertible<unexpected<int> &&, expected<int, int>>::value, "");
static_assert(!std::is_convertible<unexpected<int> &&, expected<int, NotConvertible>>::value, "");

template<class Err, class V = int> TEST_CONSTEXPR20 void testInt() {
  unexpected<int> u(5);
  expected<V, Err> e(std::move(u));
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
}

TEST_CONSTEXPR20 void testMoveOnly() {
  unexpected<MoveOnly> u(MoveOnly(5));
  expected<int, MoveOnly> e(std::move(u));
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
  CHECK(u.error() == 0);
}
}  // namespace ctor_unexpected_move

TEST_CONSTEXPR20 bool expected_ctor_unexpected_move() {
  using namespace ctor_unexpected_move;
  testInt<int>();
  testInt<MyInt>();
  testInt<MoveOnly>();
  testInt<TailClobberer<1>, bool>();
  testMoveOnly();
  return true;
}

static void test_expected_ctor_unexpected_move(void) {
  expected_ctor_unexpected_move();
  CONSTEXPR_TEST(expected_ctor_unexpected_move);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_ctor_unexpected_move_exceptions(void) {
  struct Throwing {
    Throwing(int) {
      throw Except{};
    }
  };

  {
    unexpected<int> u(5);
    try {
      expected<int, Throwing> e(std::move(u));
      (void)e;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

}  // namespace

void run_expected_ctor_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_expected_ctor_default);
  RUN_TEST(test_expected_ctor_copy);
  RUN_TEST(test_expected_ctor_move);
  RUN_TEST(test_expected_ctor_convert_copy);
  RUN_TEST(test_expected_ctor_convert_move);
  RUN_TEST(test_expected_ctor_inplace);
  RUN_TEST(test_expected_ctor_inplace_init_list);
  RUN_TEST(test_expected_ctor_u);
  RUN_TEST(test_expected_ctor_unexpect);
  RUN_TEST(test_expected_ctor_unexpect_init_list);
  RUN_TEST(test_expected_ctor_unexpected_copy);
  RUN_TEST(test_expected_ctor_unexpected_move);
#ifndef TEST_HAS_NO_EXCEPTIONS
  RUN_TEST(test_expected_ctor_default_exceptions);
  RUN_TEST(test_expected_ctor_copy_exceptions);
  RUN_TEST(test_expected_ctor_move_exceptions);
  RUN_TEST(test_expected_ctor_convert_copy_exceptions);
  RUN_TEST(test_expected_ctor_convert_move_exceptions);
  RUN_TEST(test_expected_ctor_inplace_exceptions);
  RUN_TEST(test_expected_ctor_inplace_init_list_exceptions);
  RUN_TEST(test_expected_ctor_u_exceptions);
  RUN_TEST(test_expected_ctor_unexpect_exceptions);
  RUN_TEST(test_expected_ctor_unexpect_init_list_exceptions);
  RUN_TEST(test_expected_ctor_unexpected_copy_exceptions);
  RUN_TEST(test_expected_ctor_unexpected_move_exceptions);
#endif
}
