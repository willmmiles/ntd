//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/utilities/expected/expected.expected/assign.

#include "types.h"

namespace {

template<class T, class... Args> struct CanEmplaceImpl {
  template<class U, class = decltype(std::declval<U &>().emplace(std::declval<Args>()...))> static std::true_type test(int);
  template<class> static std::false_type test(...);
  using type = decltype(test<T>(0));
};
template<class T, class... Args> struct CanEmplace : CanEmplaceImpl<T, Args...>::type {};

template<bool moveNoexcept, bool convertNoexcept> struct MaybeNoexcept {
  explicit MaybeNoexcept(int) noexcept(convertNoexcept);
  MaybeNoexcept(MaybeNoexcept &&) noexcept(moveNoexcept);
  MaybeNoexcept &operator=(MaybeNoexcept &&) = default;
  MaybeNoexcept &operator=(int);
};

// constexpr expected& operator=(const expected& rhs);
//
// Effects:
// - If this->has_value() && rhs.has_value() is true, equivalent to val = *rhs.
// - Otherwise, if this->has_value() is true, equivalent to:
//  reinit-expected(unex, val, rhs.error())
// - Otherwise, if rhs.has_value() is true, equivalent to:
//  reinit-expected(val, unex, *rhs)
// - Otherwise, equivalent to unex = rhs.error().
//
// - Then, if no exception was thrown, equivalent to: has_val = rhs.has_value(); return *this;
//
// Returns: *this.
//
// Remarks: This operator is defined as deleted unless:
// - is_copy_assignable_v<T> is true and
// - is_copy_constructible_v<T> is true and
// - is_copy_assignable_v<E> is true and
// - is_copy_constructible_v<E> is true and
// - is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E> is true.
namespace assign_copy {
struct NotCopyConstructible {
  NotCopyConstructible(const NotCopyConstructible &) = delete;
  NotCopyConstructible &operator=(const NotCopyConstructible &) = default;
};

struct NotCopyAssignable {
  NotCopyAssignable(const NotCopyAssignable &) = default;
  NotCopyAssignable &operator=(const NotCopyAssignable &) = delete;
};

struct MoveMayThrow {
  MoveMayThrow(MoveMayThrow const &) = default;
  MoveMayThrow &operator=(const MoveMayThrow &) = default;
  TEST_CONSTEXPR20 MoveMayThrow(MoveMayThrow &&) noexcept(false) {}
  TEST_CONSTEXPR20 MoveMayThrow &operator=(MoveMayThrow &&) noexcept(false) {
    return *this;
  }
};

// Test constraints
static_assert(std::is_copy_assignable<expected<int, int>>::value, "");

// !is_copy_assignable_v<T>
static_assert(!std::is_copy_assignable<expected<NotCopyAssignable, int>>::value, "");

// !is_copy_constructible_v<T>
static_assert(!std::is_copy_assignable<expected<NotCopyConstructible, int>>::value, "");

// !is_copy_assignable_v<E>
static_assert(!std::is_copy_assignable<expected<int, NotCopyAssignable>>::value, "");

// !is_copy_constructible_v<E>
static_assert(!std::is_copy_assignable<expected<int, NotCopyConstructible>>::value, "");

// !is_nothrow_move_constructible_v<T> && is_nothrow_move_constructible_v<E>
static_assert(std::is_copy_assignable<expected<MoveMayThrow, int>>::value, "");

// is_nothrow_move_constructible_v<T> && !is_nothrow_move_constructible_v<E>
static_assert(std::is_copy_assignable<expected<int, MoveMayThrow>>::value, "");

// !is_nothrow_move_constructible_v<T> && !is_nothrow_move_constructible_v<E>
static_assert(!std::is_copy_assignable<expected<MoveMayThrow, MoveMayThrow>>::value, "");
}  // namespace assign_copy

TEST_CONSTEXPR20 bool expected_assign_copy() {
  using namespace assign_copy;
  // If this->has_value() && rhs.has_value() is true, equivalent to val = *rhs.
  {
    Traced::state oldState{};
    Traced::state newState{};
    expected<Traced, int> e1(in_place, oldState, 5);
    const expected<Traced, int> e2(in_place, newState, 10);
    ASSERT_SAME_TYPE(decltype(e1 = e2), expected<Traced, int> &);
    auto &x = (e1 = e2);
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);
    CHECK(oldState.copyAssignCalled);
  }

  // - Otherwise, if this->has_value() is true, equivalent to:
  // reinit-expected(unex, val, rhs.error())
  //  E move is not noexcept
  //  In this case, it should call the branch
  //
  //  U tmp(std::move(oldval));
  //  destroy_at(addressof(oldval));
  //  try {
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  //  } catch (...) {
  //    construct_at(addressof(oldval), std::move(tmp));
  //    throw;
  //  }
  //
  {
    TracedNoexcept::state oldState{};
    Traced::state newState{};
    expected<TracedNoexcept, Traced> e1(in_place, oldState, 5);
    const expected<TracedNoexcept, Traced> e2(unexpect, newState, 10);

    ASSERT_SAME_TYPE(decltype(e1 = e2), expected<TracedNoexcept, Traced> &);
    auto &x = (e1 = e2);
    CHECK(&x == &e1);

    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);

