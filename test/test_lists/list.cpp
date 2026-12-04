//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/containers/sequences/list to C++11 and ntd::intrusive_list, as
// forward_list.cpp is.  list.ops is in list_ops.cpp.

#include "support.h"

#include <iterator>
#include <type_traits>
#include <utility>

namespace {

typedef node T;
typedef ntd::intrusive_list<T> C;

// list.cons/default.pass, default_noexcept.pass, dtor_noexcept.pass, move_noexcept.pass,
// move_assign_noexcept.compile.pass

static_assert(std::is_nothrow_default_constructible<C>::value, "");
static_assert(std::is_nothrow_destructible<C>::value, "");
static_assert(std::is_nothrow_move_constructible<C>::value, "");
static_assert(std::is_nothrow_move_assignable<C>::value, "");
static_assert(!std::is_copy_constructible<C>::value, "");
static_assert(!std::is_copy_assignable<C>::value, "");

TEST_CONSTEXPR20 bool l_default() {
  {
    C l;
    CHECK(l.size() == 0);
    CHECK(std::distance(l.begin(), l.end()) == 0);
  }
  {
    C l = {};
    CHECK(l.size() == 0);
    CHECK(std::distance(l.begin(), l.end()) == 0);
  }
  return true;
}

static void test_list_default(void) {
  l_default();
  CONSTEXPR_TEST(l_default);
}

// list.cons/dtor.pass: destroying a list unlinks its elements and destroys none.

TEST_CONSTEXPR20 bool l_dtor() {
  T t[] = {1, 2, 3};
  {
    C c(std::begin(t), std::end(t));
    for (T &e : t) {
      CHECK(e.ntd::list_hook<>::is_linked());
    }
  }
  for (T &e : t) {
    CHECK(!e.ntd::list_hook<>::is_linked());
  }
  CHECK(t[0] == 1 && t[1] == 2 && t[2] == 3);
  return true;
}

static void test_list_dtor(void) {
  l_dtor();
  CONSTEXPR_TEST(l_dtor);
}

// list.cons/input_iterator.pass

TEST_CONSTEXPR20 bool l_input_iterator() {
  {
    T a[] = {0, 1, 2, 3};
    C l(cpp17_input_iterator<T *>(a), cpp17_input_iterator<T *>(a + sizeof(a) / sizeof(a[0])));
    CHECK(l.size() == sizeof(a) / sizeof(a[0]));
    CHECK(std::distance(l.begin(), l.end()) == sizeof(a) / sizeof(a[0]));
    int j = 0;
    for (C::const_iterator i = l.begin(), e = l.end(); i != e; ++i, ++j) {
      CHECK(*i == j);
    }
    CHECK(consistent(l));
  }
  {
    T a[] = {0, 1, 2, 3};
    C l(a, a + sizeof(a) / sizeof(a[0]));
    CHECK(l.size() == sizeof(a) / sizeof(a[0]));
    int j = 0;
    for (C::const_iterator i = l.begin(), e = l.end(); i != e; ++i, ++j) {
      CHECK(*i == j);
    }
    CHECK(consistent(l));
  }
  return true;
}

static void test_list_input_iterator(void) {
  l_input_iterator();
  CONSTEXPR_TEST(l_input_iterator);
}

// list.cons/from_range.pass, deduct.pass

TEST_CONSTEXPR20 bool l_from_range() {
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
    CHECK(consistent(c));
  }
  return true;
}

static void test_list_from_range(void) {
  l_from_range();
  CONSTEXPR_TEST(l_from_range);
}

#if __cpp_deduction_guides >= 201703L
static_assert(std::is_same<decltype(ntd::intrusive_list(std::declval<T *>(), std::declval<T *>())), C>::value, "");
static_assert(std::is_same<decltype(ntd::intrusive_list(ntd::from_range, std::declval<T (&)[2]>())), C>::value, "");
#endif

// list.cons/move.pass, assign_move.pass

