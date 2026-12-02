//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/utilities/expected/types.h to C++11 and ntd::expected.

#pragma once

#include <ntd.h>

#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <utility>

#include <unity.h>

#if !defined(__cpp_exceptions)
#define TEST_HAS_NO_EXCEPTIONS
#endif

using ntd::expected;
using ntd::in_place;
using ntd::in_place_t;
using ntd::unexpect;
using ntd::unexpect_t;
using ntd::unexpected;

#define ASSERT_SAME_TYPE(...) static_assert(std::is_same<__VA_ARGS__>::value, #__VA_ARGS__)

// From C++20, where std::expected's tests run in constant evaluation too, so do these: CHECK
// fails to compile there, and fails the test at run time.
#if __cplusplus >= 202002L
#define TEST_CONSTEXPR20           constexpr
#define TEST_IS_CONSTANT_EVALUATED std::is_constant_evaluated()
#define CONSTEXPR_TEST(f)          static_assert(f(), #f)
#else
#define TEST_CONSTEXPR20
#define TEST_IS_CONSTANT_EVALUATED false
#define CONSTEXPR_TEST(f)
#endif

inline void check_failed(const char *expr, int line) {
  UNITY_TEST_FAIL(line, expr);
}

#define CHECK(cond) ((cond) ? static_cast<void>(0) : check_failed(#cond, __LINE__))

// Whether T can be copy-list-initialized from Args, which tells an explicit constructor from an implicit one.
template<class T> TEST_CONSTEXPR20 void conversion_test(T);

template<class T, class... Args> struct ImplicitlyConstructibleImpl {
  template<class U, class = decltype(conversion_test<U>({std::declval<Args>()...}))> static std::true_type test(int);
  template<class> static std::false_type test(...);
  using type = decltype(test<T>(0));
};
template<class T, class... Args> struct ImplicitlyConstructible : ImplicitlyConstructibleImpl<T, Args...>::type {};

template<class A, class B> TEST_CONSTEXPR20 bool range_equal(const A &a, const B &b) {
  auto i = a.begin();
  auto j = b.begin();
  for (; i != a.end() && j != b.end(); ++i, ++j) {
    if (!(*i == *j)) {
      return false;
    }
  }
  return i == a.end() && j == b.end();
}

// From libc++'s test/support/MoveOnly.h.
class MoveOnly {
  int data_;

public:
  TEST_CONSTEXPR20 MoveOnly(int data = 1) : data_(data) {}

  MoveOnly(const MoveOnly &) = delete;
  MoveOnly &operator=(const MoveOnly &) = delete;

  TEST_CONSTEXPR20 MoveOnly(MoveOnly &&x) noexcept : data_(x.data_) {
    x.data_ = 0;
  }
  TEST_CONSTEXPR20 MoveOnly &operator=(MoveOnly &&x) {
    data_ = x.data_;
    x.data_ = 0;
    return *this;
  }

  TEST_CONSTEXPR20 int get() const {
    return data_;
  }

  TEST_CONSTEXPR20 friend bool operator==(const MoveOnly &x, const MoveOnly &y) {
    return x.data_ == y.data_;
  }
  TEST_CONSTEXPR20 friend bool operator!=(const MoveOnly &x, const MoveOnly &y) {
    return x.data_ != y.data_;
  }
};

