//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/utilities/expected/expected.void.

#include "types.h"

#include <tuple>
#include <vector>

using ntd::detail::enable_if_t;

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

struct CopyOnly {
  int i;
  TEST_CONSTEXPR20 CopyOnly(int ii) : i(ii) {}
  CopyOnly(const CopyOnly &) = default;
  CopyOnly(CopyOnly &&) = delete;
  TEST_CONSTEXPR20 friend bool operator==(const CopyOnly &mi, int ii) {
    return mi.i == ii;
  }
};

struct MyInt {
  int i;
  TEST_CONSTEXPR20 MyInt(int ii) : i(ii) {}
  TEST_CONSTEXPR20 friend bool operator==(const MyInt &x, const MyInt &y) {
    return x.i == y.i;
  }
};

struct NotConvertible {
  explicit NotConvertible(int);
};

struct foo {};

template<class T> struct CtorFrom {
  template<class X = T, enable_if_t<!std::is_same<X, int>::value> = 0> explicit CtorFrom(int);
  explicit CtorFrom(T);
  template<class U> explicit CtorFrom(U &&) = delete;
};

struct CtorFromInt {
  CtorFromInt(int);
};

struct NoCtorFromInt {};

// constexpr expected() noexcept;
namespace ctor_default {
struct NoDefaultCtor {
  NoDefaultCtor() = delete;
};

static_assert(std::is_nothrow_default_constructible<expected<void, int>>::value, "");
static_assert(std::is_nothrow_default_constructible<expected<void, NoDefaultCtor>>::value, "");
}  // namespace ctor_default

TEST_CONSTEXPR20 bool void_ctor_default() {
  using namespace ctor_default;
  // default constructible
  {
    expected<void, int> e;
    CHECK(e.has_value());
  }

  // non-default constructible
  {
    expected<void, NoDefaultCtor> e;
    CHECK(e.has_value());
  }
  return true;
}

static void test_void_ctor_default(void) {
  void_ctor_default();
  CONSTEXPR_TEST(void_ctor_default);
}

// constexpr expected(const expected& rhs);
//
// Effects: If rhs.has_value() is false, direct-non-list-initializes unex with rhs.error().
//
// Postconditions: rhs.has_value() == this->has_value().
//
// Throws: Any exception thrown by the initialization of unex.
//
// Remarks:
// - This constructor is defined as deleted unless is_copy_constructible_v<E> is true.
// - This constructor is trivial if is_trivially_copy_constructible_v<E> is true.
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

// Test: This constructor is defined as deleted unless is_copy_constructible_v<E> is true.
static_assert(std::is_copy_constructible<expected<void, int>>::value, "");
static_assert(std::is_copy_constructible<expected<void, CopyableNonTrivial>>::value, "");
static_assert(!std::is_copy_constructible<expected<void, NonCopyable>>::value, "");

// Test: This constructor is trivial if is_trivially_copy_constructible_v<E> is true.
static_assert(std::is_trivially_copy_constructible<expected<void, int>>::value, "");
static_assert(!std::is_trivially_copy_constructible<expected<void, CopyableNonTrivial>>::value, "");
}  // namespace ctor_copy

TEST_CONSTEXPR20 bool void_ctor_copy() {
  using namespace ctor_copy;
  // copy the error non-trivial
  {
    const expected<void, CopyableNonTrivial> e1(unexpect, 5);
    auto e2 = e1;
    CHECK(!e2.has_value());
    CHECK(e2.error().i == 5);
  }

  // copy the error trivial
  {
    const expected<void, int> e1(unexpect, 5);
    auto e2 = e1;
    CHECK(!e2.has_value());
    CHECK(e2.error() == 5);
  }

  // copy TailClobberer as error
  {
    const expected<void, TailClobberer<1>> e1(unexpect);
    auto e2 = e1;
    CHECK(!e2.has_value());
  }
  return true;
}