TEST_CONSTEXPR20 bool l_move() {
  {
    T a[] = {0, 1, 2, 3};
    C l(a, a + 4);
    C::iterator it = l.begin();
    C lo = std::move(l);
    CHECK(equals(lo, {0, 1, 2, 3}));
    CHECK(l.empty());
    CHECK(it == lo.begin());  // Iterators remain valid
    CHECK(consistent(lo));
    CHECK(consistent(l));
  }
  {
    T a[] = {4, 5, 6};
    T b[] = {0, 1, 2, 3};
    C l(b, b + 4);
    C::iterator it = l.begin();
    C lo(a, a + 3);
    lo = std::move(l);
    CHECK(equals(lo, {0, 1, 2, 3}));
    CHECK(l.empty());
    CHECK(it == lo.begin());
    CHECK(consistent(lo));
    CHECK(consistent(l));
    for (T &e : a) {
      CHECK(!e.ntd::list_hook<>::is_linked());
    }
  }
  return true;
}

static void test_list_move(void) {
  l_move();
  CONSTEXPR_TEST(l_move);
}

// incomplete_type.pass

struct A {
  ntd::intrusive_list<A> d;
  ntd::intrusive_list<A>::iterator it;
  ntd::intrusive_list<A>::reverse_iterator it2;
};

struct X : ntd::list_hook<> {
  ntd::intrusive_list<X> q;
};

TEST_CONSTEXPR20 bool l_incomplete() {
  A a;
  CHECK(a.d.size() == 0);
  a.it = a.d.begin();
  a.it2 = a.d.rend();
  X x;
  CHECK(x.q.empty());
  return true;
}

static void test_list_incomplete(void) {
  l_incomplete();
  CONSTEXPR_TEST(l_incomplete);
}

// list.capacity/empty.pass, size.pass, max_size.pass

TEST_CONSTEXPR20 bool l_capacity() {
  T t[3] = {1, 2, 3};
  C c;
  ASSERT_NOEXCEPT(c.empty());
  ASSERT_NOEXCEPT(c.size());
  ASSERT_NOEXCEPT(c.max_size());
  CHECK(c.empty());
  CHECK(c.size() == 0);
  CHECK(c.max_size() > 0);
  CHECK(c.max_size() <= static_cast<C::size_type>(std::numeric_limits<C::difference_type>::max()));
  c.push_back(t[0]);
  CHECK(!c.empty());
  CHECK(c.size() == 1);
  c.push_back(t[1]);
  CHECK(c.size() == 2);
  c.push_back(t[2]);
  CHECK(c.size() == 3);
  c.erase(c.begin());
  CHECK(c.size() == 2);
  c.erase(c.begin());
  CHECK(c.size() == 1);
  c.erase(c.begin());
  CHECK(c.size() == 0);
  CHECK(c.empty());
  return true;
}

static void test_list_capacity(void) {
  l_capacity();
  CONSTEXPR_TEST(l_capacity);
}

// iterators.pass, iterator_concept_conformance.compile.pass, range_concept_conformance.compile.pass

#if __cplusplus >= 202002L
static_assert(std::bidirectional_iterator<C::iterator>);
static_assert(!std::random_access_iterator<C::iterator>);
static_assert(std::indirectly_writable<C::iterator, T>);
static_assert(std::sentinel_for<C::iterator, C::iterator>);
static_assert(std::sentinel_for<C::iterator, C::const_iterator>);
static_assert(!std::sized_sentinel_for<C::iterator, C::iterator>);
static_assert(std::indirectly_movable<C::iterator, C::iterator>);
static_assert(std::indirectly_swappable<C::iterator, C::iterator>);
static_assert(std::bidirectional_iterator<C::const_iterator>);
static_assert(!std::indirectly_writable<C::const_iterator, T>);
static_assert(std::bidirectional_iterator<C::reverse_iterator>);
static_assert(std::ranges::bidirectional_range<C>);
static_assert(std::ranges::sized_range<C>);
static_assert(std::ranges::common_range<C>);
static_assert(std::ranges::bidirectional_range<const C>);
#endif

