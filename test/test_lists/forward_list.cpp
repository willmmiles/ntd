//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/containers/sequences/forwardlist to C++11 and
// ntd::intrusive_forward_list: the cases with the default allocator, holding nodes in place of
// ints.  forwardlist.ops is in forward_list_ops.cpp.  Left out: the tests of allocators, and of
// operations that construct, copy or destroy elements, which wait for ntd::forward_list.

#include "support.h"

#include <algorithm>
#include <iterator>
#include <type_traits>
#include <utility>

namespace {

typedef node T;
typedef ntd::intrusive_forward_list<T> C;

// forwardlist.cons/default.pass, default_noexcept.pass, dtor_noexcept.pass

static_assert(std::is_nothrow_default_constructible<C>::value, "");
static_assert(std::is_nothrow_destructible<C>::value, "");
// Not copyable, as ntd's allocating containers are not.
static_assert(!std::is_copy_constructible<C>::value, "");
static_assert(!std::is_copy_assignable<C>::value, "");

TEST_CONSTEXPR20 bool fl_default() {
  {
    C c;
    CHECK(c.empty());
  }
  {
    C c = {};
    CHECK(c.empty());
  }
  return true;
}

static void test_forward_list_default(void) {
  fl_default();
  CONSTEXPR_TEST(fl_default);
}

// forwardlist.cons/ctor_iter_iter.pass

TEST_CONSTEXPR20 bool fl_ctor_iter_iter() {
  typedef cpp17_input_iterator<T *> I;
  T t[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
  C c(I(std::begin(t)), I(std::end(t)));
  int n = 0;
  for (C::const_iterator i = c.begin(), e = c.end(); i != e; ++i, ++n) {
    CHECK(*i == n);
  }
  CHECK(n == std::end(t) - std::begin(t));
  CHECK(consistent(c));
  return true;
}

static void test_forward_list_ctor_iter_iter(void) {
  fl_ctor_iter_iter();
  CONSTEXPR_TEST(fl_ctor_iter_iter);
}

// forwardlist.cons/from_range.pass

TEST_CONSTEXPR20 bool fl_from_range() {
  {
    T t[] = {0, 1, 2, 3};
    C c(ntd::from_range, t);
    CHECK(equals(c, {0, 1, 2, 3}));
    CHECK(consistent(c));
  }
  {
    T t[1];
    C c(ntd::from_range, cpp17_range<T>(t, t));
    CHECK(c.empty());
  }
  return true;
}

static void test_forward_list_from_range(void) {
  fl_from_range();
  CONSTEXPR_TEST(fl_from_range);
}

// forwardlist.cons/deduct.pass

#if __cpp_deduction_guides >= 201703L
static_assert(std::is_same<decltype(ntd::intrusive_forward_list(std::declval<T *>(), std::declval<T *>())), C>::value, "");
static_assert(std::is_same<decltype(ntd::intrusive_forward_list(ntd::from_range, std::declval<T (&)[2]>())), C>::value, "");
#endif

// forwardlist.cons/move.pass, move_noexcept.pass

static_assert(std::is_nothrow_move_constructible<C>::value, "");

TEST_CONSTEXPR20 bool fl_move() {
  T t[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
  C c0(std::begin(t), std::end(t));
  C c = std::move(c0);
  int n = 0;
  for (C::const_iterator i = c.begin(), e = c.end(); i != e; ++i, (void)++n) {
    CHECK(*i == n);
  }
  CHECK(n == std::end(t) - std::begin(t));
  CHECK(c0.empty());
  CHECK(consistent(c));
  CHECK(consistent(c0));
  return true;
}

static void test_forward_list_move(void) {
  fl_move();
  CONSTEXPR_TEST(fl_move);
}

// forwardlist.cons/assign_move.pass, move_assign_noexcept.compile.pass

static_assert(std::is_nothrow_move_assignable<C>::value, "");

TEST_CONSTEXPR20 bool fl_assign_move() {
  {
    T t0[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    T t1[] = {10, 11, 12, 13};
    C c0(std::begin(t0), std::end(t0));
    C c1(std::begin(t1), std::end(t1));
    c1 = std::move(c0);
    int n = 0;
    for (C::const_iterator i = c1.cbegin(); i != c1.cend(); ++i, (void)++n) {
      CHECK(*i == n);
    }
    CHECK(n == 10);
    CHECK(c0.empty());
    CHECK(consistent(c1));
    // The elements c1 held are unlinked.
    for (T &e : t1) {
      CHECK(!e.ntd::forward_list_hook<>::is_linked());
    }
  }
  {
    T t0[] = {10, 11, 12, 13};
    T t1[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    C c0(std::begin(t0), std::end(t0));
    C c1(std::begin(t1), std::end(t1));
    c1 = std::move(c0);
    int n = 0;
    for (C::const_iterator i = c1.cbegin(); i != c1.cend(); ++i, (void)++n) {
      CHECK(*i == 10 + n);
    }
    CHECK(n == 4);
    CHECK(c0.empty());
    CHECK(consistent(c1));
  }
  return true;
}

static void test_forward_list_assign_move(void) {
  fl_assign_move();
  CONSTEXPR_TEST(fl_assign_move);
}

// forwardlist.cons/assign_iter_iter.pass

TEST_CONSTEXPR20 bool fl_assign_iter_iter() {
  typedef cpp17_input_iterator<T *> I;
  {
    T t0[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    T t1[] = {10, 11, 12, 13};
    C c(std::begin(t1), std::end(t1));
    c.assign(I(std::begin(t0)), I(std::end(t0)));
    int n = 0;
    for (C::const_iterator i = c.cbegin(); i != c.cend(); ++i, ++n) {
      CHECK(*i == n);
    }
    CHECK(n == 10);
    CHECK(consistent(c));
  }
  {
    T t0[] = {10, 11, 12, 13};
    T t1[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    C c(std::begin(t1), std::end(t1));
    c.assign(I(std::begin(t0)), I(std::end(t0)));
    int n = 0;
    for (C::const_iterator i = c.cbegin(); i != c.cend(); ++i, ++n) {
      CHECK(*i == 10 + n);
    }
    CHECK(n == 4);
    CHECK(consistent(c));
  }
  return true;
}

static void test_forward_list_assign_iter_iter(void) {
  fl_assign_iter_iter();
  CONSTEXPR_TEST(fl_assign_iter_iter);
}

// forwardlist.modifiers/assign_range.pass

TEST_CONSTEXPR20 bool fl_assign_range() {
  T t0[] = {0, 1, 2};
  T t1[] = {10, 11, 12, 13};
  C c(std::begin(t1), std::end(t1));
  c.assign_range(t0);
  CHECK(equals(c, {0, 1, 2}));
  CHECK(consistent(c));
  c.assign_range(cpp17_range<T>(t0, t0));
  CHECK(c.empty());
  CHECK(consistent(c));
  return true;
}

static void test_forward_list_assign_range(void) {
  fl_assign_range();
  CONSTEXPR_TEST(fl_assign_range);
}

// forwardlist.cons/default_recursive.pass, incomplete.pass

struct A {
  ntd::intrusive_forward_list<A> d;
  ntd::intrusive_forward_list<A>::iterator it;
  ntd::intrusive_forward_list<A>::const_iterator it2;
};

struct X : ntd::forward_list_hook<> {
  ntd::intrusive_forward_list<X> q;
};

TEST_CONSTEXPR20 bool fl_incomplete() {
  A a;
  CHECK(a.d.empty());
  a.it = a.d.begin();
  a.it2 = a.d.cbefore_begin();
  X x;
  CHECK(x.q.empty());
  return true;
}

static void test_forward_list_incomplete(void) {
  fl_incomplete();
  CONSTEXPR_TEST(fl_incomplete);
}

// max_size.pass, empty.pass

TEST_CONSTEXPR20 bool fl_max_size_empty() {
  C c;
  CHECK(c.max_size() > 0);
  CHECK(c.max_size() <= static_cast<C::size_type>(std::numeric_limits<C::difference_type>::max()));
  ASSERT_NOEXCEPT(c.max_size());
  ASSERT_NOEXCEPT(c.empty());
  CHECK(c.empty());
  T t[1];
  c.push_front(t[0]);
  CHECK(!c.empty());
  c.clear();
  CHECK(c.empty());
  return true;
}

static void test_forward_list_max_size_empty(void) {
  fl_max_size_empty();
  CONSTEXPR_TEST(fl_max_size_empty);
}

// forwardlist.access/front.pass

TEST_CONSTEXPR20 bool fl_front() {
  {
    T t[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    C c(std::begin(t), std::end(t));
    CHECK(c.front() == 0);
    c.front() = 10;
    CHECK(c.front() == 10);
    CHECK(*c.begin() == 10);
  }
  {
    T t[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    const C c(std::begin(t), std::end(t));
    CHECK(c.front() == 0);
    CHECK(*c.begin() == 0);
  }
  return true;
}

static void test_forward_list_front(void) {
  fl_front();
  CONSTEXPR_TEST(fl_front);
}

// forwardlist.iter/before_begin.pass

TEST_CONSTEXPR20 bool fl_before_begin() {
  {
    C c;
    C::iterator i = c.before_begin();
    CHECK(std::distance(i, c.end()) == 1);
  }
  {
    const C c;
    C::const_iterator i = c.before_begin();
    CHECK(std::distance(i, c.end()) == 1);
  }
  {
    const C c;
    C::const_iterator i = c.cbefore_begin();
    CHECK(std::distance(i, c.end()) == 1);
    CHECK(c.cbefore_begin() == c.before_begin());
  }
  {
    T t[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    C c(std::begin(t), std::end(t));
    C::iterator i = c.before_begin();
    CHECK(std::distance(i, c.end()) == 11);
    CHECK(std::next(c.before_begin()) == c.begin());
  }
  {
    T t[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    const C c(std::begin(t), std::end(t));
    C::const_iterator i = c.before_begin();
    CHECK(std::distance(i, c.end()) == 11);
  }
  return true;
}

static void test_forward_list_before_begin(void) {
  fl_before_begin();
  CONSTEXPR_TEST(fl_before_begin);
}

// forwardlist.iter/iterators.pass, iterator_concept_conformance.compile.pass

#if __cplusplus >= 202002L
static_assert(std::forward_iterator<C::iterator>);
static_assert(!std::bidirectional_iterator<C::iterator>);
static_assert(std::indirectly_writable<C::iterator, T>);
static_assert(std::sentinel_for<C::iterator, C::iterator>);
static_assert(std::sentinel_for<C::iterator, C::const_iterator>);
static_assert(!std::sized_sentinel_for<C::iterator, C::iterator>);
static_assert(std::indirectly_movable<C::iterator, C::iterator>);
static_assert(!std::indirectly_movable<C::iterator, C::const_iterator>);
static_assert(std::indirectly_copyable<C::iterator, C::iterator>);
static_assert(!std::indirectly_copyable<C::iterator, C::const_iterator>);
static_assert(std::indirectly_swappable<C::iterator, C::iterator>);
static_assert(std::forward_iterator<C::const_iterator>);
static_assert(!std::bidirectional_iterator<C::const_iterator>);
static_assert(!std::indirectly_writable<C::const_iterator, T>);
static_assert(std::sentinel_for<C::const_iterator, C::iterator>);
static_assert(std::ranges::forward_range<C>);
static_assert(!std::ranges::sized_range<C>);
static_assert(std::ranges::forward_range<const C>);
#endif

TEST_CONSTEXPR20 bool fl_iterators() {
  {
    C c;
    C::iterator i = c.begin();
    C::iterator j = c.end();
    CHECK(std::distance(i, j) == 0);
    CHECK(i == j);
  }
  {
    const C c;
    C::const_iterator i = c.begin();
    C::const_iterator j = c.end();
    CHECK(std::distance(i, j) == 0);
    CHECK(i == j);
  }
  {
    C c;
    C::const_iterator i = c.cbegin();
    C::const_iterator j = c.cend();
    CHECK(std::distance(i, j) == 0);
    CHECK(i == j);
    CHECK(i == c.end());
  }
  {
    T t[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    C c(std::begin(t), std::end(t));
    C::iterator i = c.begin();
    CHECK(*i == 0);
    ++i;
    CHECK(*i == 1);
    *i = 10;
    CHECK(*i == 10);
    CHECK(std::distance(c.begin(), c.end()) == 10);
  }
  {  // N3644 testing
    C::iterator ii1{}, ii2{};
    C::iterator ii4 = ii1;
    C::const_iterator cii{};
    CHECK(ii1 == ii2);
    CHECK(ii1 == ii4);
    CHECK(!(ii1 != ii2));
    CHECK((ii1 == cii));
    CHECK((cii == ii1));
    CHECK(!(ii1 != cii));
    CHECK(!(cii != ii1));
  }
  return true;
}

static void test_forward_list_iterators(void) {
  fl_iterators();
  CONSTEXPR_TEST(fl_iterators);
}

// forwardlist.modifiers/clear.pass

TEST_CONSTEXPR20 bool fl_clear() {
  {
    C c;
    ASSERT_NOEXCEPT(c.clear());
    c.clear();
    CHECK(std::distance(c.begin(), c.end()) == 0);
  }
  {
    T t[] = {0, 1, 2, 3, 4};
    C c(std::begin(t), std::end(t));
    ASSERT_NOEXCEPT(c.clear());
    c.clear();
    CHECK(std::distance(c.begin(), c.end()) == 0);
    CHECK(consistent(c));
    c.clear();
    CHECK(std::distance(c.begin(), c.end()) == 0);
  }
  return true;
}

static void test_forward_list_clear(void) {
  fl_clear();
  CONSTEXPR_TEST(fl_clear);
}

// forwardlist.modifiers/erase_after_one.pass

TEST_CONSTEXPR20 bool fl_erase_after_one() {
  T t[] = {0, 1, 2, 3, 4};
  C c(std::begin(t), std::end(t));
  C::iterator i = c.erase_after(std::next(c.cbefore_begin(), 4));
  CHECK(i == c.end());
  CHECK(std::distance(c.begin(), c.end()) == 4);
  CHECK(*std::next(c.begin(), 0) == 0);
  CHECK(*std::next(c.begin(), 1) == 1);
  CHECK(*std::next(c.begin(), 2) == 2);
  CHECK(*std::next(c.begin(), 3) == 3);
  CHECK(consistent(c));
  i = c.erase_after(std::next(c.cbefore_begin(), 0));
  CHECK(i == c.begin());
  CHECK(std::distance(c.begin(), c.end()) == 3);
  CHECK(*std::next(c.begin(), 0) == 1);
  CHECK(*std::next(c.begin(), 1) == 2);
  CHECK(*std::next(c.begin(), 2) == 3);
  CHECK(consistent(c));
  i = c.erase_after(std::next(c.cbefore_begin(), 1));
  CHECK(i == std::next(c.begin()));
  CHECK(std::distance(c.begin(), c.end()) == 2);
  CHECK(*std::next(c.begin(), 0) == 1);
  CHECK(*std::next(c.begin(), 1) == 3);
  CHECK(consistent(c));
  i = c.erase_after(std::next(c.cbefore_begin(), 1));
  CHECK(i == c.end());
  CHECK(std::distance(c.begin(), c.end()) == 1);
  CHECK(*std::next(c.begin(), 0) == 1);
  CHECK(consistent(c));
  i = c.erase_after(std::next(c.cbefore_begin(), 0));
  CHECK(i == c.begin());
  CHECK(i == c.end());
  CHECK(std::distance(c.begin(), c.end()) == 0);
  CHECK(consistent(c));
  return true;
}

static void test_forward_list_erase_after_one(void) {
  fl_erase_after_one();
  CONSTEXPR_TEST(fl_erase_after_one);
}

// forwardlist.modifiers/erase_after_many.pass

TEST_CONSTEXPR20 bool fl_erase_after_many() {
  T t[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
  C c(std::begin(t), std::end(t));
  C::iterator i = c.erase_after(std::next(c.cbefore_begin(), 4), std::next(c.cbefore_begin(), 4));
  CHECK(i == std::next(c.cbefore_begin(), 4));
  CHECK(equals(c, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}));
  i = c.erase_after(std::next(c.cbefore_begin(), 2), std::next(c.cbefore_begin(), 5));
  CHECK(i == std::next(c.begin(), 2));
  CHECK(equals(c, {0, 1, 4, 5, 6, 7, 8, 9}));
  i = c.erase_after(std::next(c.cbefore_begin(), 2), std::next(c.cbefore_begin(), 3));
  CHECK(i == std::next(c.begin(), 2));
  CHECK(equals(c, {0, 1, 4, 5, 6, 7, 8, 9}));
  i = c.erase_after(std::next(c.cbefore_begin(), 5), std::next(c.cbefore_begin(), 9));
  CHECK(i == c.end());
  CHECK(equals(c, {0, 1, 4, 5, 6}));
  CHECK(consistent(c));
  i = c.erase_after(std::next(c.cbefore_begin(), 0), std::next(c.cbefore_begin(), 2));
  CHECK(i == c.begin());
  CHECK(equals(c, {1, 4, 5, 6}));
  i = c.erase_after(std::next(c.cbefore_begin(), 0), std::next(c.cbefore_begin(), 5));
  CHECK(i == c.begin());
  CHECK(i == c.end());
  CHECK(std::distance(c.begin(), c.end()) == 0);
  CHECK(consistent(c));
  return true;
}

static void test_forward_list_erase_after_many(void) {
  fl_erase_after_many();
  CONSTEXPR_TEST(fl_erase_after_many);
}

// forwardlist.modifiers/insert_after_const.pass

TEST_CONSTEXPR20 bool fl_insert_after_const() {
  typedef C::iterator I;
  T t[] = {0, 1, 2, 3};
  C c;
  I i = c.insert_after(c.cbefore_begin(), t[0]);
  CHECK(i == c.begin());
  CHECK(c.front() == 0);
  CHECK(std::distance(c.begin(), c.end()) == 1);
  i = c.insert_after(c.cbegin(), t[1]);
  CHECK(i == std::next(c.begin()));
  CHECK(c.front() == 0);
  CHECK(*std::next(c.begin()) == 1);
  CHECK(std::distance(c.begin(), c.end()) == 2);
  i = c.insert_after(std::next(c.cbegin()), t[2]);
  CHECK(i == std::next(c.begin(), 2));
  CHECK(equals(c, {0, 1, 2}));
  CHECK(consistent(c));
  i = c.insert_after(c.cbegin(), t[3]);
  CHECK(i == std::next(c.begin()));
  CHECK(equals(c, {0, 3, 1, 2}));
  CHECK(consistent(c));
  return true;
}

static void test_forward_list_insert_after_const(void) {
  fl_insert_after_const();
  CONSTEXPR_TEST(fl_insert_after_const);
}

// forwardlist.modifiers/insert_after_iter_iter.pass

TEST_CONSTEXPR20 bool fl_insert_after_iter_iter() {
  typedef C::iterator I;
  typedef cpp17_input_iterator<T *> J;
  T t[] = {0, 1, 2, 3, 4};
  C c;
  I i = c.insert_after(c.cbefore_begin(), J(t), J(t));
  CHECK(i == c.before_begin());
  CHECK(std::distance(c.begin(), c.end()) == 0);
  i = c.insert_after(c.cbefore_begin(), J(t), J(t + 3));
  CHECK(i == std::next(c.before_begin(), 3));
  CHECK(equals(c, {0, 1, 2}));
  CHECK(consistent(c));
  i = c.insert_after(c.begin(), J(t + 3), J(t + 5));
  CHECK(i == std::next(c.begin(), 2));
  CHECK(equals(c, {0, 3, 4, 1, 2}));
  CHECK(consistent(c));
  return true;
}

static void test_forward_list_insert_after_iter_iter(void) {
  fl_insert_after_iter_iter();
  CONSTEXPR_TEST(fl_insert_after_iter_iter);
}

// forwardlist.modifiers/insert_range_after.pass, prepend_range.pass

TEST_CONSTEXPR20 bool fl_insert_range_after() {
  T t[] = {0, 1, 2, 3, 4};
  C c;
  C::iterator i = c.insert_range_after(c.cbefore_begin(), cpp17_range<T>(t, t));
  CHECK(i == c.before_begin());
  CHECK(c.empty());
  i = c.insert_range_after(c.cbefore_begin(), cpp17_range<T>(t, t + 2));
  CHECK(i == std::next(c.begin()));
  CHECK(equals(c, {0, 1}));
  c.prepend_range(cpp17_range<T>(t + 2, t + 4));
  CHECK(equals(c, {2, 3, 0, 1}));
  i = c.insert_range_after(std::next(c.cbegin(), 3), cpp17_range<T>(t + 4, t + 5));
  CHECK(i == std::next(c.begin(), 4));
  CHECK(equals(c, {2, 3, 0, 1, 4}));
  CHECK(consistent(c));
  return true;
}

static void test_forward_list_insert_range_after(void) {
  fl_insert_range_after();
  CONSTEXPR_TEST(fl_insert_range_after);
}

// forwardlist.modifiers/pop_front.pass, push_front_const.pass

TEST_CONSTEXPR20 bool fl_push_pop_front() {
  T t[] = {1, 3};
  {
    C c;
    c.push_front(t[0]);
    CHECK(c.front() == 1);
    CHECK(std::distance(c.begin(), c.end()) == 1);
    c.push_front(t[1]);
    CHECK(c.front() == 3);
    CHECK(*std::next(c.begin()) == 1);
    CHECK(std::distance(c.begin(), c.end()) == 2);
    CHECK(consistent(c));
  }
  {
    C c;
    c.push_front(t[0]);
    c.push_front(t[1]);
    c.pop_front();
    CHECK(std::distance(c.begin(), c.end()) == 1);
    CHECK(c.front() == 1);
    CHECK(consistent(c));
    c.pop_front();
    CHECK(std::distance(c.begin(), c.end()) == 0);
    CHECK(consistent(c));
  }
  return true;
}

static void test_forward_list_push_pop_front(void) {
  fl_push_pop_front();
  CONSTEXPR_TEST(fl_push_pop_front);
}

// forwardlist.spec/equal.pass, relational.pass: lists of N and M elements, counting down.

template<class F> TEST_CONSTEXPR20 void with_lists(int N, int M, F f) {
  T n1[10];
  T n2[10];
  C c1;
  for (int i = 0; i < N; ++i) {
    n1[i].v = i;
    c1.push_front(n1[i]);
  }
  C c2;
  for (int i = 0; i < M; ++i) {
    n2[i].v = i;
    c2.push_front(n2[i]);
  }
  f(c1, c2, N, M);
}

struct equal_case {
  TEST_CONSTEXPR20 void operator()(C &c1, C &c2, int N, int M) const {
    if (N == M) {
      CHECK(c1 == c2);
    } else {
      CHECK(c1 != c2);
    }
    if (N > 0 && N == M) {
      c2.front() = N + 1;
      CHECK(c1 != c2);
    }
  }
};

struct relational_case {
  TEST_CONSTEXPR20 void operator()(C &c1, C &c2, int N, int M) const {
    if (N < M) {
      CHECK(c1 < c2);
    }
    if (N <= M) {
      CHECK(c1 <= c2);
    }
    if (N >= M) {
      CHECK(c1 >= c2);
    }
    if (N > M) {
      CHECK(c1 > c2);
    }
  }
};

TEST_CONSTEXPR20 bool fl_equal_relational() {
  for (int i = 0; i < 10; ++i) {
    for (int j = 0; j < 10; ++j) {
      with_lists(i, j, equal_case());
      with_lists(i, j, relational_case());
    }
  }
  return true;
}

static void test_forward_list_equal_relational(void) {
  fl_equal_relational();
  CONSTEXPR_TEST(fl_equal_relational);
}

// compare.three_way.pass, from test/support/test_container_comparisons.h

#if __cplusplus >= 202002L
struct weak : ntd::forward_list_hook<> {
  int v;
  constexpr weak(int x = 0) : v(x) {}
  friend constexpr bool operator<(const weak &a, const weak &b) {
    return a.v < b.v;
  }
};

struct partial : ntd::forward_list_hook<> {
  double v;
  constexpr partial(double x = 0) : v(x) {}
  friend constexpr std::partial_ordering operator<=>(const partial &a, const partial &b) {
    return a.v <=> b.v;
  }
  friend constexpr bool operator==(const partial &a, const partial &b) {
    return a.v == b.v;
  }
};

template<class E, class Order> constexpr bool three_way(std::initializer_list<E> a, std::initializer_list<E> b, Order expected) {
  E na[4];
  E nb[4];
  std::copy(a.begin(), a.end(), na);
  std::copy(b.begin(), b.end(), nb);
  ntd::intrusive_forward_list<E> ca(na, na + a.size());
  ntd::intrusive_forward_list<E> cb(nb, nb + b.size());
  ASSERT_SAME_TYPE(decltype(ca <=> cb), Order);
  return (ca <=> cb) == expected;
}

constexpr bool fl_three_way() {
  CHECK(three_way<T>({}, {}, std::strong_ordering::equal));
  CHECK(three_way<T>({1, 2}, {1, 2}, std::strong_ordering::equal));
  CHECK(three_way<T>({1, 2}, {1, 3}, std::strong_ordering::less));
  CHECK(three_way<T>({1, 3}, {1, 2}, std::strong_ordering::greater));
  CHECK(three_way<T>({1}, {1, 2}, std::strong_ordering::less));
  CHECK(three_way<T>({1, 2}, {1}, std::strong_ordering::greater));
  CHECK(three_way<weak>({1, 2}, {1, 2}, std::weak_ordering::equivalent));
  CHECK(three_way<weak>({1, 2}, {1, 3}, std::weak_ordering::less));
  CHECK(three_way<weak>({2}, {1, 3}, std::weak_ordering::greater));
  CHECK(three_way<partial>({1, 2}, {1, 2}, std::partial_ordering::equivalent));
  CHECK(three_way<partial>({1, 2}, {1, 3}, std::partial_ordering::less));
  CHECK(three_way<partial>({1, __builtin_nan("")}, {1, 3}, std::partial_ordering::unordered));
  return true;
}

static void test_forward_list_three_way(void) {
  fl_three_way();
  CONSTEXPR_TEST(fl_three_way);
}
#endif

// forwardlist.spec/member_swap.pass, non_member_swap.pass, swap_noexcept.compile.pass

static_assert(noexcept(std::declval<C &>().swap(std::declval<C &>())), "");
static_assert(noexcept(swap(std::declval<C &>(), std::declval<C &>())), "");

template<std::size_t N1, std::size_t N2> TEST_CONSTEXPR20 void swap_case(const int (&t1)[N1], const int (&t2)[N2], bool member) {
  nodes<N1> n1(t1);
  nodes<N2> n2(t2);
  C c1(n1.begin(), n1.begin() + (t1[0] < 0 ? 0 : N1));
  C c2(n2.begin(), n2.begin() + (t2[0] < 0 ? 0 : N2));
  std::ptrdiff_t s1 = std::distance(c1.begin(), c1.end());
  std::ptrdiff_t s2 = std::distance(c2.begin(), c2.end());
  if (member) {
    c1.swap(c2);
  } else {
    swap(c1, c2);
  }
  CHECK(std::distance(c1.begin(), c1.end()) == s2);
  CHECK(std::distance(c2.begin(), c2.end()) == s1);
  for (std::ptrdiff_t i = 0; i < s2; ++i) {
    CHECK(*std::next(c1.begin(), i) == t2[i]);
  }
  for (std::ptrdiff_t i = 0; i < s1; ++i) {
    CHECK(*std::next(c2.begin(), i) == t1[i]);
  }
  CHECK(consistent(c1));
  CHECK(consistent(c2));
}

TEST_CONSTEXPR20 bool fl_swap() {
  const int t1[] = {0, 1, 2, 3, 4, 5};
  const int t2[] = {10, 11, 12};
  const int empty[] = {-1};  // an empty list
  for (int m = 0; m < 2; ++m) {
    swap_case(t1, t2, m != 0);
    swap_case(t1, empty, m != 0);
    swap_case(empty, t2, m != 0);
    swap_case(empty, empty, m != 0);
  }
  return true;
}

static void test_forward_list_swap(void) {
  fl_swap();
  CONSTEXPR_TEST(fl_swap);
}

// forwardlist.erasure/erase.pass, erase_if.pass

typedef filled<C> S;

TEST_CONSTEXPR20 bool erase0(std::initializer_list<int> s, int val, std::initializer_list<int> expected, std::size_t expected_erased_count) {
  S l(s);
  ASSERT_SAME_TYPE(C::size_type, decltype(erase(l.c, val)));
  CHECK(expected_erased_count == erase(l.c, val));
  CHECK(equals(l.c, expected));
  CHECK(consistent(l.c));
  return true;
}

TEST_CONSTEXPR20 bool fl_erase() {
  erase0({}, 1, {}, 0);
  erase0({1}, 1, {}, 1);
  erase0({1}, 2, {1}, 0);
  erase0({1, 2}, 1, {2}, 1);
  erase0({1, 2}, 2, {1}, 1);
  erase0({1, 2}, 3, {1, 2}, 0);
  erase0({1, 1}, 1, {}, 2);
  erase0({1, 1}, 3, {1, 1}, 0);
  erase0({1, 2, 3}, 1, {2, 3}, 1);
  erase0({1, 2, 3}, 2, {1, 3}, 1);
  erase0({1, 2, 3}, 3, {1, 2}, 1);
  erase0({1, 2, 3}, 4, {1, 2, 3}, 0);
  erase0({1, 1, 1}, 1, {}, 3);
  erase0({1, 1, 1}, 2, {1, 1, 1}, 0);
  erase0({1, 1, 2}, 1, {2}, 2);
  erase0({1, 1, 2}, 2, {1, 1}, 1);
  erase0({1, 1, 2}, 3, {1, 1, 2}, 0);
  erase0({1, 2, 2}, 1, {2, 2}, 1);
  erase0({1, 2, 2}, 2, {1}, 2);
  erase0({1, 2, 2}, 3, {1, 2, 2}, 0);
  return true;
}

static void test_forward_list_erase(void) {
  fl_erase();
  CONSTEXPR_TEST(fl_erase);
}

struct is {
  int n;
  TEST_CONSTEXPR20 bool operator()(const T &v) const {
    return v == n;
  }
};

struct constant {
  bool b;
  TEST_CONSTEXPR20 bool operator()(const T &) const {
    return b;
  }
};

template<class P> TEST_CONSTEXPR20 bool erase_if0(std::initializer_list<int> s, P p, std::initializer_list<int> expected, std::size_t expected_erased_count) {
  S l(s);
  ASSERT_SAME_TYPE(C::size_type, decltype(erase_if(l.c, p)));
  CHECK(expected_erased_count == erase_if(l.c, p));
  CHECK(equals(l.c, expected));
  CHECK(consistent(l.c));
  return true;
}

TEST_CONSTEXPR20 bool fl_erase_if() {
  erase_if0({}, is{1}, {}, 0);
  erase_if0({1}, is{1}, {}, 1);
  erase_if0({1}, is{2}, {1}, 0);
  erase_if0({1, 2}, is{1}, {2}, 1);
  erase_if0({1, 2}, is{2}, {1}, 1);
  erase_if0({1, 2}, is{3}, {1, 2}, 0);
  erase_if0({1, 1}, is{1}, {}, 2);
  erase_if0({1, 1}, is{3}, {1, 1}, 0);
  erase_if0({1, 2, 3}, is{1}, {2, 3}, 1);
  erase_if0({1, 2, 3}, is{2}, {1, 3}, 1);
  erase_if0({1, 2, 3}, is{3}, {1, 2}, 1);
  erase_if0({1, 2, 3}, is{4}, {1, 2, 3}, 0);
  erase_if0({1, 1, 1}, is{1}, {}, 3);
  erase_if0({1, 1, 1}, is{2}, {1, 1, 1}, 0);
  erase_if0({1, 1, 2}, is{1}, {2}, 2);
  erase_if0({1, 1, 2}, is{2}, {1, 1}, 1);
  erase_if0({1, 1, 2}, is{3}, {1, 1, 2}, 0);
  erase_if0({1, 2, 2}, is{1}, {2, 2}, 1);
  erase_if0({1, 2, 2}, is{2}, {1}, 2);
  erase_if0({1, 2, 2}, is{3}, {1, 2, 2}, 0);
  erase_if0({1, 2, 3}, constant{true}, {}, 3);
  erase_if0({1, 2, 3}, constant{false}, {1, 2, 3}, 0);
  return true;
}

static void test_forward_list_erase_if(void) {
  fl_erase_if();
  CONSTEXPR_TEST(fl_erase_if);
}

// types.compile.pass

static_assert(std::is_same<C::value_type, T>::value, "");
static_assert(std::is_same<C::reference, T &>::value, "");
static_assert(std::is_same<C::const_reference, const T &>::value, "");
static_assert(std::is_same<C::pointer, T *>::value, "");
static_assert(std::is_same<C::const_pointer, const T *>::value, "");
static_assert(std::is_same<C::size_type, std::size_t>::value, "");
static_assert(std::is_same<C::difference_type, std::ptrdiff_t>::value, "");
static_assert(std::is_same<std::iterator_traits<C::iterator>::iterator_category, std::forward_iterator_tag>::value, "");
static_assert(std::is_same<std::iterator_traits<C::iterator>::value_type, T>::value, "");
static_assert(std::is_same<std::iterator_traits<C::iterator>::reference, T &>::value, "");
static_assert(std::is_same<std::iterator_traits<C::const_iterator>::reference, const T &>::value, "");
static_assert(std::is_same<std::iterator_traits<C::const_iterator>::pointer, const T *>::value, "");

}  // namespace

void run_forward_list_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_forward_list_default);
  RUN_TEST(test_forward_list_ctor_iter_iter);
  RUN_TEST(test_forward_list_from_range);
  RUN_TEST(test_forward_list_move);
  RUN_TEST(test_forward_list_assign_move);
  RUN_TEST(test_forward_list_assign_iter_iter);
  RUN_TEST(test_forward_list_assign_range);
  RUN_TEST(test_forward_list_incomplete);
  RUN_TEST(test_forward_list_max_size_empty);
  RUN_TEST(test_forward_list_front);
  RUN_TEST(test_forward_list_before_begin);
  RUN_TEST(test_forward_list_iterators);
  RUN_TEST(test_forward_list_clear);
  RUN_TEST(test_forward_list_erase_after_one);
  RUN_TEST(test_forward_list_erase_after_many);
  RUN_TEST(test_forward_list_insert_after_const);
  RUN_TEST(test_forward_list_insert_after_iter_iter);
  RUN_TEST(test_forward_list_insert_range_after);
  RUN_TEST(test_forward_list_push_pop_front);
  RUN_TEST(test_forward_list_equal_relational);
#if __cplusplus >= 202002L
  RUN_TEST(test_forward_list_three_way);
#endif
  RUN_TEST(test_forward_list_swap);
  RUN_TEST(test_forward_list_erase);
  RUN_TEST(test_forward_list_erase_if);
}