    CHECK(!oldState.copyAssignCalled);
    CHECK(oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!oldState.copyCtorCalled);
    CHECK(newState.copyCtorCalled);
    CHECK(!newState.moveCtorCalled);
    CHECK(!newState.dtorCalled);
  }

  // - Otherwise, if this->has_value() is true, equivalent to:
  // reinit-expected(unex, val, rhs.error())
  //  E move is noexcept
  //  In this case, it should call the branch
  //
  //  destroy_at(addressof(oldval));
  //  construct_at(addressof(newval), std::forward<Args>(args)...);
  //
  {
    Traced::state oldState{};
    TracedNoexcept::state newState{};
    expected<Traced, TracedNoexcept> e1(in_place, oldState, 5);
    const expected<Traced, TracedNoexcept> e2(unexpect, newState, 10);

    ASSERT_SAME_TYPE(decltype(e1 = e2), expected<Traced, TracedNoexcept> &);
    auto &x = (e1 = e2);
    CHECK(&x == &e1);

    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);

    CHECK(!oldState.copyAssignCalled);
    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!oldState.copyCtorCalled);
    CHECK(newState.copyCtorCalled);
    CHECK(!newState.moveCtorCalled);
    CHECK(!newState.dtorCalled);
  }

  // - Otherwise, if rhs.has_value() is true, equivalent to:
  // reinit-expected(val, unex, *rhs)
  //  T move is not noexcept
  //  In this case, it should call the branch
  //
  //  U tmp(std::move(oldval));
  //  destroy_at(addressof(oldval));
  //  try {
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  //  } catch (...) {
  //    construct_at(addressof(oldval), std::move(tmp));
  //    throw;
  //  }
  //
  {
    TracedNoexcept::state oldState{};
    Traced::state newState{};
    expected<Traced, TracedNoexcept> e1(unexpect, oldState, 5);
    const expected<Traced, TracedNoexcept> e2(in_place, newState, 10);

    ASSERT_SAME_TYPE(decltype(e1 = e2), expected<Traced, TracedNoexcept> &);
    auto &x = (e1 = e2);
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);

    CHECK(!oldState.copyAssignCalled);
    CHECK(oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!oldState.copyCtorCalled);
    CHECK(newState.copyCtorCalled);
    CHECK(!newState.moveCtorCalled);
    CHECK(!newState.dtorCalled);
  }

  // - Otherwise, if rhs.has_value() is true, equivalent to:
  // reinit-expected(val, unex, *rhs)
  //  T move is noexcept
  //  In this case, it should call the branch
  //
  //  destroy_at(addressof(oldval));
  //  construct_at(addressof(newval), std::forward<Args>(args)...);
  //
  {
    Traced::state oldState{};
    TracedNoexcept::state newState{};
    expected<TracedNoexcept, Traced> e1(unexpect, oldState, 5);
    const expected<TracedNoexcept, Traced> e2(in_place, newState, 10);

    ASSERT_SAME_TYPE(decltype(e1 = e2), expected<TracedNoexcept, Traced> &);
    auto &x = (e1 = e2);
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);

    CHECK(!oldState.copyAssignCalled);
    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!oldState.copyCtorCalled);
    CHECK(newState.copyCtorCalled);
    CHECK(!newState.moveCtorCalled);
    CHECK(!newState.dtorCalled);
  }

  // Otherwise, equivalent to unex = rhs.error().
  {
    Traced::state oldState{};
    Traced::state newState{};
    expected<int, Traced> e1(unexpect, oldState, 5);
    const expected<int, Traced> e2(unexpect, newState, 10);
    ASSERT_SAME_TYPE(decltype(e1 = e2), expected<int, Traced> &);
    auto &x = (e1 = e2);
    CHECK(&x == &e1);

    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);
    CHECK(oldState.copyAssignCalled);
  }

  // CheckForInvalidWrites
  {
    {
      CheckForInvalidWrites<true> e1(unexpect);
      CheckForInvalidWrites<true> e2;

      e1 = e2;

      CHECK(e1.check());
      CHECK(e2.check());
    }
    {
      CheckForInvalidWrites<false> e1(unexpect);
      CheckForInvalidWrites<false> e2;

      e1 = e2;

      CHECK(e1.check());
      CHECK(e2.check());
    }
  }
  return true;
}