template<bool copyMoveNoexcept, bool convertNoexcept = true> struct TracedBase {
  struct state {
    bool copyCtorCalled = false;
    bool copyAssignCalled = false;
    bool moveCtorCalled = false;
    bool moveAssignCalled = false;
    bool dtorCalled = false;
  };

  state *state_ = nullptr;
  bool copiedFromInt = false;
  bool movedFromInt = false;
  bool copiedFromTmp = false;
  bool movedFromTmp = false;
  int data_;

  TEST_CONSTEXPR20 TracedBase(const int &ii) noexcept(convertNoexcept) : data_(ii) {
    copiedFromInt = true;
  }
  TEST_CONSTEXPR20 TracedBase(int &&ii) noexcept(convertNoexcept) : data_(ii) {
    movedFromInt = true;
  }
  TEST_CONSTEXPR20 TracedBase(state &s, int ii) noexcept : state_(&s), data_(ii) {}
  TEST_CONSTEXPR20 TracedBase(const TracedBase &other) noexcept(copyMoveNoexcept) : state_(other.state_), data_(other.data_) {
    if (state_) {
      state_->copyCtorCalled = true;
    } else {
      copiedFromTmp = true;
    }
  }
  TEST_CONSTEXPR20 TracedBase(TracedBase &&other) noexcept(copyMoveNoexcept) : state_(other.state_), data_(other.data_) {
    if (state_) {
      state_->moveCtorCalled = true;
    } else {
      movedFromTmp = true;
    }
  }
  TEST_CONSTEXPR20 TracedBase &operator=(const TracedBase &other) noexcept(copyMoveNoexcept) {
    data_ = other.data_;
    state_->copyAssignCalled = true;
    return *this;
  }
  TEST_CONSTEXPR20 TracedBase &operator=(TracedBase &&other) noexcept(copyMoveNoexcept) {
    data_ = other.data_;
    state_->moveAssignCalled = true;
    return *this;
  }
  TEST_CONSTEXPR20 ~TracedBase() {
    if (state_) {
      state_->dtorCalled = true;
    }
  }
};

using Traced = TracedBase<false>;
using TracedNoexcept = TracedBase<true>;

using MoveThrowConvNoexcept = TracedBase<false, true>;
using MoveNoexceptConvThrow = TracedBase<true, false>;
using BothMayThrow = TracedBase<false, false>;
using BothNoexcept = TracedBase<true, true>;

struct ADLSwap {
  int i;
  bool adlSwapCalled = false;
  TEST_CONSTEXPR20 ADLSwap(int ii) : i(ii) {}
  TEST_CONSTEXPR20 friend void swap(ADLSwap &x, ADLSwap &y) {
    std::swap(x.i, y.i);
    x.adlSwapCalled = true;
    y.adlSwapCalled = true;
  }
};

template<bool Noexcept> struct TrackedMove {
  int i;
  int numberOfMoves = 0;
  bool swapCalled = false;

  TEST_CONSTEXPR20 TrackedMove(int ii) : i(ii) {}
  TEST_CONSTEXPR20 TrackedMove(TrackedMove &&other) noexcept(Noexcept) : i(other.i), numberOfMoves(other.numberOfMoves), swapCalled(other.swapCalled) {
    ++numberOfMoves;
  }

  TEST_CONSTEXPR20 friend void swap(TrackedMove &x, TrackedMove &y) {
    std::swap(x.i, y.i);
    std::swap(x.numberOfMoves, y.numberOfMoves);
    x.swapCalled = true;
    y.swapCalled = true;
  }
};

#ifndef TEST_HAS_NO_EXCEPTIONS
struct Except {};

struct ThrowOnCopyConstruct {
  ThrowOnCopyConstruct() = default;
  ThrowOnCopyConstruct(const ThrowOnCopyConstruct &) {
    throw Except{};
  }
  ThrowOnCopyConstruct &operator=(const ThrowOnCopyConstruct &) = default;
};

struct ThrowOnMoveConstruct {
  ThrowOnMoveConstruct() = default;
  ThrowOnMoveConstruct(ThrowOnMoveConstruct &&) {
    throw Except{};
  }
  ThrowOnMoveConstruct &operator=(ThrowOnMoveConstruct &&) = default;
};

struct ThrowOnConvert {
  ThrowOnConvert() = default;
  ThrowOnConvert(const int &) {
    throw Except{};
  }
  ThrowOnConvert(int &&) {
    throw Except{};
  }
  TEST_CONSTEXPR20 ThrowOnConvert(const ThrowOnConvert &) noexcept(false) {}
  ThrowOnConvert &operator=(const ThrowOnConvert &) = default;
  TEST_CONSTEXPR20 ThrowOnConvert(ThrowOnConvert &&) noexcept(false) {}
  ThrowOnConvert &operator=(ThrowOnConvert &&) = default;
};

struct ThrowOnMove {
  bool *destroyed = nullptr;
  ThrowOnMove() = default;
  TEST_CONSTEXPR20 ThrowOnMove(bool &d) : destroyed(&d) {}
  ThrowOnMove(ThrowOnMove &&) {
    throw Except{};
  };
  ThrowOnMove &operator=(ThrowOnMove &&) = default;
  TEST_CONSTEXPR20 ~ThrowOnMove() {
    if (destroyed) {
      *destroyed = true;
    }
  }
};