static void test_void_ctor_copy(void) {
  void_ctor_copy();
  CONSTEXPR_TEST(void_ctor_copy);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_ctor_copy_exceptions(void) {
  struct Throwing {
    Throwing() = default;
    Throwing(const Throwing &) {
      throw Except{};
    }
  };

  // throw on copying error
  {
    const expected<void, Throwing> e1(unexpect);
    try {
      auto e2 = e1;
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

// constexpr expected(expected&& rhs) noexcept(is_nothrow_move_constructible_v<E>);
//
// Constraints: is_move_constructible_v<E> is true.
//
// Effects: If rhs.has_value() is false, direct-non-list-initializes unex with std::move(rhs.error()).
//
// Postconditions: rhs.has_value() is unchanged; rhs.has_value() == this->has_value() is true.
//
// Throws: Any exception thrown by the initialization of unex.
//
// Remarks: This constructor is trivial if is_trivially_move_constructible_v<E> is true.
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
// - is_move_constructible_v<E> is true.
static_assert(std::is_move_constructible<expected<void, int>>::value, "");
static_assert(std::is_move_constructible<expected<void, MovableNonTrivial>>::value, "");
static_assert(!std::is_move_constructible<expected<void, NonMovable>>::value, "");

// Test: This constructor is trivial if is_trivially_move_constructible_v<E> is true.
static_assert(std::is_trivially_move_constructible<expected<void, int>>::value, "");
static_assert(!std::is_trivially_move_constructible<expected<void, MovableNonTrivial>>::value, "");

// Test: noexcept(is_nothrow_move_constructible_v<E>)
static_assert(std::is_nothrow_move_constructible<expected<void, int>>::value, "");
static_assert(!std::is_nothrow_move_constructible<expected<void, MoveMayThrow>>::value, "");
}  // namespace ctor_move

TEST_CONSTEXPR20 bool void_ctor_move() {
  using namespace ctor_move;
  // move the error non-trivial
  {
    expected<void, MovableNonTrivial> e1(unexpect, 5);
    auto e2 = std::move(e1);
    CHECK(!e2.has_value());
    CHECK(e2.error().i == 5);
    CHECK(!e1.has_value());
    CHECK(e1.error().i == 0);
  }

  // move the error trivial
  {
    expected<void, int> e1(unexpect, 5);
    auto e2 = std::move(e1);
    CHECK(!e2.has_value());
    CHECK(e2.error() == 5);
    CHECK(!e1.has_value());
  }

  // move TailClobbererNonTrivialMove as error
  {
    expected<void, TailClobbererNonTrivialMove<1>> e1(unexpect);
    auto e2 = std::move(e1);
    CHECK(!e2.has_value());
    CHECK(!e1.has_value());
  }
  return true;
}

static void test_void_ctor_move(void) {
  void_ctor_move();
  CONSTEXPR_TEST(void_ctor_move);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_ctor_move_exceptions(void) {
  struct Throwing {
    Throwing() = default;
    Throwing(Throwing &&) {
      throw Except{};
    }
  };

  // throw on moving error
  {
    expected<void, Throwing> e1(unexpect);
    try {
      auto e2 = std::move(e1);
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

// template<class U, class G>
//   constexpr explicit(!is_convertible_v<const G&, E>) expected(const expected<U, G>& rhs);
//
// Let GF be const G&
//
// Constraints:
// - is_void_v<U> is true; and
// - is_constructible_v<E, GF> is true; and
// - is_constructible_v<unexpected<E>, expected<U, G>&> is false; and
// - is_constructible_v<unexpected<E>, expected<U, G>> is false; and
// - is_constructible_v<unexpected<E>, const expected<U, G>&> is false; and
// - is_constructible_v<unexpected<E>, const expected<U, G>> is false.
//
// Effects: If rhs.has_value() is false, direct-non-list-initializes unex with std::forward<GF>(rhs.error()).
//
// Postconditions: rhs.has_value() is unchanged; rhs.has_value() == this->has_value() is true.
//
// Throws: Any exception thrown by the initialization of unex.
namespace ctor_convert_copy {
template<class T1, class Err1, class T2, class Err2> using canCstrFromExpected = std::is_constructible<expected<T1, Err1>, const expected<T2, Err2> &>;

// Test Constraints:
static_assert(canCstrFromExpected<void, CtorFromInt, void, int>::value, "");

// !is_void_v<U>
static_assert(!canCstrFromExpected<void, int, int, int>::value, "");

// !is_constructible_v<E, GF>
static_assert(!canCstrFromExpected<void, NoCtorFromInt, void, int>::value, "");

// is_constructible_v<unexpected<E>, expected<U, G>&>
static_assert(!canCstrFromExpected<void, CtorFrom<expected<void, int> &>, void, int>::value, "");

// is_constructible_v<unexpected<E>, expected<U, G>>
static_assert(!canCstrFromExpected<void, CtorFrom<expected<void, int> &&>, void, int>::value, "");

// is_constructible_v<unexpected<E>, const expected<U, G>&> is false
static_assert(!canCstrFromExpected<void, CtorFrom<expected<void, int> const &>, void, int>::value, "");

// is_constructible_v<unexpected<E>, const expected<U, G>>
static_assert(!canCstrFromExpected<void, CtorFrom<expected<void, int> const &&>, void, int>::value, "");

// test explicit
static_assert(std::is_convertible<const expected<void, int> &, expected<void, long>>::value, "");

// !is_convertible_v<GF, E>.
static_assert(std::is_constructible<expected<void, CtorFrom<int>>, const expected<void, int> &>::value, "");
static_assert(!std::is_convertible<const expected<void, int> &, expected<void, CtorFrom<int>>>::value, "");

struct Data {
  int i;
  TEST_CONSTEXPR20 Data(int ii) : i(ii) {}
};
}  // namespace ctor_convert_copy

TEST_CONSTEXPR20 bool void_ctor_convert_copy() {
  using namespace ctor_convert_copy;
  // convert the error
  {
    const expected<void, int> e1(unexpect, 5);
    expected<void, Data> e2 = e1;
    CHECK(!e2.has_value());
    CHECK(e2.error().i == 5);
    CHECK(!e1.has_value());
    CHECK(e1.error() == 5);
  }

  // convert TailClobberer
  {
    const expected<void, TailClobbererNonTrivialMove<1>> e1(unexpect);
    expected<void, TailClobberer<1>> e2 = e1;
    CHECK(!e2.has_value());
    CHECK(!e1.has_value());
  }
  return true;
}

static void test_void_ctor_convert_copy(void) {
  void_ctor_convert_copy();
  CONSTEXPR_TEST(void_ctor_convert_copy);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_ctor_convert_copy_exceptions(void) {
  struct ThrowingInt {
    ThrowingInt(int) {
      throw Except{};
    }
  };

  // throw on converting error
  {
    const expected<void, int> e1(unexpect);
    try {
      expected<void, ThrowingInt> e2 = e1;
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

// template<class U, class G>
//   constexpr explicit(!is_convertible_v<G, E>) expected(expected<U, G>&& rhs);
//
// Let GF be G
//
// Constraints: as for the copy version above.
//
// Effects: If rhs.has_value() is false, direct-non-list-initializes unex with std::forward<GF>(rhs.error()).
//
// Postconditions: rhs.has_value() is unchanged; rhs.has_value() == this->has_value() is true.
//
// Throws: Any exception thrown by the initialization of unex.
namespace ctor_convert_move {
template<class T1, class Err1, class T2, class Err2> using canCstrFromExpected = std::is_constructible<expected<T1, Err1>, expected<T2, Err2> &&>;

// Test Constraints:
static_assert(canCstrFromExpected<void, CtorFromInt, void, int>::value, "");

// !is_void_v<U>
static_assert(!canCstrFromExpected<void, int, int, int>::value, "");

// !is_constructible_v<E, GF>
static_assert(!canCstrFromExpected<void, NoCtorFromInt, void, int>::value, "");

// is_constructible_v<unexpected<E>, expected<U, G>&>
static_assert(!canCstrFromExpected<void, CtorFrom<expected<void, int> &>, void, int>::value, "");

// is_constructible_v<unexpected<E>, expected<U, G>>
static_assert(!canCstrFromExpected<void, CtorFrom<expected<void, int> &&>, void, int>::value, "");

// is_constructible_v<unexpected<E>, const expected<U, G>&> is false
static_assert(!canCstrFromExpected<void, CtorFrom<expected<void, int> const &>, void, int>::value, "");

// is_constructible_v<unexpected<E>, const expected<U, G>>
static_assert(!canCstrFromExpected<void, CtorFrom<expected<void, int> const &&>, void, int>::value, "");

// test explicit
static_assert(std::is_convertible<expected<void, int> &&, expected<void, long>>::value, "");

// !is_convertible_v<GF, E>.
static_assert(std::is_constructible<expected<void, CtorFrom<int>>, expected<void, int> &&>::value, "");
static_assert(!std::is_convertible<expected<void, int> &&, expected<void, CtorFrom<int>>>::value, "");

struct Data {
  MoveOnly data;
  TEST_CONSTEXPR20 Data(MoveOnly &&m) : data(std::move(m)) {}
};
}  // namespace ctor_convert_move

TEST_CONSTEXPR20 bool void_ctor_convert_move() {
  using namespace ctor_convert_move;
  // convert the error
  {
    expected<void, MoveOnly> e1(unexpect, 5);
    expected<void, Data> e2 = std::move(e1);
    CHECK(!e2.has_value());
    CHECK(e2.error().data.get() == 5);
    CHECK(!e1.has_value());
    CHECK(e1.error().get() == 0);
  }

  // convert TailClobberer
  {
    expected<void, TailClobbererNonTrivialMove<1>> e1(unexpect);
    expected<void, TailClobberer<1>> e2 = std::move(e1);
    CHECK(!e2.has_value());
    CHECK(!e1.has_value());
  }
  return true;
}

static void test_void_ctor_convert_move(void) {
  void_ctor_convert_move();
  CONSTEXPR_TEST(void_ctor_convert_move);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_ctor_convert_move_exceptions(void) {
  struct ThrowingInt {
    ThrowingInt(int) {
      throw Except{};
    }
  };

  // throw on converting error
  {
    expected<void, int> e1(unexpect);
    try {
      expected<void, ThrowingInt> e2 = std::move(e1);
      (void)e2;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

// constexpr explicit expected(in_place_t) noexcept;
static_assert(std::is_constructible<expected<void, int>, in_place_t>::value, "");
static_assert(!std::is_convertible<in_place_t, expected<void, int>>::value, "");
static_assert(std::is_nothrow_constructible<expected<void, int>, in_place_t>::value, "");

TEST_CONSTEXPR20 bool void_ctor_inplace() {
  expected<void, int> e(in_place);
  CHECK(e.has_value());
  return true;
}

static void test_void_ctor_inplace(void) {
  void_ctor_inplace();
  CONSTEXPR_TEST(void_ctor_inplace);
}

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
// Test Constraints:
static_assert(std::is_constructible<expected<void, int>, unexpect_t>::value, "");
static_assert(std::is_constructible<expected<void, int>, unexpect_t, int>::value, "");

// !is_constructible_v<T, Args...>
static_assert(!std::is_constructible<expected<void, foo>, unexpect_t, int>::value, "");

// test explicit
static_assert(!ImplicitlyConstructible<expected<void, int>, unexpect_t>::value, "");
static_assert(!ImplicitlyConstructible<expected<void, int>, unexpect_t, int>::value, "");

template<class T> TEST_CONSTEXPR20 void testInt() {
  expected<void, T> e(unexpect, 5);
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
}

template<class T> TEST_CONSTEXPR20 void testLValue() {
  T t(5);
  expected<void, T> e(unexpect, t);
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
}

template<class T> TEST_CONSTEXPR20 void testRValue() {
  expected<void, T> e(unexpect, T(5));
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
}
}  // namespace ctor_unexpect

TEST_CONSTEXPR20 bool void_ctor_unexpect() {
  using namespace ctor_unexpect;
  testInt<int>();
  testInt<CopyOnly>();
  testInt<MoveOnly>();
  testInt<TailClobberer<1>>();
  testLValue<int>();
  testLValue<CopyOnly>();
  testLValue<TailClobberer<1>>();
  testRValue<int>();
  testRValue<MoveOnly>();
  testRValue<TailClobberer<1>>();

  // no arg
  {
    expected<void, int> e(unexpect);
    CHECK(!e.has_value());
    CHECK(e.error() == 0);
  }

  // one arg
  {
    expected<void, int> e(unexpect, 5);
    CHECK(!e.has_value());
    CHECK(e.error() == 5);
  }

  // multi args
  {
    expected<void, std::tuple<int, short, MoveOnly>> e(unexpect, 1, short{2}, MoveOnly(3));
    CHECK(!e.has_value());
    CHECK((e.error() == std::tuple<int, short, MoveOnly>(1, short{2}, MoveOnly(3))));
  }
  return true;
}

static void test_void_ctor_unexpect(void) {
  void_ctor_unexpect();
  CONSTEXPR_TEST(void_ctor_unexpect);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_ctor_unexpect_exceptions(void) {
  struct Throwing {
    Throwing(int) {
      throw Except{};
    };
  };

  try {
    expected<void, Throwing> u(unexpect, 5);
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
// Test Constraints:
static_assert(std::is_constructible<expected<void, std::vector<int>>, unexpect_t, std::initializer_list<int>>::value, "");

// !is_constructible_v<T, initializer_list<U>&, Args...>
static_assert(!std::is_constructible<expected<void, int>, unexpect_t, std::initializer_list<int>>::value, "");

// test explicit
static_assert(!ImplicitlyConstructible<expected<void, std::vector<int>>, unexpect_t, std::initializer_list<int>>::value, "");

template<class... Ts> struct Data {
  std::vector<int> vec_;
  std::tuple<Ts...> tuple_;

  template<class... Us> TEST_CONSTEXPR20 Data(std::initializer_list<int> il, Us &&...us) : vec_(il), tuple_(std::forward<Us>(us)...) {}
};
}  // namespace ctor_unexpect_init_list

TEST_CONSTEXPR20 bool void_ctor_unexpect_init_list() {
  using namespace ctor_unexpect_init_list;
  // no arg
  {
    expected<void, Data<>> e(unexpect, {1, 2, 3});
    CHECK(!e.has_value());
    auto expectedList = {1, 2, 3};
    CHECK(range_equal(e.error().vec_, expectedList));
  }

  // one arg
  {
    expected<void, Data<MoveOnly>> e(unexpect, {4, 5, 6}, MoveOnly(5));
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
    expected<void, Data<int &, int &&, MoveOnly>> e(unexpect, {1, 2}, i, std::move(j), std::move(m));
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
    expected<void, TailClobberer<1>> e(unexpect, {1, 2, 3});
    CHECK(!e.has_value());
  }
  return true;
}

static void test_void_ctor_unexpect_init_list(void) {
  void_ctor_unexpect_init_list();
  CONSTEXPR_TEST(void_ctor_unexpect_init_list);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_ctor_unexpect_init_list_exceptions(void) {
  struct Throwing {
    Throwing(std::initializer_list<int>, int) {
      throw Except{};
    };
  };

  try {
    expected<void, Throwing> u(unexpect, {1, 2}, 5);
    TEST_FAIL();
  } catch (Except) {}
}
#endif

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
// Test Constraints
static_assert(std::is_constructible<expected<void, int>, const unexpected<int> &>::value, "");

// !is_constructible_v<E, GF>
static_assert(!std::is_constructible<expected<void, int>, const unexpected<foo> &>::value, "");
static_assert(!std::is_constructible<expected<void, MoveOnly>, const unexpected<MoveOnly> &>::value, "");

// explicit(!is_convertible_v<const G&, E>)
static_assert(std::is_convertible<const unexpected<int> &, expected<void, int>>::value, "");
static_assert(!std::is_convertible<const unexpected<int> &, expected<void, NotConvertible>>::value, "");

template<class T> TEST_CONSTEXPR20 void testUnexpected() {
  const unexpected<int> u(5);
  expected<void, T> e(u);
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
}
}  // namespace ctor_unexpected_copy

TEST_CONSTEXPR20 bool void_ctor_unexpected_copy() {
  using namespace ctor_unexpected_copy;
  testUnexpected<int>();
  testUnexpected<MyInt>();
  testUnexpected<TailClobberer<1>>();
  return true;
}

static void test_void_ctor_unexpected_copy(void) {
  void_ctor_unexpected_copy();
  CONSTEXPR_TEST(void_ctor_unexpected_copy);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_ctor_unexpected_copy_exceptions(void) {
  struct Throwing {
    Throwing(int) {
      throw Except{};
    }
  };

  {
    const unexpected<int> u(5);
    try {
      expected<void, Throwing> e(u);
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
// Test Constraints
static_assert(std::is_constructible<expected<void, int>, unexpected<int>>::value, "");
static_assert(std::is_constructible<expected<void, MoveOnly>, unexpected<MoveOnly>>::value, "");

// !is_constructible_v<E, GF>
static_assert(!std::is_constructible<expected<void, int>, unexpected<foo>>::value, "");

// explicit(!is_convertible_v<G, E>)
static_assert(std::is_convertible<unexpected<int> &&, expected<void, int>>::value, "");
static_assert(!std::is_convertible<unexpected<int> &&, expected<void, NotConvertible>>::value, "");

template<class Err> TEST_CONSTEXPR20 void testInt() {
  unexpected<int> u(5);
  expected<void, Err> e(std::move(u));
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
}

TEST_CONSTEXPR20 void testMoveOnly() {
  unexpected<MoveOnly> u(MoveOnly(5));
  expected<void, MoveOnly> e(std::move(u));
  CHECK(!e.has_value());
  CHECK(e.error() == 5);
  CHECK(u.error() == 0);
}
}  // namespace ctor_unexpected_move

TEST_CONSTEXPR20 bool void_ctor_unexpected_move() {
  using namespace ctor_unexpected_move;
  testInt<int>();
  testInt<MyInt>();
  testInt<MoveOnly>();
  testInt<TailClobberer<1>>();
  testMoveOnly();
  return true;
}

static void test_void_ctor_unexpected_move(void) {
  void_ctor_unexpected_move();
  CONSTEXPR_TEST(void_ctor_unexpected_move);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_ctor_unexpected_move_exceptions(void) {
  struct Throwing {
    Throwing(int) {
      throw Except{};
    }
  };

  {
    unexpected<int> u(5);
    try {
      expected<void, Throwing> e(std::move(u));
      (void)e;
      TEST_FAIL();
    } catch (Except) {}
  }
}
#endif

// constexpr ~expected();
//
// Effects: If has_value() is false, destroys unex.
//
// Remarks: If is_trivially_destructible_v<E> is true, then this destructor is a trivial destructor.
namespace dtor {
struct NonTrivial {
  TEST_CONSTEXPR20 ~NonTrivial() {}
};

static_assert(std::is_trivially_destructible<expected<void, int>>::value, "");
static_assert(!std::is_trivially_destructible<expected<void, NonTrivial>>::value, "");

struct TrackedDestroy {
  bool &destroyed;
  TEST_CONSTEXPR20 TrackedDestroy(bool &b) : destroyed(b) {}
  TEST_CONSTEXPR20 ~TrackedDestroy() {
    destroyed = true;
  }
};
}  // namespace dtor

TEST_CONSTEXPR20 bool void_dtor() {
  using namespace dtor;
  // has value
  {
    expected<void, TrackedDestroy> e(in_place);
    (void)e;
  }

  // has error
  {
    bool errorDestroyed = false;
    {
      expected<void, TrackedDestroy> e(unexpect, errorDestroyed);
      (void)e;
    }
    CHECK(errorDestroyed);
  }
  return true;
}

static void test_void_dtor(void) {
  void_dtor();
  CONSTEXPR_TEST(void_dtor);
}

// constexpr expected& operator=(const expected& rhs);
//
// Effects:
// - If this->has_value() && rhs.has_value() is true, no effects.
// - Otherwise, if this->has_value() is true, equivalent to: construct_at(addressof(unex), rhs.unex); has_val = false;
// - Otherwise, if rhs.has_value() is true, destroys unex and sets has_val to true.
// - Otherwise, equivalent to unex = rhs.error().
//
// Returns: *this.
//
// Remarks: This operator is defined as deleted unless is_copy_assignable_v<E> is true and is_copy_constructible_v<E> is true.
namespace assign_copy {
struct NotCopyConstructible {
  NotCopyConstructible(const NotCopyConstructible &) = delete;
  NotCopyConstructible &operator=(const NotCopyConstructible &) = default;
};

struct NotCopyAssignable {
  NotCopyAssignable(const NotCopyAssignable &) = default;
  NotCopyAssignable &operator=(const NotCopyAssignable &) = delete;
};

// Test constraints
static_assert(std::is_copy_assignable<expected<void, int>>::value, "");

// !is_copy_assignable_v<E>
static_assert(!std::is_copy_assignable<expected<void, NotCopyAssignable>>::value, "");

// !is_copy_constructible_v<E>
static_assert(!std::is_copy_assignable<expected<void, NotCopyConstructible>>::value, "");
}  // namespace assign_copy

TEST_CONSTEXPR20 bool void_assign_copy() {
  // If this->has_value() && rhs.has_value() is true, no effects.
  {
    expected<void, int> e1;
    expected<void, int> e2;
    ASSERT_SAME_TYPE(decltype(e1 = e2), expected<void, int> &);
    auto &x = (e1 = e2);
    CHECK(&x == &e1);
    CHECK(e1.has_value());
  }

  // Otherwise, if this->has_value() is true, equivalent to: construct_at(addressof(unex), rhs.unex); has_val = false;
  {
    Traced::state state{};
    expected<void, Traced> e1;
    expected<void, Traced> e2(unexpect, state, 5);
    ASSERT_SAME_TYPE(decltype(e1 = e2), expected<void, Traced> &);
    auto &x = (e1 = e2);
    CHECK(&x == &e1);
    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 5);

    CHECK(state.copyCtorCalled);
  }

  // Otherwise, if rhs.has_value() is true, destroys unex and sets has_val to true.
  {
    Traced::state state{};
    expected<void, Traced> e1(unexpect, state, 5);
    expected<void, Traced> e2;
    ASSERT_SAME_TYPE(decltype(e1 = e2), expected<void, Traced> &);
    auto &x = (e1 = e2);
    CHECK(&x == &e1);
    CHECK(e1.has_value());

    CHECK(state.dtorCalled);
  }

  // Otherwise, equivalent to unex = rhs.error().
  {
    Traced::state state{};
    expected<void, Traced> e1(unexpect, state, 5);
    expected<void, Traced> e2(unexpect, state, 10);
    ASSERT_SAME_TYPE(decltype(e1 = e2), expected<void, Traced> &);
    auto &x = (e1 = e2);
    CHECK(&x == &e1);
    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);

    CHECK(state.copyAssignCalled);
  }

  // CheckForInvalidWrites
  {
    {
      CheckForInvalidWrites<true, true> e1;
      CheckForInvalidWrites<true, true> e2(unexpect);

      e1 = e2;

      CHECK(e1.check());
      CHECK(e2.check());
    }
    {
      CheckForInvalidWrites<false, true> e1;
      CheckForInvalidWrites<false, true> e2(unexpect);

      e1 = e2;

      CHECK(e1.check());
      CHECK(e2.check());
    }
  }
  return true;
}

static void test_void_assign_copy(void) {
  void_assign_copy();
  CONSTEXPR_TEST(void_assign_copy);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_assign_copy_exceptions(void) {
  expected<void, ThrowOnCopyConstruct> e1(in_place);
  expected<void, ThrowOnCopyConstruct> e2(unexpect);
  try {
    e1 = e2;
    TEST_FAIL();
  } catch (Except) {
    CHECK(e1.has_value());
  }
}
#endif

// constexpr expected& operator=(expected&& rhs) noexcept(see below);
//
// Effects:
// - If this->has_value() && rhs.has_value() is true, no effects.
// - Otherwise, if this->has_value() is true, equivalent to:
//   construct_at(addressof(unex), std::move(rhs.unex));
//   has_val = false;
// - Otherwise, if rhs.has_value() is true, destroys unex and sets has_val to true.
// - Otherwise, equivalent to unex = std::move(rhs.error()).
//
// Returns: *this.
//
// Remarks: The exception specification is equivalent to is_nothrow_move_constructible_v<E> && is_nothrow_move_assignable_v<E>.
//
// This operator is defined as deleted unless is_move_constructible_v<E> is true and is_move_assignable_v<E> is true.
namespace assign_move {
struct NotMoveConstructible {
  NotMoveConstructible(NotMoveConstructible &&) = delete;
  NotMoveConstructible &operator=(NotMoveConstructible &&) = default;
};

struct NotMoveAssignable {
  NotMoveAssignable(NotMoveAssignable &&) = default;
  NotMoveAssignable &operator=(NotMoveAssignable &&) = delete;
};

// Test constraints
static_assert(std::is_move_assignable<expected<void, int>>::value, "");

// !is_move_assignable_v<E>
static_assert(!std::is_move_assignable<expected<void, NotMoveAssignable>>::value, "");

// !is_move_constructible_v<E>
static_assert(!std::is_move_assignable<expected<void, NotMoveConstructible>>::value, "");

// Test noexcept
struct MoveCtorMayThrow {
  TEST_CONSTEXPR20 MoveCtorMayThrow(MoveCtorMayThrow &&) noexcept(false) {}
  MoveCtorMayThrow &operator=(MoveCtorMayThrow &&) noexcept = default;
};

struct MoveAssignMayThrow {
  MoveAssignMayThrow(MoveAssignMayThrow &&) noexcept = default;
  TEST_CONSTEXPR20 MoveAssignMayThrow &operator=(MoveAssignMayThrow &&) noexcept(false) {
    return *this;
  }
};

// Test noexcept
static_assert(std::is_nothrow_move_assignable<expected<void, int>>::value, "");

// !is_nothrow_move_assignable_v<E>
static_assert(!std::is_nothrow_move_assignable<expected<void, MoveAssignMayThrow>>::value, "");

// !is_nothrow_move_constructible_v<E>
static_assert(!std::is_nothrow_move_assignable<expected<void, MoveCtorMayThrow>>::value, "");
}  // namespace assign_move

TEST_CONSTEXPR20 bool void_assign_move() {
  // If this->has_value() && rhs.has_value() is true, no effects.
  {
    expected<void, int> e1;
    expected<void, int> e2;
    ASSERT_SAME_TYPE(decltype(e1 = std::move(e2)), expected<void, int> &);
    auto &x = (e1 = std::move(e2));
    CHECK(&x == &e1);
    CHECK(e1.has_value());
  }

  // Otherwise, if this->has_value() is true, equivalent to:
  // construct_at(addressof(unex), std::move(rhs.unex));
  // has_val = false;
  {
    Traced::state state{};
    expected<void, Traced> e1;
    expected<void, Traced> e2(unexpect, state, 5);
    ASSERT_SAME_TYPE(decltype(e1 = std::move(e2)), expected<void, Traced> &);
    auto &x = (e1 = std::move(e2));
    CHECK(&x == &e1);
    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 5);

    CHECK(state.moveCtorCalled);
  }

  // Otherwise, if rhs.has_value() is true, destroys unex and sets has_val to true.
  {
    Traced::state state{};
    expected<void, Traced> e1(unexpect, state, 5);
    expected<void, Traced> e2;
    ASSERT_SAME_TYPE(decltype(e1 = std::move(e2)), expected<void, Traced> &);
    auto &x = (e1 = std::move(e2));
    CHECK(&x == &e1);
    CHECK(e1.has_value());

    CHECK(state.dtorCalled);
  }

  // Otherwise, equivalent to unex = rhs.error().
  {
    Traced::state state{};
    expected<void, Traced> e1(unexpect, state, 5);
    expected<void, Traced> e2(unexpect, state, 10);
    ASSERT_SAME_TYPE(decltype(e1 = std::move(e2)), expected<void, Traced> &);
    auto &x = (e1 = std::move(e2));
    CHECK(&x == &e1);
    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);

    CHECK(state.moveAssignCalled);
  }

  // CheckForInvalidWrites
  {
    {
      CheckForInvalidWrites<true, true> e1;
      CheckForInvalidWrites<true, true> e2(unexpect);

      e1 = std::move(e2);

      CHECK(e1.check());
      CHECK(e2.check());
    }
    {
      CheckForInvalidWrites<false, true> e1;
      CheckForInvalidWrites<false, true> e2(unexpect);

      e1 = std::move(e2);

      CHECK(e1.check());
      CHECK(e2.check());
    }
  }
  return true;
}

static void test_void_assign_move(void) {
  void_assign_move();
  CONSTEXPR_TEST(void_assign_move);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_assign_move_exceptions(void) {
  expected<void, ThrowOnMoveConstruct> e1(in_place);
  expected<void, ThrowOnMoveConstruct> e2(unexpect);
  try {
    e1 = std::move(e2);
    TEST_FAIL();
  } catch (Except) {
    CHECK(e1.has_value());
  }
}
#endif

// template<class G>
//   constexpr expected& operator=(const unexpected<G>& e);
//
// Let GF be const G&
//
// Constraints: is_constructible_v<E, GF> is true and is_assignable_v<E&, GF> is true.
//
// Effects:
// - If has_value() is true, equivalent to:
//   construct_at(addressof(unex), std::forward<GF>(e.error()));
//   has_val = false;
// - Otherwise, equivalent to: unex = std::forward<GF>(e.error());
//
// Returns: *this.
namespace assign_unexpected_copy {
struct NotCopyConstructible {
  NotCopyConstructible(const NotCopyConstructible &) = delete;
  NotCopyConstructible &operator=(const NotCopyConstructible &) = default;
};

struct NotCopyAssignable {
  NotCopyAssignable(const NotCopyAssignable &) = default;
  NotCopyAssignable &operator=(const NotCopyAssignable &) = delete;
};

// Test constraints
static_assert(std::is_assignable<expected<void, int> &, const unexpected<int> &>::value, "");

// !is_constructible_v<E, GF>
static_assert(!std::is_assignable<expected<void, NotCopyConstructible> &, const unexpected<NotCopyConstructible> &>::value, "");

// !is_assignable_v<E&, GF>
static_assert(!std::is_assignable<expected<void, NotCopyAssignable> &, const unexpected<NotCopyAssignable> &>::value, "");
}  // namespace assign_unexpected_copy

TEST_CONSTEXPR20 bool void_assign_unexpected_copy() {
  // - If has_value() is true, equivalent to:
  //   construct_at(addressof(unex), std::forward<GF>(e.error()));
  //   has_val = false;
  {
    Traced::state state{};
    expected<void, Traced> e;
    unexpected<Traced> un(in_place, state, 5);
    ASSERT_SAME_TYPE(decltype(e = un), expected<void, Traced> &);
    auto &x = (e = un);
    CHECK(&x == &e);
    CHECK(!e.has_value());
    CHECK(e.error().data_ == 5);

    CHECK(state.copyCtorCalled);
  }

  // - Otherwise, equivalent to: unex = std::forward<GF>(e.error());
  {
    Traced::state state1{};
    Traced::state state2{};
    expected<void, Traced> e(unexpect, state1, 5);
    unexpected<Traced> un(in_place, state2, 10);
    ASSERT_SAME_TYPE(decltype(e = un), expected<void, Traced> &);
    auto &x = (e = un);
    CHECK(&x == &e);
    CHECK(!e.has_value());
    CHECK(e.error().data_ == 10);

    CHECK(state1.copyAssignCalled);
  }

  // CheckForInvalidWrites
  {
    {
      CheckForInvalidWrites<true, true> e;
      unexpected<int> un(in_place, 42);
      e = un;
      CHECK(e.check());
    }
    {
      CheckForInvalidWrites<false, true> e;
      unexpected<bool> un(in_place, true);
      e = un;
      CHECK(e.check());
    }
  }
  return true;
}

static void test_void_assign_unexpected_copy(void) {
  void_assign_unexpected_copy();
  CONSTEXPR_TEST(void_assign_unexpected_copy);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_assign_unexpected_copy_exceptions(void) {
  expected<void, ThrowOnCopyConstruct> e1(in_place);
  unexpected<ThrowOnCopyConstruct> un(in_place);
  try {
    e1 = un;
    TEST_FAIL();
  } catch (Except) {
    CHECK(e1.has_value());
  }
}
#endif

// template<class G>
//   constexpr expected& operator=(unexpected<G>&& e);
//
// Let GF be G
//
// Constraints: is_constructible_v<E, GF> is true and is_assignable_v<E&, GF> is true.
//
// Effects:
// - If has_value() is true, equivalent to:
//   construct_at(addressof(unex), std::forward<GF>(e.error()));
//   has_val = false;
// - Otherwise, equivalent to: unex = std::forward<GF>(e.error());
//
// Returns: *this.
//
// libc++'s test of this overload exercises expected<T, E> with a non-void T, duplicating its
// test of that specialization; these cases follow the copy test above instead.
namespace assign_unexpected_move {
struct NotMoveConstructible {
  NotMoveConstructible(NotMoveConstructible &&) = delete;
  NotMoveConstructible &operator=(NotMoveConstructible &&) = default;
};

struct NotMoveAssignable {
  NotMoveAssignable(NotMoveAssignable &&) = default;
  NotMoveAssignable &operator=(NotMoveAssignable &&) = delete;
};

// Test constraints
static_assert(std::is_assignable<expected<void, int> &, unexpected<int> &&>::value, "");

// !is_constructible_v<E, GF>
static_assert(!std::is_assignable<expected<void, NotMoveConstructible> &, unexpected<NotMoveConstructible> &&>::value, "");

// !is_assignable_v<E&, GF>
static_assert(!std::is_assignable<expected<void, NotMoveAssignable> &, unexpected<NotMoveAssignable> &&>::value, "");
}  // namespace assign_unexpected_move

TEST_CONSTEXPR20 bool void_assign_unexpected_move() {
  // - If has_value() is true, equivalent to:
  //   construct_at(addressof(unex), std::forward<GF>(e.error()));
  //   has_val = false;
  {
    Traced::state state{};
    expected<void, Traced> e;
    unexpected<Traced> un(in_place, state, 5);
    ASSERT_SAME_TYPE(decltype(e = std::move(un)), expected<void, Traced> &);
    auto &x = (e = std::move(un));
    CHECK(&x == &e);
    CHECK(!e.has_value());
    CHECK(e.error().data_ == 5);

    CHECK(state.moveCtorCalled);
  }

  // - Otherwise, equivalent to: unex = std::forward<GF>(e.error());
  {
    Traced::state state1{};
    Traced::state state2{};
    expected<void, Traced> e(unexpect, state1, 5);
    unexpected<Traced> un(in_place, state2, 10);
    ASSERT_SAME_TYPE(decltype(e = std::move(un)), expected<void, Traced> &);
    auto &x = (e = std::move(un));
    CHECK(&x == &e);
    CHECK(!e.has_value());
    CHECK(e.error().data_ == 10);

    CHECK(state1.moveAssignCalled);
  }

  // CheckForInvalidWrites
  {
    {
      CheckForInvalidWrites<true, true> e;
      unexpected<int> un(in_place, 42);
      e = std::move(un);
      CHECK(e.check());
    }
    {
      CheckForInvalidWrites<false, true> e;
      unexpected<bool> un(in_place, true);
      e = std::move(un);
      CHECK(e.check());
    }
  }
  return true;
}

static void test_void_assign_unexpected_move(void) {
  void_assign_unexpected_move();
  CONSTEXPR_TEST(void_assign_unexpected_move);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_assign_unexpected_move_exceptions(void) {
  expected<void, ThrowOnMoveConstruct> e1(in_place);
  unexpected<ThrowOnMoveConstruct> un(in_place);
  try {
    e1 = std::move(un);
    TEST_FAIL();
  } catch (Except) {
    CHECK(e1.has_value());
  }
}
#endif

// constexpr void emplace() noexcept;
//
// Effects: If has_value() is false, destroys unex and sets has_val to true.
static_assert(noexcept(std::declval<expected<void, int> &>().emplace()), "");

TEST_CONSTEXPR20 bool void_emplace() {
  // has_value
  {
    expected<void, int> e;
    e.emplace();
    CHECK(e.has_value());
  }

  // !has_value
  {
    Traced::state state{};
    expected<void, Traced> e(unexpect, state, 5);
    e.emplace();

    CHECK(state.dtorCalled);
    CHECK(e.has_value());
  }
  return true;
}

static void test_void_emplace(void) {
  void_emplace();
  CONSTEXPR_TEST(void_emplace);
}

// constexpr explicit operator bool() const noexcept;
static_assert(noexcept(static_cast<bool>(std::declval<expected<void, int>>())), "");
static_assert(noexcept(static_cast<bool>(std::declval<const expected<void, int>>())), "");

// Test explicit
static_assert(!std::is_convertible<expected<void, int>, bool>::value, "");

TEST_CONSTEXPR20 bool void_bool() {
  // has_value
  {
    const expected<void, int> e;
    CHECK(static_cast<bool>(e));
  }

  // !has_value
  {
    const expected<void, int> e(unexpect, 5);
    CHECK(!static_cast<bool>(e));
  }
  return true;
}

static void test_void_bool(void) {
  void_bool();
  CONSTEXPR_TEST(void_bool);
}

// constexpr void operator*() const noexcept;
static_assert(noexcept(*std::declval<expected<void, int>>()), "");

TEST_CONSTEXPR20 bool void_deref() {
  const expected<void, int> e;
  *e;
  ASSERT_SAME_TYPE(decltype(*e), void);
  return true;
}

static void test_void_deref(void) {
  void_deref();
  CONSTEXPR_TEST(void_deref);
}

// constexpr const E& error() const & noexcept;
// constexpr E& error() & noexcept;
// constexpr E&& error() && noexcept;
// constexpr const E&& error() const && noexcept;
static_assert(noexcept(std::declval<expected<void, int> &>().error()), "");
static_assert(noexcept(std::declval<const expected<void, int> &>().error()), "");
static_assert(noexcept(std::declval<expected<void, int> &&>().error()), "");
static_assert(noexcept(std::declval<const expected<void, int> &&>().error()), "");

TEST_CONSTEXPR20 bool void_error() {
  // non-const &
  {
    expected<void, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(e.error()), int &);
    CHECK(e.error() == 5);
  }

  // const &
  {
    const expected<void, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(e.error()), const int &);
    CHECK(e.error() == 5);
  }

  // non-const &&
  {
    expected<void, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(std::move(e).error()), int &&);
    CHECK(std::move(e).error() == 5);
  }

  // const &&
  {
    const expected<void, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(std::move(e).error()), const int &&);
    CHECK(std::move(e).error() == 5);
  }
  return true;
}

static void test_void_error(void) {
  void_error();
  CONSTEXPR_TEST(void_error);
}

// constexpr bool has_value() const noexcept;
static_assert(noexcept(std::declval<expected<void, int>>().has_value()), "");
static_assert(noexcept(std::declval<const expected<void, int>>().has_value()), "");

TEST_CONSTEXPR20 bool void_has_value() {
  // has_value
  {
    const expected<void, int> e;
    CHECK(e.has_value());
  }

  // !has_value
  {
    const expected<void, int> e(unexpect, 5);
    CHECK(!e.has_value());
  }

  // See comments of the corresponding test in test_expected_has_value.
  {
    const expected<void, TailClobberer<1>> e(unexpect);
    CHECK(!e.has_value());
  }
  return true;
}

static void test_void_has_value(void) {
  void_has_value();
  CONSTEXPR_TEST(void_has_value);
}

// template<class T2, class E2> requires is_void_v<T2>
//   friend constexpr bool operator==(const expected& x, const expected<T2, E2>& y);
static_assert(!HasOperatorEqual<NonComparable, NonComparable>::value, "");
static_assert(HasOperatorEqual<expected<void, int>, expected<void, int>>::value, "");
static_assert(HasOperatorEqual<expected<void, int>, expected<void, short>>::value, "");

// https://wg21.link/P3379R0
static_assert(!HasOperatorEqual<expected<void, int>, expected<int, int>>::value, "");
static_assert(!HasOperatorEqual<expected<void, NonComparable>, expected<void, NonComparable>>::value, "");
static_assert(!HasOperatorEqual<expected<void, int>, expected<void, NonComparable>>::value, "");
static_assert(!HasOperatorEqual<expected<void, NonComparable>, expected<void, int>>::value, "");

TEST_CONSTEXPR20 bool void_equality_other_expected() {
  // x.has_value() && y.has_value()
  {
    const expected<void, int> e1;
    const expected<void, int> e2;
    CHECK(e1 == e2);
  }

  // !x.has_value() && y.has_value()
  {
    const expected<void, int> e1(unexpect, 5);
    const expected<void, int> e2;
    CHECK(e1 != e2);
  }

  // x.has_value() && !y.has_value()
  {
    const expected<void, int> e1;
    const expected<void, int> e2(unexpect, 10);
    const expected<void, int> e3(unexpect, 5);
    CHECK(e1 != e2);
    CHECK(e1 != e3);
  }

  // !x.has_value() && !y.has_value()
  {
    const expected<void, int> e1(unexpect, 5);
    const expected<void, int> e2(unexpect, 10);
    const expected<void, int> e3(unexpect, 5);
    CHECK(e1 != e2);
    CHECK(e1 == e3);
  }
  return true;
}

static void test_void_equality_other_expected(void) {
  void_equality_other_expected();
  CONSTEXPR_TEST(void_equality_other_expected);
}

// template<class E2> friend constexpr bool operator==(const expected& x, const unexpected<E2>& e);
//
// https://wg21.link/P3379R0
static_assert(HasOperatorEqual<expected<void, EqualityComparable>, unexpected<int>>::value, "");
static_assert(HasOperatorEqual<expected<void, int>, unexpected<EqualityComparable>>::value, "");
static_assert(!HasOperatorEqual<expected<void, NonComparable>, unexpected<int>>::value, "");

TEST_CONSTEXPR20 bool void_equality_unexpected() {
  // x.has_value()
  {
    const expected<void, EqualityComparable> e1;
    unexpected<int> un2(10);
    unexpected<int> un3(5);
    CHECK(e1 != un2);
    CHECK(e1 != un3);
  }

  // !x.has_value()
  {
    const expected<void, EqualityComparable> e1(unexpect, 5);
    unexpected<int> un2(10);
    unexpected<int> un3(5);
    CHECK(e1 != un2);
    CHECK(e1 == un3);
  }
  return true;
}

static void test_void_equality_unexpected(void) {
  void_equality_unexpected();
  CONSTEXPR_TEST(void_equality_unexpected);
}

// constexpr void swap(expected& rhs) noexcept(see below);
//
// Constraints:
// is_swappable_v<E> is true and is_move_constructible_v<E> is true.
//
// Throws: Any exception thrown by the expressions in the Effects.
//
// Remarks: The exception specification is equivalent to:
// is_nothrow_move_constructible_v<E> && is_nothrow_swappable_v<E>.
//
// friend constexpr void swap(expected& x, expected& y) noexcept(noexcept(x.swap(y)));
namespace swap_test {
using ntd::detail::is_nothrow_swappable;
using ntd::detail::is_swappable;

template<class E, class = void> struct HasMemberSwap : std::false_type {};
template<class E> struct HasMemberSwap<E, decltype(std::declval<expected<void, E> &>().swap(std::declval<expected<void, E> &>()))> : std::true_type {};

template<class E>
struct MemberSwapNoexcept : std::integral_constant<bool, noexcept(std::declval<expected<void, E> &>().swap(std::declval<expected<void, E> &>()))> {};

// Test Constraints:
static_assert(HasMemberSwap<int>::value, "");
static_assert(is_swappable<expected<void, int>>::value, "");

// In a namespace of its own, so that GCC before 11 does not pick the deleted swap() for the
// dependent call in FreeSwap below.
namespace not_swappable {
struct NotSwappable {
  NotSwappable &operator=(const NotSwappable &) = delete;
};
void swap(NotSwappable &, NotSwappable &) = delete;
}  // namespace not_swappable
using not_swappable::NotSwappable;

// !is_swappable_v<E>
static_assert(!HasMemberSwap<NotSwappable>::value, "");
static_assert(!is_swappable<expected<void, NotSwappable>>::value, "");

struct NotMoveConstructible {
  NotMoveConstructible(NotMoveConstructible &&) = delete;
  TEST_CONSTEXPR20 friend void swap(NotMoveConstructible &, NotMoveConstructible &) {}
};

// !is_move_constructible_v<E>
static_assert(!HasMemberSwap<NotMoveConstructible>::value, "");
static_assert(!is_swappable<expected<void, NotMoveConstructible>>::value, "");

// Test noexcept
struct MoveMayThrow {
  MoveMayThrow(MoveMayThrow &&) noexcept(false);
  TEST_CONSTEXPR20 friend void swap(MoveMayThrow &, MoveMayThrow &) noexcept {}
};

static_assert(MemberSwapNoexcept<int>::value, "");
static_assert(is_nothrow_swappable<expected<void, int>>::value, "");

// !is_nothrow_move_constructible_v<E>
static_assert(!MemberSwapNoexcept<MoveMayThrow>::value, "");
static_assert(!is_nothrow_swappable<expected<void, MoveMayThrow>>::value, "");

struct SwapMayThrow {
  TEST_CONSTEXPR20 friend void swap(SwapMayThrow &, SwapMayThrow &) noexcept(false) {}
};

// !is_nothrow_swappable_v<E>
static_assert(!MemberSwapNoexcept<SwapMayThrow>::value, "");
static_assert(!is_nothrow_swappable<expected<void, SwapMayThrow>>::value, "");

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
    expected<void, int> x;
    expected<void, int> y;
    swapper(x, y);

    CHECK(x.has_value());
    CHECK(y.has_value());
  }

  // !this->has_value() && !rhs.has_value()
  {
    expected<void, ADLSwap> x(unexpect, 5);
    expected<void, ADLSwap> y(unexpect, 10);
    swapper(x, y);

    CHECK(!x.has_value());
    CHECK(x.error().i == 10);
    CHECK(x.error().adlSwapCalled);
    CHECK(!y.has_value());
    CHECK(y.error().i == 5);
    CHECK(y.error().adlSwapCalled);
  }

  // this->has_value() && !rhs.has_value()
  {
    Traced::state s{};
    expected<void, Traced> e1(in_place);
    expected<void, Traced> e2(unexpect, s, 10);

    swapper(e1, e2);

    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);
    CHECK(e2.has_value());

    CHECK(s.moveCtorCalled);
    CHECK(s.dtorCalled);
  }

  // !this->has_value() && rhs.has_value()
  {
    Traced::state s{};
    expected<void, Traced> e1(unexpect, s, 10);
    expected<void, Traced> e2(in_place);

    swapper(e1, e2);

    CHECK(e1.has_value());
    CHECK(!e2.has_value());
    CHECK(e2.error().data_ == 10);

    CHECK(s.moveCtorCalled);
    CHECK(s.dtorCalled);
  }

  // TailClobberer
  {
    expected<void, TailClobbererNonTrivialMove<1>> x(in_place);
    expected<void, TailClobbererNonTrivialMove<1>> y(unexpect);

    swapper(x, y);

    // The next line would fail if adjusting the "has value" flag happened
    // _before_ constructing the member object inside the `swap`.
    CHECK(!x.has_value());
    CHECK(y.has_value());
  }

  // CheckForInvalidWrites
  {
    {
      CheckForInvalidWrites<true, true> x(unexpect);
      CheckForInvalidWrites<true, true> y;

      swapper(x, y);

      CHECK(x.check());
      CHECK(y.check());
    }
    {
      CheckForInvalidWrites<false, true> x(unexpect);
      CheckForInvalidWrites<false, true> y;

      swapper(x, y);

      CHECK(x.check());
      CHECK(y.check());
    }
  }
}

#ifndef TEST_HAS_NO_EXCEPTIONS
template<class Swap> TEST_CONSTEXPR20 void testException(Swap swapper) {
  // !e1.has_value() && e2.has_value()
  {
    bool e1Destroyed = false;
    expected<void, ThrowOnMove> e1(unexpect, e1Destroyed);
    expected<void, ThrowOnMove> e2(in_place);
    try {
      swapper(e1, e2);
      TEST_FAIL();
    } catch (Except) {
      CHECK(!e1.has_value());
      CHECK(e2.has_value());
      CHECK(!e1Destroyed);
    }
  }

  // e1.has_value() && !e2.has_value()
  {
    bool e2Destroyed = false;
    expected<void, ThrowOnMove> e1(in_place);
    expected<void, ThrowOnMove> e2(unexpect, e2Destroyed);
    try {
      swapper(e1, e2);
      TEST_FAIL();
    } catch (Except) {
      CHECK(e1.has_value());
      CHECK(!e2.has_value());
      CHECK(!e2Destroyed);
    }
  }

  // TailClobberer
  {
    expected<void, TailClobbererNonTrivialMove<0, false, true>> x(in_place);
    expected<void, TailClobbererNonTrivialMove<0, false, true>> y(unexpect);
    try {
      swapper(x, y);
      TEST_FAIL();
    } catch (Except) {
      // This would fail if `TailClobbererNonTrivialMove<0, false, true>`
      // clobbered the flag before throwing the exception.
      CHECK(x.has_value());
      CHECK(!y.has_value());
    }
  }
}
#endif
}  // namespace swap_test

TEST_CONSTEXPR20 bool void_swap_member() {
  swap_test::test(swap_test::MemberSwap{});
  return true;
}

static void test_void_swap_member(void) {
  void_swap_member();
  CONSTEXPR_TEST(void_swap_member);
}

TEST_CONSTEXPR20 bool void_swap_free() {
  swap_test::test(swap_test::FreeSwap{});
  return true;
}

static void test_void_swap_free(void) {
  void_swap_free();
  CONSTEXPR_TEST(void_swap_free);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_void_swap_member_exceptions(void) {
  swap_test::testException(swap_test::MemberSwap{});
}

static void test_void_swap_free_exceptions(void) {
  swap_test::testException(swap_test::FreeSwap{});
}
#endif

}  // namespace

void run_void_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_void_ctor_default);
  RUN_TEST(test_void_ctor_copy);
  RUN_TEST(test_void_ctor_move);
  RUN_TEST(test_void_ctor_convert_copy);
  RUN_TEST(test_void_ctor_convert_move);
  RUN_TEST(test_void_ctor_inplace);
  RUN_TEST(test_void_ctor_unexpect);
  RUN_TEST(test_void_ctor_unexpect_init_list);
  RUN_TEST(test_void_ctor_unexpected_copy);
  RUN_TEST(test_void_ctor_unexpected_move);
  RUN_TEST(test_void_dtor);
  RUN_TEST(test_void_assign_copy);
  RUN_TEST(test_void_assign_move);
  RUN_TEST(test_void_assign_unexpected_copy);
  RUN_TEST(test_void_assign_unexpected_move);
  RUN_TEST(test_void_emplace);
  RUN_TEST(test_void_bool);
  RUN_TEST(test_void_deref);
  RUN_TEST(test_void_error);
  RUN_TEST(test_void_has_value);
  RUN_TEST(test_void_equality_other_expected);
  RUN_TEST(test_void_equality_unexpected);
  RUN_TEST(test_void_swap_member);
  RUN_TEST(test_void_swap_free);
#ifndef TEST_HAS_NO_EXCEPTIONS
  RUN_TEST(test_void_ctor_copy_exceptions);
  RUN_TEST(test_void_ctor_move_exceptions);
  RUN_TEST(test_void_ctor_convert_copy_exceptions);
  RUN_TEST(test_void_ctor_convert_move_exceptions);
  RUN_TEST(test_void_ctor_unexpect_exceptions);
  RUN_TEST(test_void_ctor_unexpect_init_list_exceptions);
  RUN_TEST(test_void_ctor_unexpected_copy_exceptions);
  RUN_TEST(test_void_ctor_unexpected_move_exceptions);
  RUN_TEST(test_void_assign_copy_exceptions);
  RUN_TEST(test_void_assign_move_exceptions);
  RUN_TEST(test_void_assign_unexpected_copy_exceptions);
  RUN_TEST(test_void_assign_unexpected_move_exceptions);
  RUN_TEST(test_void_swap_member_exceptions);
  RUN_TEST(test_void_swap_free_exceptions);
#endif
}