static void test_expected_assign_copy(void) {
  expected_assign_copy();
  CONSTEXPR_TEST(expected_assign_copy);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_assign_copy_exceptions(void) {
  struct ThrowOnCopyMoveMayThrow {
    ThrowOnCopyMoveMayThrow() = default;
    ThrowOnCopyMoveMayThrow(const ThrowOnCopyMoveMayThrow &) {
      throw Except{};
    };
    ThrowOnCopyMoveMayThrow &operator=(const ThrowOnCopyMoveMayThrow &) = default;
    TEST_CONSTEXPR20 ThrowOnCopyMoveMayThrow(ThrowOnCopyMoveMayThrow &&) noexcept(false) {}
  };

  // assign value throw on copy
  {
    expected<ThrowOnCopyMoveMayThrow, int> e1(unexpect, 5);
    const expected<ThrowOnCopyMoveMayThrow, int> e2(in_place);
    try {
      e1 = e2;
      TEST_FAIL();
    } catch (Except) {
      CHECK(!e1.has_value());
      CHECK(e1.error() == 5);
    }
  }

  // assign error throw on copy
  {
    expected<int, ThrowOnCopyMoveMayThrow> e1(5);
    const expected<int, ThrowOnCopyMoveMayThrow> e2(unexpect);
    try {
      e1 = e2;
      TEST_FAIL();
    } catch (Except) {
      CHECK(e1.has_value());
      CHECK(*e1 == 5);
    }
  }
}
#endif

// constexpr expected& operator=(expected&& rhs) noexcept(see below);
//
// Constraints:
// - is_move_constructible_v<T> is true and
// - is_move_assignable_v<T> is true and
// - is_move_constructible_v<E> is true and
// - is_move_assignable_v<E> is true and
// - is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E> is true.
//
// Effects:
// - If this->has_value() && rhs.has_value() is true, equivalent to val = std::move(*rhs).
// - Otherwise, if this->has_value() is true, equivalent to:
//   reinit-expected(unex, val, std::move(rhs.error()))
// - Otherwise, if rhs.has_value() is true, equivalent to:
//   reinit-expected(val, unex, std::move(*rhs))
// - Otherwise, equivalent to unex = std::move(rhs.error()).
// - Then, if no exception was thrown, equivalent to: has_val = rhs.has_value(); return *this;
//
// Returns: *this.
//
// Remarks: The exception specification is equivalent to:
// is_nothrow_move_assignable_v<T> && is_nothrow_move_constructible_v<T> &&
// is_nothrow_move_assignable_v<E> && is_nothrow_move_constructible_v<E>
namespace assign_move {
struct NotMoveConstructible {
  NotMoveConstructible(NotMoveConstructible &&) = delete;
  NotMoveConstructible &operator=(NotMoveConstructible &&) = default;
};

struct NotMoveAssignable {
  NotMoveAssignable(NotMoveAssignable &&) = default;
  NotMoveAssignable &operator=(NotMoveAssignable &&) = delete;
};

struct MoveCtorMayThrow {
  TEST_CONSTEXPR20 MoveCtorMayThrow(MoveCtorMayThrow &&) noexcept(false) {}
  MoveCtorMayThrow &operator=(MoveCtorMayThrow &&) noexcept = default;
};

// Test constraints
static_assert(std::is_move_assignable<expected<int, int>>::value, "");

// !is_move_assignable_v<T>
static_assert(!std::is_move_assignable<expected<NotMoveAssignable, int>>::value, "");

// !is_move_constructible_v<T>
static_assert(!std::is_move_assignable<expected<NotMoveConstructible, int>>::value, "");

// !is_move_assignable_v<E>
static_assert(!std::is_move_assignable<expected<int, NotMoveAssignable>>::value, "");

// !is_move_constructible_v<E>
static_assert(!std::is_move_assignable<expected<int, NotMoveConstructible>>::value, "");

// !is_nothrow_move_constructible_v<T> && is_nothrow_move_constructible_v<E>
static_assert(std::is_move_assignable<expected<MoveCtorMayThrow, int>>::value, "");

// is_nothrow_move_constructible_v<T> && !is_nothrow_move_constructible_v<E>
static_assert(std::is_move_assignable<expected<int, MoveCtorMayThrow>>::value, "");

// !is_nothrow_move_constructible_v<T> && !is_nothrow_move_constructible_v<E>
static_assert(!std::is_move_assignable<expected<MoveCtorMayThrow, MoveCtorMayThrow>>::value, "");

struct MoveAssignMayThrow {
  MoveAssignMayThrow(MoveAssignMayThrow &&) noexcept = default;
  TEST_CONSTEXPR20 MoveAssignMayThrow &operator=(MoveAssignMayThrow &&) noexcept(false) {
    return *this;
  }
};

// Test noexcept
static_assert(std::is_nothrow_move_assignable<expected<int, int>>::value, "");

// !is_nothrow_move_assignable_v<T>
static_assert(!std::is_nothrow_move_assignable<expected<MoveAssignMayThrow, int>>::value, "");

// !is_nothrow_move_constructible_v<T>
static_assert(!std::is_nothrow_move_assignable<expected<MoveCtorMayThrow, int>>::value, "");

// !is_nothrow_move_assignable_v<E>
static_assert(!std::is_nothrow_move_assignable<expected<int, MoveAssignMayThrow>>::value, "");

// !is_nothrow_move_constructible_v<E>
static_assert(!std::is_nothrow_move_assignable<expected<int, MoveCtorMayThrow>>::value, "");
}  // namespace assign_move

TEST_CONSTEXPR20 bool expected_assign_move() {
  // If this->has_value() && rhs.has_value() is true, equivalent to val = std::move(*rhs).
  {
    Traced::state oldState{};
    Traced::state newState{};
    expected<Traced, int> e1(in_place, oldState, 5);
    expected<Traced, int> e2(in_place, newState, 10);
    ASSERT_SAME_TYPE(decltype(e1 = std::move(e2)), expected<Traced, int> &);
    auto &x = (e1 = std::move(e2));
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);
    CHECK(oldState.moveAssignCalled);
  }

  // - Otherwise, if this->has_value() is true, equivalent to:
  // reinit-expected(unex, val, rhs.error())
  //  E move is not noexcept
  //  In this case, it should call the branch
  //
  //  U tmp(std::move(oldval));
  //  destroy_at(addressof(oldval));
  //  try {
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  //  } catch (...) {
  //    construct_at(addressof(oldval), std::move(tmp));
  //    throw;
  //  }
  //
  {
    TracedNoexcept::state oldState{};
    Traced::state newState{};
    expected<TracedNoexcept, Traced> e1(in_place, oldState, 5);
    expected<TracedNoexcept, Traced> e2(unexpect, newState, 10);

    ASSERT_SAME_TYPE(decltype(e1 = std::move(e2)), expected<TracedNoexcept, Traced> &);
    auto &x = (e1 = std::move(e2));
    CHECK(&x == &e1);

    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);

    CHECK(!oldState.moveAssignCalled);
    CHECK(oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!oldState.copyCtorCalled);
    CHECK(!newState.copyCtorCalled);
    CHECK(newState.moveCtorCalled);
    CHECK(!newState.dtorCalled);
  }

  // - Otherwise, if this->has_value() is true, equivalent to:
  // reinit-expected(unex, val, rhs.error())
  //  E move is noexcept
  //  In this case, it should call the branch
  //
  //  destroy_at(addressof(oldval));
  //  construct_at(addressof(newval), std::forward<Args>(args)...);
  //
  {
    Traced::state oldState{};
    TracedNoexcept::state newState{};
    expected<Traced, TracedNoexcept> e1(in_place, oldState, 5);
    expected<Traced, TracedNoexcept> e2(unexpect, newState, 10);

    ASSERT_SAME_TYPE(decltype(e1 = std::move(e2)), expected<Traced, TracedNoexcept> &);
    auto &x = (e1 = std::move(e2));
    CHECK(&x == &e1);

    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);

    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!oldState.copyCtorCalled);
    CHECK(!newState.copyCtorCalled);
    CHECK(newState.moveCtorCalled);
    CHECK(!newState.dtorCalled);
  }

  // - Otherwise, if rhs.has_value() is true, equivalent to:
  // reinit-expected(val, unex, *rhs)
  //  T move is not noexcept
  //  In this case, it should call the branch
  //
  //  U tmp(std::move(oldval));
  //  destroy_at(addressof(oldval));
  //  try {
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  //  } catch (...) {
  //    construct_at(addressof(oldval), std::move(tmp));
  //    throw;
  //  }
  //
  {
    TracedNoexcept::state oldState{};
    Traced::state newState{};
    expected<Traced, TracedNoexcept> e1(unexpect, oldState, 5);
    expected<Traced, TracedNoexcept> e2(in_place, newState, 10);

    ASSERT_SAME_TYPE(decltype(e1 = std::move(e2)), expected<Traced, TracedNoexcept> &);
    auto &x = (e1 = std::move(e2));
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);

    CHECK(oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!oldState.copyCtorCalled);
    CHECK(!newState.copyCtorCalled);
    CHECK(newState.moveCtorCalled);
    CHECK(!newState.dtorCalled);
  }

  // - Otherwise, if rhs.has_value() is true, equivalent to:
  // reinit-expected(val, unex, *rhs)
  //  T move is noexcept
  //  In this case, it should call the branch
  //
  //  destroy_at(addressof(oldval));
  //  construct_at(addressof(newval), std::forward<Args>(args)...);
  //
  {
    Traced::state oldState{};
    TracedNoexcept::state newState{};
    expected<TracedNoexcept, Traced> e1(unexpect, oldState, 5);
    expected<TracedNoexcept, Traced> e2(in_place, newState, 10);

    ASSERT_SAME_TYPE(decltype(e1 = std::move(e2)), expected<TracedNoexcept, Traced> &);
    auto &x = (e1 = std::move(e2));
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);

    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!oldState.copyCtorCalled);
    CHECK(!newState.copyCtorCalled);
    CHECK(newState.moveCtorCalled);
    CHECK(!newState.dtorCalled);
  }

  // Otherwise, equivalent to unex = rhs.error().
  {
    Traced::state oldState{};
    Traced::state newState{};
    expected<int, Traced> e1(unexpect, oldState, 5);
    expected<int, Traced> e2(unexpect, newState, 10);
    ASSERT_SAME_TYPE(decltype(e1 = std::move(e2)), expected<int, Traced> &);
    auto &x = (e1 = std::move(e2));
    CHECK(&x == &e1);

    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);
    CHECK(oldState.moveAssignCalled);
  }

  // CheckForInvalidWrites
  {
    {
      CheckForInvalidWrites<true> e1(unexpect);
      CheckForInvalidWrites<true> e2;

      e1 = std::move(e2);

      CHECK(e1.check());
      CHECK(e2.check());
    }
    {
      CheckForInvalidWrites<false> e1(unexpect);
      CheckForInvalidWrites<false> e2;

      e1 = std::move(e2);

      CHECK(e1.check());
      CHECK(e2.check());
    }
  }
  return true;
}