#endif  // TEST_HAS_NO_EXCEPTIONS

struct MoveOnlyErrorType {
  TEST_CONSTEXPR20 MoveOnlyErrorType(int) {}
  TEST_CONSTEXPR20 MoveOnlyErrorType(MoveOnlyErrorType &&) {}
  TEST_CONSTEXPR20 MoveOnlyErrorType(const MoveOnlyErrorType &&) {}
  MoveOnlyErrorType(const MoveOnlyErrorType &) = delete;
  MoveOnlyErrorType &operator=(const MoveOnlyErrorType &) = delete;
};

// This type has one byte of tail padding where `std::expected` may put its
// "has value" flag. The constructor will clobber all bytes including the
// tail padding. With this type we can check that `std::expected` handles
// the case where the "has value" flag is an overlapping subobject correctly.
//
// See https://llvm.org/PR68552 for details.
template<int Constant> struct TailClobberer {
  TEST_CONSTEXPR20 TailClobberer() noexcept {
    if (!TEST_IS_CONSTANT_EVALUATED) {
      std::memset(static_cast<void *>(this), Constant, sizeof(*this));
    }
    // Always set `b` itself to `false` so that the comparison works.
    b = false;
  }
  TEST_CONSTEXPR20 TailClobberer(const TailClobberer &) : TailClobberer() {}
  TailClobberer(TailClobberer &&) = default;
  // Converts from `int`/`std::initializer_list<int>, used in some tests.
  TEST_CONSTEXPR20 TailClobberer(int) : TailClobberer() {}
  TEST_CONSTEXPR20 TailClobberer(std::initializer_list<int>) noexcept : TailClobberer() {}

  TEST_CONSTEXPR20 friend bool operator==(const TailClobberer &x, const TailClobberer &y) {
    return x.b == y.b;
  }
  TEST_CONSTEXPR20 friend bool operator!=(const TailClobberer &x, const TailClobberer &y) {
    return x.b != y.b;
  }

  TEST_CONSTEXPR20 friend void swap(TailClobberer &, TailClobberer &) {}

private:
  alignas(2) bool b;
};
static_assert(!std::is_trivially_copy_constructible<TailClobberer<0>>::value, "");
static_assert(std::is_trivially_move_constructible<TailClobberer<0>>::value, "");

template<bool Noexcept, bool ThrowOnMove> struct ThrowIf {
  TEST_CONSTEXPR20 static void check() {}
};
#ifndef TEST_HAS_NO_EXCEPTIONS
template<> struct ThrowIf<false, true> {
  static void check() {
    throw Except{};
  }
};
#endif

template<int Constant, bool Noexcept = true, bool ThrowOnMove = false> struct TailClobbererNonTrivialMove : TailClobberer<Constant> {
  using TailClobberer<Constant>::TailClobberer;
  TEST_CONSTEXPR20 TailClobbererNonTrivialMove(TailClobbererNonTrivialMove &&) noexcept(Noexcept) : TailClobberer<Constant>() {
    ThrowIf<Noexcept, ThrowOnMove>::check();
  }
};
static_assert(!std::is_trivially_copy_constructible<TailClobbererNonTrivialMove<0>>::value, "");
static_assert(std::is_move_constructible<TailClobbererNonTrivialMove<0>>::value, "");
static_assert(!std::is_trivially_move_constructible<TailClobbererNonTrivialMove<0>>::value, "");
static_assert(std::is_nothrow_move_constructible<TailClobbererNonTrivialMove<0, true>>::value, "");
static_assert(!std::is_nothrow_move_constructible<TailClobbererNonTrivialMove<0, false>>::value, "");

// The `CheckForInvalidWrites` class recreates situations where other objects
// may be placed into a `std::expected`'s tail padding (see https://llvm.org/PR70494).
// With a template parameter `WithPaddedExpected` two cases can be tested:
//
// 1. The `std::expected<T, E>` itself has padding, because `T`/`E` _don't_
//    have tail padding.
//
// 2. There is tail padding in the union of `T` and `E` which means the
//    "has value" flag can be put into this tail padding.
//
// See libc++'s types.h for the layouts.