TEST_CONSTEXPR20 bool l_iterators() {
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
    --i;
    CHECK(*i == 0);
    CHECK(*c.rbegin() == 9);
    CHECK(*c.crbegin() == 9);
    CHECK(std::distance(c.rbegin(), c.rend()) == 10);
    CHECK(std::distance(c.crbegin(), c.crend()) == 10);
    CHECK(*std::prev(c.end()) == 9);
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

static void test_list_iterators(void) {
  l_iterators();
  CONSTEXPR_TEST(l_iterators);
}

// list.modifiers/clear.pass

TEST_CONSTEXPR20 bool l_clear() {
  T a[] = {1, 2, 3};
  C c(a, a + 3);
  ASSERT_NOEXCEPT(c.clear());
  c.clear();
  CHECK(c.empty());
  CHECK(consistent(c));
  return true;
}

static void test_list_clear(void) {
  l_clear();
  CONSTEXPR_TEST(l_clear);
}

// list.modifiers/erase_iter.pass

TEST_CONSTEXPR20 bool l_erase_iter() {
  T a1[] = {1, 2, 3};
  C l1(a1, a1 + 3);
  C::const_iterator i = l1.begin();
  ++i;
  C::iterator j = l1.erase(i);
  CHECK(l1.size() == 2);
  CHECK(std::distance(l1.begin(), l1.end()) == 2);
  CHECK(*j == 3);
  CHECK(*l1.begin() == 1);
  CHECK(*std::next(l1.begin()) == 3);
  CHECK(consistent(l1));
  j = l1.erase(j);
  CHECK(j == l1.end());
  CHECK(l1.size() == 1);
  CHECK(*l1.begin() == 1);
  CHECK(consistent(l1));
  j = l1.erase(l1.begin());
  CHECK(j == l1.end());
  CHECK(l1.size() == 0);
  CHECK(std::distance(l1.begin(), l1.end()) == 0);
  CHECK(consistent(l1));
  return true;
}

static void test_list_erase_iter(void) {
  l_erase_iter();
  CONSTEXPR_TEST(l_erase_iter);
}

// list.modifiers/erase_iter_iter.pass

TEST_CONSTEXPR20 bool l_erase_iter_iter() {
  {
    T a1[] = {1, 2, 3};
    C l1(a1, a1 + 3);
    C::iterator i = l1.erase(l1.cbegin(), l1.cbegin());
    CHECK(l1.size() == 3);
    CHECK(i == l1.begin());
  }
  {
    T a1[] = {1, 2, 3};
    C l1(a1, a1 + 3);
    C::iterator i = l1.erase(l1.cbegin(), std::next(l1.cbegin()));
    CHECK(equals(l1, {2, 3}));
    CHECK(i == l1.begin());
    CHECK(consistent(l1));
  }
  {
    T a1[] = {1, 2, 3};
    C l1(a1, a1 + 3);
    C::iterator i = l1.erase(l1.cbegin(), std::next(l1.cbegin(), 2));
    CHECK(equals(l1, {3}));
    CHECK(i == l1.begin());
    CHECK(consistent(l1));
  }
  {
    T a1[] = {1, 2, 3};
    C l1(a1, a1 + 3);
    C::iterator i = l1.erase(l1.cbegin(), std::next(l1.cbegin(), 3));
    CHECK(l1.size() == 0);
    CHECK(i == l1.begin());
    CHECK(consistent(l1));
  }
  return true;
}

static void test_list_erase_iter_iter(void) {
  l_erase_iter_iter();
  CONSTEXPR_TEST(l_erase_iter_iter);
}

// list.modifiers/insert_iter_iter_iter.pass

TEST_CONSTEXPR20 bool l_insert_iter_iter_iter() {
  T a1[] = {1, 2, 3};
  T a2[] = {4, 5, 6};
  C l1;
  C::iterator i = l1.insert(l1.begin(), a1, a1 + 3);
  CHECK(i == l1.begin());
  CHECK(l1.size() == 3);
  CHECK(equals(l1, {1, 2, 3}));
  i = std::next(l1.begin(), 2);
  i = l1.insert(i, a2, a2 + 3);
  CHECK(*i == 4);
  CHECK(l1.size() == 6);
  CHECK(equals(l1, {1, 2, 4, 5, 6, 3}));
  CHECK(consistent(l1));
  i = l1.insert(i, a2, a2);
  CHECK(*i == 4);
  CHECK(l1.size() == 6);
  return true;
}

static void test_list_insert_iter_iter_iter(void) {
  l_insert_iter_iter_iter();
  CONSTEXPR_TEST(l_insert_iter_iter_iter);
}

// list.modifiers/insert_iter_value.pass

TEST_CONSTEXPR20 bool l_insert_iter_value() {
  T a1[] = {1, 2, 3};
  T four(4);
  C l1(a1, a1 + 3);
  C::iterator i = l1.insert(std::next(l1.cbegin()), four);
  CHECK(i == std::next(l1.begin()));
  CHECK(l1.size() == 4);
  CHECK(std::distance(l1.begin(), l1.end()) == 4);
  CHECK(equals(l1, {1, 4, 2, 3}));
  CHECK(consistent(l1));
  l1.clear();
  return true;
}

static void test_list_insert_iter_value(void) {
  l_insert_iter_value();
  CONSTEXPR_TEST(l_insert_iter_value);
}

// list.modifiers/insert_range.pass, append_range.pass, prepend_range.pass, assign_range.pass

TEST_CONSTEXPR20 bool l_ranges() {
  T t[] = {0, 1, 2, 3, 4, 5};
  T u[] = {7, 8};
  C c;
  C::iterator i = c.insert_range(c.cend(), cpp17_range<T>(t, t));
  CHECK(i == c.end());
  CHECK(c.empty());
  i = c.insert_range(c.cend(), cpp17_range<T>(t, t + 2));
  CHECK(i == c.begin());
  CHECK(equals(c, {0, 1}));
  c.append_range(cpp17_range<T>(t + 2, t + 3));
  CHECK(equals(c, {0, 1, 2}));
  c.prepend_range(cpp17_range<T>(t + 3, t + 4));
  CHECK(equals(c, {3, 0, 1, 2}));
  i = c.insert_range(std::next(c.cbegin()), cpp17_range<T>(t + 4, t + 6));
  CHECK(i == std::next(c.begin()));
  CHECK(equals(c, {3, 4, 5, 0, 1, 2}));
  CHECK(consistent(c));
  c.assign_range(cpp17_range<T>(t + 1, t + 3));
  CHECK(equals(c, {1, 2}));
  CHECK(consistent(c));
  c.assign(u, u + 2);
  CHECK(equals(c, {7, 8}));
  CHECK(consistent(c));
  return true;
}

static void test_list_ranges(void) {
  l_ranges();
  CONSTEXPR_TEST(l_ranges);
}

// list.modifiers/pop_back.pass, pop_front.pass, push_back.pass, push_front.pass

TEST_CONSTEXPR20 bool l_push_pop() {
  {
    T a[] = {1, 2, 3};
    C c(a, a + 3);
    c.pop_back();
    CHECK(equals(c, {1, 2}));
    c.pop_back();
    CHECK(equals(c, {1}));
    c.pop_back();
    CHECK(c.empty());
    CHECK(consistent(c));
  }
  {
    T a[] = {1, 2, 3};
    C c(a, a + 3);
    c.pop_front();
    CHECK(equals(c, {2, 3}));
    c.pop_front();
    CHECK(equals(c, {3}));
    c.pop_front();
    CHECK(c.empty());
    CHECK(consistent(c));
  }
  {
    T a[5];
    C c;
    for (int i = 0; i < 5; ++i) {
      a[i].v = i;
      c.push_back(a[i]);
    }
    CHECK(equals(c, {0, 1, 2, 3, 4}));
    CHECK(c.back() == 4);
    CHECK(consistent(c));
  }
  {
    T a[5];
    C c;
    for (int i = 0; i < 5; ++i) {
      a[i].v = i;
      c.push_front(a[i]);
    }
    CHECK(equals(c, {4, 3, 2, 1, 0}));
    CHECK(c.front() == 4);
    CHECK(consistent(c));
  }
  return true;
}

static void test_list_push_pop(void) {
  l_push_pop();
  CONSTEXPR_TEST(l_push_pop);
}

// compare.pass, from test/support/test_comparisons.h

struct less_and_eq : ntd::list_hook<> {
  int value;
  TEST_CONSTEXPR20 less_and_eq(int v = 0) : value(v) {}
  friend TEST_CONSTEXPR20 bool operator==(const less_and_eq &l, const less_and_eq &r) {
    return l.value == r.value;
  }
  friend TEST_CONSTEXPR20 bool operator<(const less_and_eq &l, const less_and_eq &r) {
    return l.value < r.value;
  }
};

template<class L> TEST_CONSTEXPR20 bool test_comparisons(const L &t1, const L &t2, bool is_equal, bool is_less) {
  if (is_equal) {
    if (!(t1 == t2) || !(t2 == t1) || (t1 != t2) || (t2 != t1) || (t1 < t2) || (t2 < t1) || !(t1 <= t2) || !(t2 <= t1) || (t1 > t2) || (t2 > t1) || !(t1 >= t2)
        || !(t2 >= t1)) {
      return false;
    }
  } else if (is_less) {
    if ((t1 == t2) || (t2 == t1) || !(t1 != t2) || !(t2 != t1) || !(t1 < t2) || (t2 < t1) || !(t1 <= t2) || (t2 <= t1) || (t1 > t2) || !(t2 > t1) || (t1 >= t2)
        || !(t2 >= t1)) {
      return false;
    }
  } else {  // greater
    if ((t1 == t2) || (t2 == t1) || !(t1 != t2) || !(t2 != t1) || (t1 < t2) || !(t2 < t1) || (t1 <= t2) || !(t2 <= t1) || !(t1 > t2) || (t2 > t1) || !(t1 >= t2)
        || (t2 >= t1)) {
      return false;
    }
  }
  return true;
}

template<class E> TEST_CONSTEXPR20 bool compare_case(std::initializer_list<int> a, std::initializer_list<int> b, bool is_equal, bool is_less) {
  E na[3];
  E nb[3];
  std::size_t k = 0;
  for (int x : a) {
    na[k++] = E(x);
  }
  k = 0;
  for (int x : b) {
    nb[k++] = E(x);
  }
  const ntd::intrusive_list<E> l1(na, na + a.size());
  const ntd::intrusive_list<E> l2(nb, nb + b.size());
  return test_comparisons(l1, l2, is_equal, is_less);
}

template<class E> TEST_CONSTEXPR20 void compare_cases() {
  CHECK(compare_case<E>({}, {}, true, false));
  CHECK(compare_case<E>({1}, {1}, true, false));
  CHECK(compare_case<E>({1, 2, 3}, {1, 2, 3}, true, false));
  CHECK(compare_case<E>({1}, {}, false, false));
  CHECK(compare_case<E>({1}, {2}, false, true));
  CHECK(compare_case<E>({1, 2}, {1, 3}, false, true));
  CHECK(compare_case<E>({2, 2}, {1, 3}, false, false));
}

TEST_CONSTEXPR20 bool l_compare() {
  compare_cases<T>();
  compare_cases<less_and_eq>();
  return true;
}

static void test_list_compare(void) {
  l_compare();
  CONSTEXPR_TEST(l_compare);
}

// compare.three_way.pass

#if __cplusplus >= 202002L
struct weak : ntd::list_hook<> {
  int v;
  constexpr weak(int x = 0) : v(x) {}
  friend constexpr bool operator<(const weak &a, const weak &b) {
    return a.v < b.v;
  }
};

template<class E, class Order> constexpr bool three_way(std::initializer_list<int> a, std::initializer_list<int> b, Order expected) {
  E na[4];
  E nb[4];
  std::size_t k = 0;
  for (int x : a) {
    na[k++] = E(x);
  }
  k = 0;
  for (int x : b) {
    nb[k++] = E(x);
  }
  ntd::intrusive_list<E> ca(na, na + a.size());
  ntd::intrusive_list<E> cb(nb, nb + b.size());
  ASSERT_SAME_TYPE(decltype(ca <=> cb), Order);
  return (ca <=> cb) == expected;
}

constexpr bool l_three_way() {
  CHECK(three_way<T>({}, {}, std::strong_ordering::equal));
  CHECK(three_way<T>({1, 2}, {1, 2}, std::strong_ordering::equal));
  CHECK(three_way<T>({1, 2}, {1, 3}, std::strong_ordering::less));
  CHECK(three_way<T>({1, 3}, {1, 2}, std::strong_ordering::greater));
  CHECK(three_way<T>({1}, {1, 2}, std::strong_ordering::less));
  CHECK(three_way<weak>({1, 2}, {1, 2}, std::weak_ordering::equivalent));
  CHECK(three_way<weak>({2}, {1, 3}, std::weak_ordering::greater));
  return true;
}

static void test_list_three_way(void) {
  l_three_way();
  CONSTEXPR_TEST(l_three_way);
}
#endif

// list.special/swap.pass, swap_noexcept.pass

static_assert(noexcept(swap(std::declval<C &>(), std::declval<C &>())), "");
static_assert(noexcept(std::declval<C &>().swap(std::declval<C &>())), "");

TEST_CONSTEXPR20 bool l_swap() {
  {
    T a1[] = {1, 3, 7, 9, 10};
    T a2[] = {0, 2, 4, 5, 6, 8, 11};
    C c1(a1, a1 + 5);
    C c2(a2, a2 + 7);
    C::iterator it1 = c1.begin();
    C::const_iterator it2 = c2.begin();
    swap(c1, c2);
    CHECK(equals(c1, {0, 2, 4, 5, 6, 8, 11}));
    CHECK(equals(c2, {1, 3, 7, 9, 10}));
    CHECK(it1 == c2.begin());  // Iterators remain valid
    CHECK(it2 == c1.begin());  // Iterators remain valid
    CHECK(consistent(c1));
    CHECK(consistent(c2));
  }
  {
    T a2[] = {0, 2, 4, 5, 6, 8, 11};
    C c1;
    C c2(a2, a2 + 7);
    swap(c1, c2);
    CHECK(equals(c1, {0, 2, 4, 5, 6, 8, 11}));
    CHECK(c2.empty());
    CHECK(std::distance(c2.begin(), c2.end()) == 0);
    CHECK(consistent(c1));
    CHECK(consistent(c2));
  }
  {
    T a1[] = {1, 3, 7, 9, 10};
    C c1(a1, a1 + 5);
    C c2;
    c1.swap(c2);
    CHECK(c1.empty());
    CHECK(std::distance(c1.begin(), c1.end()) == 0);
    CHECK(equals(c2, {1, 3, 7, 9, 10}));
    CHECK(consistent(c1));
    CHECK(consistent(c2));
  }
  {
    C c1;
    C c2;
    swap(c1, c2);
    CHECK(c1.empty());
    CHECK(c2.empty());
    CHECK(consistent(c1));
    CHECK(consistent(c2));
  }
  return true;
}

static void test_list_swap(void) {
  l_swap();
  CONSTEXPR_TEST(l_swap);
}

// list.erasure/erase.pass, erase_if.pass

typedef filled<C> S;

TEST_CONSTEXPR20 void erase0(std::initializer_list<int> s, int val, std::initializer_list<int> expected, std::size_t expected_erased_count) {
  S l(s);
  ASSERT_SAME_TYPE(C::size_type, decltype(erase(l.c, val)));
  CHECK(expected_erased_count == erase(l.c, val));
  CHECK(equals(l.c, expected));
  CHECK(consistent(l.c));
}

struct is {
  int n;
  TEST_CONSTEXPR20 bool operator()(const T &v) const {
    return v == n;
  }
};

template<class P> TEST_CONSTEXPR20 void erase_if0(std::initializer_list<int> s, P p, std::initializer_list<int> expected, std::size_t expected_erased_count) {
  S l(s);
  ASSERT_SAME_TYPE(C::size_type, decltype(erase_if(l.c, p)));
  CHECK(expected_erased_count == erase_if(l.c, p));
  CHECK(equals(l.c, expected));
  CHECK(consistent(l.c));
}

TEST_CONSTEXPR20 bool l_erase() {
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
  erase_if0({}, is{1}, {}, 0);
  erase_if0({1}, is{1}, {}, 1);
  erase_if0({1}, is{2}, {1}, 0);
  erase_if0({1, 2}, is{1}, {2}, 1);
  erase_if0({1, 2}, is{2}, {1}, 1);
  erase_if0({1, 1}, is{1}, {}, 2);
  erase_if0({1, 2, 3}, is{2}, {1, 3}, 1);
  erase_if0({1, 2, 3}, is{3}, {1, 2}, 1);
  erase_if0({1, 1, 2}, is{1}, {2}, 2);
  erase_if0({1, 2, 2}, is{2}, {1}, 2);
  return true;
}

static void test_list_erase(void) {
  l_erase();
  CONSTEXPR_TEST(l_erase);
}

// types.compile.pass

static_assert(std::is_same<C::value_type, T>::value, "");
static_assert(std::is_same<C::reference, T &>::value, "");
static_assert(std::is_same<C::const_reference, const T &>::value, "");
static_assert(std::is_same<C::pointer, T *>::value, "");
static_assert(std::is_same<C::const_pointer, const T *>::value, "");
static_assert(std::is_same<C::size_type, std::size_t>::value, "");
static_assert(std::is_same<C::difference_type, std::ptrdiff_t>::value, "");
static_assert(std::is_same<C::reverse_iterator, std::reverse_iterator<C::iterator>>::value, "");
static_assert(std::is_same<C::const_reverse_iterator, std::reverse_iterator<C::const_iterator>>::value, "");
static_assert(std::is_same<std::iterator_traits<C::iterator>::iterator_category, std::bidirectional_iterator_tag>::value, "");
static_assert(std::is_same<std::iterator_traits<C::iterator>::value_type, T>::value, "");
static_assert(std::is_same<std::iterator_traits<C::const_iterator>::reference, const T &>::value, "");

}  // namespace

void run_list_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_list_default);
  RUN_TEST(test_list_dtor);
  RUN_TEST(test_list_input_iterator);
  RUN_TEST(test_list_from_range);
  RUN_TEST(test_list_move);
  RUN_TEST(test_list_incomplete);
  RUN_TEST(test_list_capacity);
  RUN_TEST(test_list_iterators);
  RUN_TEST(test_list_clear);
  RUN_TEST(test_list_erase_iter);
  RUN_TEST(test_list_erase_iter_iter);
  RUN_TEST(test_list_insert_iter_iter_iter);
  RUN_TEST(test_list_insert_iter_value);
  RUN_TEST(test_list_ranges);
  RUN_TEST(test_list_push_pop);
  RUN_TEST(test_list_compare);
#if __cplusplus >= 202002L
  RUN_TEST(test_list_three_way);
#endif
  RUN_TEST(test_list_swap);
  RUN_TEST(test_list_erase);
}