static void test_expected_assign_move(void) {
  expected_assign_move();
  CONSTEXPR_TEST(expected_assign_move);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_assign_move_exceptions(void) {
  // assign value throw on move
  {
    expected<ThrowOnMoveConstruct, int> e1(unexpect, 5);
    expected<ThrowOnMoveConstruct, int> e2(in_place);
    try {
      e1 = std::move(e2);
      TEST_FAIL();
    } catch (Except) {
      CHECK(!e1.has_value());
      CHECK(e1.error() == 5);
    }
  }

  // assign error throw on move
  {
    expected<int, ThrowOnMoveConstruct> e1(5);
    expected<int, ThrowOnMoveConstruct> e2(unexpect);
    try {
      e1 = std::move(e2);
      TEST_FAIL();
    } catch (Except) {
      CHECK(e1.has_value());
      CHECK(*e1 == 5);
    }
  }
}
#endif

//  template<class U = T>
//   constexpr expected& operator=(U&& v);
//
// Constraints:
// - is_same_v<expected, remove_cvref_t<U>> is false; and
// - remove_cvref_t<U> is not a specialization of unexpected; and
// - is_constructible_v<T, U> is true; and
// - is_assignable_v<T&, U> is true; and
// - is_nothrow_constructible_v<T, U> || is_nothrow_move_constructible_v<T> ||
//   is_nothrow_move_constructible_v<E> is true.
//
// Effects:
// - If has_value() is true, equivalent to: val = std::forward<U>(v);
// - Otherwise, equivalent to:
//   reinit-expected(val, unex, std::forward<U>(v));
//   has_val = true;
// - Returns: *this.
namespace assign_u {
// Test constraints
static_assert(std::is_assignable<expected<int, int> &, int>::value, "");

// is_same_v<expected, remove_cvref_t<U>>
// it is true because it covered by the copy assignment
static_assert(std::is_assignable<expected<int, int> &, expected<int, int>>::value, "");

// remove_cvref_t<U> is a specialization of unexpected
// it is true because it covered the unexpected overload
static_assert(std::is_assignable<expected<int, int> &, unexpected<int>>::value, "");

// !is_constructible_v<T, U>
struct NoCtorFromInt {
  NoCtorFromInt(int) = delete;
  NoCtorFromInt &operator=(int);
};
static_assert(!std::is_assignable<expected<NoCtorFromInt, int> &, int>::value, "");

// !is_assignable_v<T&, U>
struct NoAssignFromInt {
  explicit NoAssignFromInt(int);
  NoAssignFromInt &operator=(int) = delete;
};
static_assert(!std::is_assignable<expected<NoAssignFromInt, int> &, int>::value, "");

// !is_nothrow_constructible_v<T, U> && !is_nothrow_move_constructible_v<T> &&
// is_nothrow_move_constructible_v<E>
static_assert(std::is_assignable<expected<MaybeNoexcept<false, false>, int> &, int>::value, "");

// is_nothrow_constructible_v<T, U> && !is_nothrow_move_constructible_v<T> &&
// !is_nothrow_move_constructible_v<E>
static_assert(std::is_assignable<expected<MaybeNoexcept<false, true>, MaybeNoexcept<false, false>> &, int>::value, "");

// !is_nothrow_constructible_v<T, U> && is_nothrow_move_constructible_v<T> &&
// !is_nothrow_move_constructible_v<E>
static_assert(std::is_assignable<expected<MaybeNoexcept<true, false>, MaybeNoexcept<false, false>> &, int>::value, "");

// !is_nothrow_constructible_v<T, U> && !is_nothrow_move_constructible_v<T> &&
// !is_nothrow_move_constructible_v<E>
static_assert(!std::is_assignable<expected<MaybeNoexcept<false, false>, MaybeNoexcept<false, false>> &, int>::value, "");

struct Bar {
  int i;
  int j;
  TEST_CONSTEXPR20 Bar(int ii, int jj) : i(ii), j(jj) {}
};

struct MoveOnlyMulti {
  bool used_move1 = false;
  bool used_move2 = false;

  MoveOnlyMulti() = default;
  MoveOnlyMulti(const MoveOnlyMulti &) = delete;
  MoveOnlyMulti &operator=(const MoveOnlyMulti &) = delete;
  TEST_CONSTEXPR20 MoveOnlyMulti &operator=(MoveOnlyMulti &&) {
    used_move1 = true;
    return *this;
  }
  TEST_CONSTEXPR20 MoveOnlyMulti &operator=(const MoveOnlyMulti &&) {
    used_move2 = true;
    return *this;
  };
  TEST_CONSTEXPR20 MoveOnlyMulti(MoveOnlyMulti &&) : used_move1(true) {}
  TEST_CONSTEXPR20 MoveOnlyMulti(const MoveOnlyMulti &&) : used_move2(true) {}
};
}  // namespace assign_u

TEST_CONSTEXPR20 bool expected_assign_u() {
  using namespace assign_u;
  // If has_value() is true, equivalent to: val = std::forward<U>(v);
  // Copy
  {
    Traced::state oldState{};
    Traced::state newState{};
    expected<Traced, int> e1(in_place, oldState, 5);
    Traced u(newState, 10);
    ASSERT_SAME_TYPE(decltype(e1 = u), expected<Traced, int> &);
    auto &x = (e1 = u);
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);
    CHECK(oldState.copyAssignCalled);
  }

  // If has_value() is true, equivalent to: val = std::forward<U>(v);
  // Move
  {
    Traced::state oldState{};
    Traced::state newState{};
    expected<Traced, int> e1(in_place, oldState, 5);
    Traced u(newState, 10);
    ASSERT_SAME_TYPE(decltype(e1 = std::move(u)), expected<Traced, int> &);
    auto &x = (e1 = std::move(u));
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);
    CHECK(oldState.moveAssignCalled);
  }

  // Otherwise, equivalent to:
  //   reinit-expected(val, unex, std::forward<U>(v));
  // is_nothrow_constructible_v<T, U> && !is_nothrow_move_constructible_v<T> &&
  // !is_nothrow_move_constructible_v<E>
  // copy
  //
  //  In this case, it should call the branch
  //    destroy_at(addressof(oldval));
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  {
    BothMayThrow::state oldState{};
    expected<MoveThrowConvNoexcept, BothMayThrow> e1(unexpect, oldState, 5);
    const int i = 10;
    ASSERT_SAME_TYPE(decltype(e1 = i), expected<MoveThrowConvNoexcept, BothMayThrow> &);
    auto &x = (e1 = i);
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);

    CHECK(!oldState.copyCtorCalled);
    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(e1->copiedFromInt);
  }

  // Otherwise, equivalent to:
  //   reinit-expected(val, unex, std::forward<U>(v));
  // is_nothrow_constructible_v<T, U> && !is_nothrow_move_constructible_v<T> &&
  // !is_nothrow_move_constructible_v<E>
  // move
  //
  //  In this case, it should call the branch
  //    destroy_at(addressof(oldval));
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  {
    BothMayThrow::state oldState{};
    expected<MoveThrowConvNoexcept, BothMayThrow> e1(unexpect, oldState, 5);
    ASSERT_SAME_TYPE(decltype(e1 = 10), expected<MoveThrowConvNoexcept, BothMayThrow> &);
    auto &x = (e1 = 10);
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);

    CHECK(!oldState.copyCtorCalled);
    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(e1->movedFromInt);
  }

  // Otherwise, equivalent to:
  //   reinit-expected(val, unex, std::forward<U>(v));
  // !is_nothrow_constructible_v<T, U> && is_nothrow_move_constructible_v<T> &&
  // !is_nothrow_move_constructible_v<E>
  // copy
  //
  //  In this case, it should call the branch
  //  T tmp(std::forward<Args>(args)...);
  //  destroy_at(addressof(oldval));
  //  construct_at(addressof(newval), std::move(tmp));
  {
    BothMayThrow::state oldState{};
    expected<MoveNoexceptConvThrow, BothMayThrow> e1(unexpect, oldState, 5);
    const int i = 10;
    ASSERT_SAME_TYPE(decltype(e1 = i), expected<MoveNoexceptConvThrow, BothMayThrow> &);
    auto &x = (e1 = i);
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);

    CHECK(!oldState.copyCtorCalled);
    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!e1->copiedFromInt);
    CHECK(e1->movedFromTmp);
  }

  // Otherwise, equivalent to:
  //   reinit-expected(val, unex, std::forward<U>(v));
  // !is_nothrow_constructible_v<T, U> && is_nothrow_move_constructible_v<T> &&
  // !is_nothrow_move_constructible_v<E>
  // move
  //
  //  In this case, it should call the branch
  //  T tmp(std::forward<Args>(args)...);
  //  destroy_at(addressof(oldval));
  //  construct_at(addressof(newval), std::move(tmp));
  {
    BothMayThrow::state oldState{};
    expected<MoveNoexceptConvThrow, BothMayThrow> e1(unexpect, oldState, 5);
    ASSERT_SAME_TYPE(decltype(e1 = 10), expected<MoveNoexceptConvThrow, BothMayThrow> &);
    auto &x = (e1 = 10);
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);

    CHECK(!oldState.copyCtorCalled);
    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!e1->copiedFromInt);
    CHECK(e1->movedFromTmp);
  }

  // Otherwise, equivalent to:
  //   reinit-expected(val, unex, std::forward<U>(v));
  // !is_nothrow_constructible_v<T, U> && !is_nothrow_move_constructible_v<T> &&
  // is_nothrow_move_constructible_v<E>
  // copy
  //
  //  In this case, it should call the branch
  //  U tmp(std::move(oldval));
  //  destroy_at(addressof(oldval));
  //  try {
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  //  } catch (...) {
  //    construct_at(addressof(oldval), std::move(tmp));
  //    throw;
  //  }
  {
    TracedNoexcept::state oldState{};
    expected<BothMayThrow, TracedNoexcept> e1(unexpect, oldState, 5);
    const int i = 10;
    ASSERT_SAME_TYPE(decltype(e1 = i), expected<BothMayThrow, TracedNoexcept> &);
    auto &x = (e1 = i);
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);
    CHECK(!oldState.copyCtorCalled);
    CHECK(oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(e1->copiedFromInt);
  }

  // Otherwise, equivalent to:
  //   reinit-expected(val, unex, std::forward<U>(v));
  // !is_nothrow_constructible_v<T, U> && !is_nothrow_move_constructible_v<T> &&
  // is_nothrow_move_constructible_v<E>
  // move
  //
  //  In this case, it should call the branch
  //  U tmp(std::move(oldval));
  //  destroy_at(addressof(oldval));
  //  try {
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  //  } catch (...) {
  //    construct_at(addressof(oldval), std::move(tmp));
  //    throw;
  //  }
  {
    TracedNoexcept::state oldState{};
    expected<BothMayThrow, TracedNoexcept> e1(unexpect, oldState, 5);
    ASSERT_SAME_TYPE(decltype(e1 = 10), expected<BothMayThrow, TracedNoexcept> &);
    auto &x = (e1 = 10);
    CHECK(&x == &e1);

    CHECK(e1.has_value());
    CHECK(e1->data_ == 10);
    CHECK(!oldState.copyCtorCalled);
    CHECK(oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(e1->movedFromInt);
  }

  // Test default template argument.
  // Without it, the template parameter cannot be deduced from an initializer list
  {
    expected<Bar, int> e({5, 6});
    e = {7, 8};
    CHECK(e->i == 7);
    CHECK(e->j == 8);
  }

  // CheckForInvalidWrites
  {
    {
      CheckForInvalidWrites<true> e1(unexpect);
      e1 = 42;
      CHECK(e1.check());
    }
    {
      CheckForInvalidWrites<false> e1(unexpect);
      e1 = true;
      CHECK(e1.check());
    }
  }

  // Check move constructor selection
  {
    {
      MoveOnlyMulti t{};
      expected<MoveOnlyMulti, int> e1(unexpect);
      ASSERT_SAME_TYPE(decltype(std::move(t)), MoveOnlyMulti &&);
      e1 = {std::move(t)};
      CHECK(e1->used_move1);
    }
    {
      const MoveOnlyMulti t{};
      expected<MoveOnlyMulti, int> e1(unexpect);
      ASSERT_SAME_TYPE(decltype(std::move(t)), const MoveOnlyMulti &&);
      // _Up = remove_cv_t<const MoveOnlyMulti&&> --> should use MoveOnlyMulti(MoveOnlyMulti&&)
      e1 = {std::move(t)};
      CHECK(e1->used_move1);
    }
  }
  return true;
}