struct BoolWithPadding {
  TEST_CONSTEXPR20 explicit BoolWithPadding() noexcept : BoolWithPadding(false) {}
  TEST_CONSTEXPR20 BoolWithPadding(bool val) noexcept {
    if (!TEST_IS_CONSTANT_EVALUATED) {
      std::memset(static_cast<void *>(this), 0, sizeof(*this));
    }
    val_ = val;
  }
  TEST_CONSTEXPR20 BoolWithPadding(const BoolWithPadding &other) noexcept : BoolWithPadding(other.val_) {}
  TEST_CONSTEXPR20 BoolWithPadding &operator=(const BoolWithPadding &other) noexcept {
    val_ = other.val_;
    return *this;
  }
  // The previous data layout of libc++'s `expected` required `T` to be
  // trivially move constructible to employ the `[[no_unique_address]]`
  // optimization. To trigger bugs with the old implementation, make
  // `BoolWithPadding` trivially move constructible.
  BoolWithPadding(BoolWithPadding &&) = default;

private:
  alignas(8) bool val_;
};

struct IntWithoutPadding {
  TEST_CONSTEXPR20 explicit IntWithoutPadding() noexcept : IntWithoutPadding(0) {}
  TEST_CONSTEXPR20 IntWithoutPadding(int val) noexcept {
    if (!TEST_IS_CONSTANT_EVALUATED) {
      std::memset(static_cast<void *>(this), 0, sizeof(*this));
    }
    val_ = val;
  }
  TEST_CONSTEXPR20 IntWithoutPadding(const IntWithoutPadding &other) noexcept : IntWithoutPadding(other.val_) {}
  TEST_CONSTEXPR20 IntWithoutPadding &operator=(const IntWithoutPadding &other) noexcept {
    val_ = other.val_;
    return *this;
  }
  // See comment on `BoolWithPadding`.
  IntWithoutPadding(IntWithoutPadding &&) = default;

private:
  int val_;
};

template<bool WithPaddedExpected, bool ExpectedVoid> struct CheckForInvalidWritesBaseImpl;
template<> struct CheckForInvalidWritesBaseImpl<true, false> {
  using type = expected<IntWithoutPadding, bool>;
};
template<> struct CheckForInvalidWritesBaseImpl<false, false> {
  using type = expected<BoolWithPadding, bool>;
};
template<> struct CheckForInvalidWritesBaseImpl<true, true> {
  using type = expected<void, IntWithoutPadding>;
};
template<> struct CheckForInvalidWritesBaseImpl<false, true> {
  using type = expected<void, BoolWithPadding>;
};

template<bool WithPaddedExpected, bool ExpectedVoid>
using CheckForInvalidWritesBase = typename CheckForInvalidWritesBaseImpl<WithPaddedExpected, ExpectedVoid>::type;

template<bool WithPaddedExpected, bool ExpectedVoid = false> struct CheckForInvalidWrites : public CheckForInvalidWritesBase<WithPaddedExpected, ExpectedVoid> {
  CheckForInvalidWrites() = default;
  TEST_CONSTEXPR20 CheckForInvalidWrites(unexpect_t) : CheckForInvalidWritesBase<WithPaddedExpected, ExpectedVoid>(unexpect) {}

  TEST_CONSTEXPR20 CheckForInvalidWrites &operator=(const CheckForInvalidWrites &other) {
    CheckForInvalidWritesBase<WithPaddedExpected, ExpectedVoid>::operator=(other);
    return *this;
  }

  TEST_CONSTEXPR20 CheckForInvalidWrites &operator=(CheckForInvalidWrites &&other) {
    CheckForInvalidWritesBase<WithPaddedExpected, ExpectedVoid>::operator=(std::move(other));
    return *this;
  }

  using CheckForInvalidWritesBase<WithPaddedExpected, ExpectedVoid>::operator=;

  const bool please_dont_overwrite_me[7] = {true, true, true, true, true, true, true};

  TEST_CONSTEXPR20 bool check() {
    for (bool i : please_dont_overwrite_me) {
      if (!i) {
        return false;
      }
    }
    return true;
  }
};