static void test_expected_assign_u(void) {
  expected_assign_u();
  CONSTEXPR_TEST(expected_assign_u);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_assign_u_exceptions(void) {
  expected<ThrowOnConvert, int> e1(unexpect, 5);
  try {
    e1 = 10;
    TEST_FAIL();
  } catch (Except) {
    CHECK(!e1.has_value());
    CHECK(e1.error() == 5);
  }
}
#endif

// template<class G>
//   constexpr expected& operator=(const unexpected<G>& e);
//
// Let GF be const G&
// Constraints:
// - is_constructible_v<E, GF> is true; and
// - is_assignable_v<E&, GF> is true; and
// - is_nothrow_constructible_v<E, GF> || is_nothrow_move_constructible_v<T> ||
//   is_nothrow_move_constructible_v<E> is true.
//
// Effects:
// - If has_value() is true, equivalent to:
//   reinit-expected(unex, val, std::forward<GF>(e.error()));
//   has_val = false;
// - Otherwise, equivalent to: unex = std::forward<GF>(e.error());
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
static_assert(std::is_assignable<expected<int, int> &, const unexpected<int> &>::value, "");

// !is_constructible_v<E, GF>
static_assert(!std::is_assignable<expected<int, NotCopyConstructible> &, const unexpected<NotCopyConstructible> &>::value, "");

// !is_assignable_v<E&, GF>
static_assert(!std::is_assignable<expected<int, NotCopyAssignable> &, const unexpected<NotCopyAssignable> &>::value, "");

// !is_nothrow_constructible_v<E, GF> && !is_nothrow_move_constructible_v<T> &&
// is_nothrow_move_constructible_v<E>
static_assert(std::is_assignable<expected<MaybeNoexcept<false, false>, MaybeNoexcept<true, false>> &, const unexpected<int> &>::value, "");

// is_nothrow_constructible_v<E, GF> && !is_nothrow_move_constructible_v<T> &&
// !is_nothrow_move_constructible_v<E>
static_assert(std::is_assignable<expected<MaybeNoexcept<false, false>, MaybeNoexcept<false, true>> &, const unexpected<int> &>::value, "");

// !is_nothrow_constructible_v<E, GF> && is_nothrow_move_constructible_v<T> &&
// !is_nothrow_move_constructible_v<E>
static_assert(std::is_assignable<expected<MaybeNoexcept<true, true>, MaybeNoexcept<false, false>> &, const unexpected<int> &>::value, "");

// !is_nothrow_constructible_v<E, GF> && !is_nothrow_move_constructible_v<T> &&
// !is_nothrow_move_constructible_v<E>
static_assert(!std::is_assignable<expected<MaybeNoexcept<false, false>, MaybeNoexcept<false, false>> &, const unexpected<int> &>::value, "");
}  // namespace assign_unexpected_copy

TEST_CONSTEXPR20 bool expected_assign_unexpected_copy() {
  // - If has_value() is true, equivalent to:
  //   reinit-expected(unex, val, std::forward<GF>(e.error()));
  // is_nothrow_constructible_v<E, GF>
  //
  //  In this case, it should call the branch
  //    destroy_at(addressof(oldval));
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  {
    BothNoexcept::state oldState{};
    expected<BothNoexcept, BothNoexcept> e(in_place, oldState, 5);
    const unexpected<int> un(10);
    ASSERT_SAME_TYPE(decltype(e = un), expected<BothNoexcept, BothNoexcept> &);
    auto &x = (e = un);
    CHECK(&x == &e);

    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(e.error().copiedFromInt);
  }

  // - If has_value() is true, equivalent to:
  //   reinit-expected(unex, val, std::forward<GF>(e.error()));
  // !is_nothrow_constructible_v<E, GF> && is_nothrow_move_constructible_v<E>
  //
  //  In this case, it should call the branch
  //  T tmp(std::forward<Args>(args)...);
  //  destroy_at(addressof(oldval));
  //  construct_at(addressof(newval), std::move(tmp));
  {
    BothNoexcept::state oldState{};
    expected<BothNoexcept, MoveNoexceptConvThrow> e(in_place, oldState, 5);
    const unexpected<int> un(10);
    ASSERT_SAME_TYPE(decltype(e = un), expected<BothNoexcept, MoveNoexceptConvThrow> &);
    auto &x = (e = un);
    CHECK(&x == &e);

    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!e.error().copiedFromInt);
    CHECK(e.error().movedFromTmp);
  }

  // - If has_value() is true, equivalent to:
  //   reinit-expected(unex, val, std::forward<GF>(e.error()));
  // !is_nothrow_constructible_v<E, GF> && !is_nothrow_move_constructible_v<E>
  // is_nothrow_move_constructible_v<T>
  //
  //  In this case, it should call the branch
  //  U tmp(std::move(oldval));
  //  destroy_at(addressof(oldval));
  //  try {
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  //  } catch (...) {
  //    construct_at(addressof(oldval), std::move(tmp));
  //    throw;
  //  }
  {
    BothNoexcept::state oldState{};
    expected<BothNoexcept, BothMayThrow> e(in_place, oldState, 5);
    const unexpected<int> un(10);
    ASSERT_SAME_TYPE(decltype(e = un), expected<BothNoexcept, BothMayThrow> &);
    auto &x = (e = un);
    CHECK(&x == &e);

    CHECK(oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(e.error().copiedFromInt);
  }

  // Otherwise, equivalent to: unex = std::forward<GF>(e.error());
  {
    Traced::state oldState{};
    Traced::state newState{};
    expected<int, Traced> e1(unexpect, oldState, 5);
    const unexpected<Traced> e(in_place, newState, 10);
    ASSERT_SAME_TYPE(decltype(e1 = e), expected<int, Traced> &);
    auto &x = (e1 = e);
    CHECK(&x == &e1);

    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);
    CHECK(oldState.copyAssignCalled);
  }
  return true;
}

static void test_expected_assign_unexpected_copy(void) {
  expected_assign_unexpected_copy();
  CONSTEXPR_TEST(expected_assign_unexpected_copy);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_assign_unexpected_copy_exceptions(void) {
  expected<int, ThrowOnConvert> e1(in_place, 5);
  const unexpected<int> un(10);
  try {
    e1 = un;
    TEST_FAIL();
  } catch (Except) {
    CHECK(e1.has_value());
    CHECK(*e1 == 5);
  }
}
#endif

// template<class G>
//   constexpr expected& operator=(unexpected<G>&& e);
//
// Let GF be G
// Constraints:
// - is_constructible_v<E, GF> is true; and
// - is_assignable_v<E&, GF> is true; and
// - is_nothrow_constructible_v<E, GF> || is_nothrow_move_constructible_v<T> ||
//   is_nothrow_move_constructible_v<E> is true.
//
// Effects:
// - If has_value() is true, equivalent to:
//   reinit-expected(unex, val, std::forward<GF>(e.error()));
//   has_val = false;
// - Otherwise, equivalent to: unex = std::forward<GF>(e.error());
// Returns: *this.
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
static_assert(std::is_assignable<expected<int, int> &, unexpected<int> &&>::value, "");

// !is_constructible_v<E, GF>
static_assert(!std::is_assignable<expected<int, NotMoveConstructible> &, unexpected<NotMoveConstructible> &&>::value, "");

// !is_assignable_v<E&, GF>
static_assert(!std::is_assignable<expected<int, NotMoveAssignable> &, unexpected<NotMoveAssignable> &&>::value, "");

// !is_nothrow_constructible_v<E, GF> && !is_nothrow_move_constructible_v<T> &&
// is_nothrow_move_constructible_v<E>
static_assert(std::is_assignable<expected<MaybeNoexcept<false, false>, MaybeNoexcept<true, false>> &, unexpected<int> &&>::value, "");

// is_nothrow_constructible_v<E, GF> && !is_nothrow_move_constructible_v<T> &&
// !is_nothrow_move_constructible_v<E>
static_assert(std::is_assignable<expected<MaybeNoexcept<false, false>, MaybeNoexcept<false, true>> &, unexpected<int> &&>::value, "");

// !is_nothrow_constructible_v<E, GF> && is_nothrow_move_constructible_v<T> &&
// !is_nothrow_move_constructible_v<E>
static_assert(std::is_assignable<expected<MaybeNoexcept<true, true>, MaybeNoexcept<false, false>> &, unexpected<int> &&>::value, "");

// !is_nothrow_constructible_v<E, GF> && !is_nothrow_move_constructible_v<T> &&
// !is_nothrow_move_constructible_v<E>
static_assert(!std::is_assignable<expected<MaybeNoexcept<false, false>, MaybeNoexcept<false, false>> &, unexpected<int> &&>::value, "");
}  // namespace assign_unexpected_move

TEST_CONSTEXPR20 bool expected_assign_unexpected_move() {
  // - If has_value() is true, equivalent to:
  //   reinit-expected(unex, val, std::forward<GF>(e.error()));
  // is_nothrow_constructible_v<E, GF>
  //
  //  In this case, it should call the branch
  //    destroy_at(addressof(oldval));
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  {
    BothNoexcept::state oldState{};
    expected<BothNoexcept, BothNoexcept> e(in_place, oldState, 5);
    unexpected<int> un(10);
    ASSERT_SAME_TYPE(decltype(e = std::move(un)), expected<BothNoexcept, BothNoexcept> &);
    auto &x = (e = std::move(un));
    CHECK(&x == &e);

    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(e.error().movedFromInt);
  }

  // - If has_value() is true, equivalent to:
  //   reinit-expected(unex, val, std::forward<GF>(e.error()));
  // !is_nothrow_constructible_v<E, GF> && is_nothrow_move_constructible_v<E>
  //
  //  In this case, it should call the branch
  //  T tmp(std::forward<Args>(args)...);
  //  destroy_at(addressof(oldval));
  //  construct_at(addressof(newval), std::move(tmp));
  {
    BothNoexcept::state oldState{};
    expected<BothNoexcept, MoveNoexceptConvThrow> e(in_place, oldState, 5);
    unexpected<int> un(10);
    ASSERT_SAME_TYPE(decltype(e = std::move(un)), expected<BothNoexcept, MoveNoexceptConvThrow> &);
    auto &x = (e = std::move(un));
    CHECK(&x == &e);

    CHECK(!oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(!e.error().movedFromInt);
    CHECK(e.error().movedFromTmp);
  }

  // - If has_value() is true, equivalent to:
  //   reinit-expected(unex, val, std::forward<GF>(e.error()));
  // !is_nothrow_constructible_v<E, GF> && !is_nothrow_move_constructible_v<E>
  // is_nothrow_move_constructible_v<T>
  //
  //  In this case, it should call the branch
  //  U tmp(std::move(oldval));
  //  destroy_at(addressof(oldval));
  //  try {
  //    construct_at(addressof(newval), std::forward<Args>(args)...);
  //  } catch (...) {
  //    construct_at(addressof(oldval), std::move(tmp));
  //    throw;
  //  }
  {
    BothNoexcept::state oldState{};
    expected<BothNoexcept, BothMayThrow> e(in_place, oldState, 5);
    unexpected<int> un(10);
    ASSERT_SAME_TYPE(decltype(e = std::move(un)), expected<BothNoexcept, BothMayThrow> &);
    auto &x = (e = std::move(un));
    CHECK(&x == &e);

    CHECK(oldState.moveCtorCalled);
    CHECK(oldState.dtorCalled);
    CHECK(e.error().movedFromInt);
  }

  // Otherwise, equivalent to: unex = std::forward<GF>(e.error());
  {
    Traced::state oldState{};
    Traced::state newState{};
    expected<int, Traced> e1(unexpect, oldState, 5);
    unexpected<Traced> e(in_place, newState, 10);
    ASSERT_SAME_TYPE(decltype(e1 = std::move(e)), expected<int, Traced> &);
    auto &x = (e1 = std::move(e));
    CHECK(&x == &e1);

    CHECK(!e1.has_value());
    CHECK(e1.error().data_ == 10);
    CHECK(oldState.moveAssignCalled);
  }
  return true;
}

static void test_expected_assign_unexpected_move(void) {
  expected_assign_unexpected_move();
  CONSTEXPR_TEST(expected_assign_unexpected_move);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
static void test_expected_assign_unexpected_move_exceptions(void) {
  expected<int, ThrowOnConvert> e1(in_place, 5);
  unexpected<int> un(10);
  try {
    e1 = std::move(un);
    TEST_FAIL();
  } catch (Except) {
    CHECK(e1.has_value());
    CHECK(*e1 == 5);
  }
}
#endif

// template<class... Args>
//   constexpr T& emplace(Args&&... args) noexcept;
// Constraints: is_nothrow_constructible_v<T, Args...> is true.
//
// Effects: Equivalent to:
// if (has_value()) {
//   destroy_at(addressof(val));
// } else {
//   destroy_at(addressof(unex));
//   has_val = true;
// }
// return *construct_at(addressof(val), std::forward<Args>(args)...);
namespace emplace {
static_assert(CanEmplace<expected<int, int>, int>::value, "");

template<bool Noexcept> struct CtorFromInt {
  CtorFromInt(int) noexcept(Noexcept);
  CtorFromInt(int, int) noexcept(Noexcept);
};

static_assert(CanEmplace<expected<CtorFromInt<true>, int>, int>::value, "");
static_assert(CanEmplace<expected<CtorFromInt<true>, int>, int, int>::value, "");
static_assert(!CanEmplace<expected<CtorFromInt<false>, int>, int>::value, "");
static_assert(!CanEmplace<expected<CtorFromInt<false>, int>, int, int>::value, "");
}  // namespace emplace

TEST_CONSTEXPR20 bool expected_emplace() {
  // has_value
  {
    BothNoexcept::state oldState{};
    BothNoexcept::state newState{};
    expected<BothNoexcept, int> e(in_place, oldState, 5);
    ASSERT_SAME_TYPE(decltype(e.emplace(newState, 10)), BothNoexcept &);
    auto &x = e.emplace(newState, 10);
    CHECK(&x == &(*e));

    CHECK(oldState.dtorCalled);
    CHECK(e.has_value());
    CHECK(e->data_ == 10);
  }

  // !has_value
  {
    BothMayThrow::state oldState{};
    expected<int, BothMayThrow> e(unexpect, oldState, 5);
    ASSERT_SAME_TYPE(decltype(e.emplace(10)), int &);
    auto &x = e.emplace(10);
    CHECK(&x == &(*e));

    CHECK(oldState.dtorCalled);
    CHECK(e.has_value());
    CHECK(*e == 10);
  }

  // TailClobberer
  {
    expected<TailClobberer<0>, bool> e(unexpect);
    e.emplace();
    CHECK(e.has_value());
  }

  // CheckForInvalidWrites
  {
    {
      CheckForInvalidWrites<true> e;
      e.emplace();
      CHECK(e.check());
    }
    {
      CheckForInvalidWrites<false> e;
      e.emplace();
      CHECK(e.check());
    }
  }
  return true;
}

static void test_expected_emplace(void) {
  expected_emplace();
  CONSTEXPR_TEST(expected_emplace);
}

// template<class U, class... Args>
//   constexpr T& emplace(initializer_list<U> il, Args&&... args) noexcept;
// Constraints: is_nothrow_constructible_v<T, initializer_list<U>&, Args...> is true.
//
// Effects: Equivalent to:
// if (has_value()) {
//   destroy_at(addressof(val));
// } else {
//   destroy_at(addressof(unex));
//   has_val = true;
// }
// return *construct_at(addressof(val), il, std::forward<Args>(args)...);
namespace emplace_initializer_list {
template<bool Noexcept> struct CtorFromInitializerList {
  CtorFromInitializerList(std::initializer_list<int> &) noexcept(Noexcept);
  CtorFromInitializerList(std::initializer_list<int> &, int) noexcept(Noexcept);
};

static_assert(CanEmplace<expected<CtorFromInitializerList<true>, int>, std::initializer_list<int> &>::value, "");
static_assert(!CanEmplace<expected<CtorFromInitializerList<false>, int>, std::initializer_list<int> &>::value, "");
static_assert(CanEmplace<expected<CtorFromInitializerList<true>, int>, std::initializer_list<int> &, int>::value, "");
static_assert(!CanEmplace<expected<CtorFromInitializerList<false>, int>, std::initializer_list<int> &, int>::value, "");

struct Data {
  std::initializer_list<int> il;
  int i;

  TEST_CONSTEXPR20 Data(std::initializer_list<int> &l, int ii) noexcept : il(l), i(ii) {}
};
}  // namespace emplace_initializer_list

TEST_CONSTEXPR20 bool expected_emplace_initializer_list() {
  using namespace emplace_initializer_list;
  // has_value
  {
    auto list1 = {1, 2, 3};
    auto list2 = {4, 5, 6};
    expected<Data, int> e(in_place, list1, 5);
    ASSERT_SAME_TYPE(decltype(e.emplace(list2, 10)), Data &);
    auto &x = e.emplace(list2, 10);
    CHECK(&x == &(*e));

    CHECK(e.has_value());
    CHECK(range_equal(e->il, list2));
    CHECK(e->i == 10);
  }

  // !has_value
  {
    auto list = {4, 5, 6};
    expected<Data, int> e(unexpect, 5);
    ASSERT_SAME_TYPE(decltype(e.emplace(list, 10)), Data &);
    auto &x = e.emplace(list, 10);
    CHECK(&x == &(*e));

    CHECK(e.has_value());
    CHECK(range_equal(e->il, list));
    CHECK(e->i == 10);
  }

  // TailClobberer
  {
    expected<TailClobberer<0>, bool> e(unexpect);
    auto list = {4, 5, 6};
    e.emplace(list);
    CHECK(e.has_value());
  }
  return true;
}

static void test_expected_emplace_initializer_list(void) {
  expected_emplace_initializer_list();
  CONSTEXPR_TEST(expected_emplace_initializer_list);
}

}  // namespace

void run_expected_assign_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_expected_assign_copy);
  RUN_TEST(test_expected_assign_move);
  RUN_TEST(test_expected_assign_u);
  RUN_TEST(test_expected_assign_unexpected_copy);
  RUN_TEST(test_expected_assign_unexpected_move);
  RUN_TEST(test_expected_emplace);
  RUN_TEST(test_expected_emplace_initializer_list);
#ifndef TEST_HAS_NO_EXCEPTIONS
  RUN_TEST(test_expected_assign_copy_exceptions);
  RUN_TEST(test_expected_assign_move_exceptions);
  RUN_TEST(test_expected_assign_u_exceptions);
  RUN_TEST(test_expected_assign_unexpected_copy_exceptions);
  RUN_TEST(test_expected_assign_unexpected_move_exceptions);
#endif
}
