//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/containers/sequences/forwardlist/forwardlist.ops to C++11 and
// ntd::intrusive_forward_list, as forward_list.cpp is.  Each test also checks the tail, which
// std::forward_list does not have.  The LWG 526 cases for remove_if and unique are left out: they
// check that an element destroyed during the operation is not used, and these lists destroy none.

#include "support.h"

#include <functional>
#include <iterator>
#include <utility>

namespace {

typedef node T;
typedef ntd::intrusive_forward_list<T> C;

// merge_lvalue.pass, merge_rvalue.pass, merge_lvalue_pred.pass, merge_rvalue_pred.pass

struct value : ntd::forward_list_hook<> {
  int a;
  int b;
  TEST_CONSTEXPR20 value(int a_ = 0, int b_ = 0) : a(a_), b(b_) {}
  friend TEST_CONSTEXPR20 bool operator<(const value &lhs, const value &rhs) {
    return lhs.a < rhs.a;
  }
  friend TEST_CONSTEXPR20 bool operator>(const value &lhs, const value &rhs) {
    return lhs.a > rhs.a;
  }
  friend TEST_CONSTEXPR20 bool operator==(const value &lhs, const value &rhs) {
    return lhs.a == rhs.a && lhs.b == rhs.b;
  }
};

struct greater {
  template<class U> TEST_CONSTEXPR20 bool operator()(const U &x, const U &y) const {
    return x > y;
  }
};

template<bool Rvalue> TEST_CONSTEXPR20 bool fl_merge() {
  {  // Basic merge operation.
    T t1[] = {3, 5, 6, 7, 12, 13};
    T t2[] = {0, 1, 2, 4, 8, 9, 10, 11, 14, 15};
    C c1(std::begin(t1), std::end(t1));
    C c2(std::begin(t2), std::end(t2));
    if (Rvalue) {
      c1.merge(std::move(c2));
    } else {
      c1.merge(c2);
    }
    CHECK(c2.empty());
    CHECK(equals(c1, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}));
    CHECK(consistent(c1));
    CHECK(consistent(c2));
  }
  {  // Pointers, references, and iterators should remain valid after merging.
    T to[3] = {0, 1, 2};
    C c2(std::begin(to), std::end(to));
    C::iterator io[3] = {c2.begin(), ++c2.begin(), ++ ++c2.begin()};
    T *po[3] = {&*io[0], &*io[1], &*io[2]};
    C c1;
    c1.merge(c2);
    CHECK(c2.empty());
    for (std::size_t i = 0; i < 3; ++i) {
      CHECK(to[i] == *io[i]);
      CHECK(to[i] == *po[i]);
      CHECK(&to[i] == po[i]);
    }
    CHECK(consistent(c1));
  }
  {  // Sorting is stable.
    value t1[] = {{0, 0}, {2, 0}, {3, 0}};
    value t2[] = {{0, 1}, {1, 1}, {2, 1}, {4, 1}};
    value t3[] = {{0, 0}, {0, 1}, {1, 1}, {2, 0}, {2, 1}, {3, 0}, {4, 1}};
    ntd::intrusive_forward_list<value> c1(std::begin(t1), std::end(t1));
    ntd::intrusive_forward_list<value> c2(std::begin(t2), std::end(t2));
    if (Rvalue) {
      c1.merge(std::move(c2));
    } else {
      c1.merge(c2);
    }
    CHECK(c2.empty());
    ntd::intrusive_forward_list<value> c3(std::begin(t3), std::end(t3));
    CHECK(c1 == c3);
    CHECK(consistent(c1));
  }
  {  // LWG3088: Make sure self-merging does nothing.
    T a[] = {1, 2, 3, 4, 5};
    C c(std::begin(a), std::end(a));
    c.merge(c);
    CHECK(equals(c, {1, 2, 3, 4, 5}));
    CHECK(consistent(c));
  }
  return true;
}

template<bool Rvalue> TEST_CONSTEXPR20 bool fl_merge_pred() {
  {  // Basic merge operation.
    T t1[] = {13, 12, 7, 6, 5, 3};
    T t2[] = {15, 14, 11, 10, 9, 8, 4, 2, 1, 0};
    C c1(std::begin(t1), std::end(t1));
    C c2(std::begin(t2), std::end(t2));
    if (Rvalue) {
      c1.merge(std::move(c2), greater());
    } else {
      c1.merge(c2, greater());
    }
    CHECK(c2.empty());
    CHECK(equals(c1, {15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0}));
    CHECK(consistent(c1));
  }
  {  // Pointers, references, and iterators should remain valid after merging.
    T to[3] = {2, 1, 0};
    C c2(std::begin(to), std::end(to));
    C::iterator io[3] = {c2.begin(), ++c2.begin(), ++ ++c2.begin()};
    T *po[3] = {&*io[0], &*io[1], &*io[2]};
    C c1;
    c1.merge(c2, greater());
    CHECK(c2.empty());
    for (std::size_t i = 0; i < 3; ++i) {
      CHECK(to[i] == *io[i]);
      CHECK(to[i] == *po[i]);
    }
    CHECK(consistent(c1));
  }
  {  // Sorting is stable.
    value t1[] = {{3, 0}, {2, 0}, {0, 0}};
    value t2[] = {{4, 1}, {2, 1}, {1, 1}, {0, 1}};
    value t3[] = {{4, 1}, {3, 0}, {2, 0}, {2, 1}, {1, 1}, {0, 0}, {0, 1}};
    ntd::intrusive_forward_list<value> c1(std::begin(t1), std::end(t1));
    ntd::intrusive_forward_list<value> c2(std::begin(t2), std::end(t2));
    if (Rvalue) {
      c1.merge(std::move(c2), greater());
    } else {
      c1.merge(c2, greater());
    }
    CHECK(c2.empty());
    ntd::intrusive_forward_list<value> c3(std::begin(t3), std::end(t3));
    CHECK(c1 == c3);
    CHECK(consistent(c1));
  }
  {  // LWG3088: Make sure self-merging does nothing.
    T a[] = {5, 4, 3, 2, 1};
    C c(std::begin(a), std::end(a));
    c.merge(c, greater());
    CHECK(equals(c, {5, 4, 3, 2, 1}));
  }
  return true;
}

static void test_forward_list_merge(void) {
  fl_merge<false>();
  fl_merge<true>();
  CONSTEXPR_TEST(fl_merge<false>);
  CONSTEXPR_TEST(fl_merge<true>);
}

static void test_forward_list_merge_pred(void) {
  fl_merge_pred<false>();
  fl_merge_pred<true>();
  CONSTEXPR_TEST(fl_merge_pred<false>);
  CONSTEXPR_TEST(fl_merge_pred<true>);
}

// remove.pass

TEST_CONSTEXPR20 void do_remove(C &l, const T &value, C::size_type expected) {
  C::size_type old_size = static_cast<C::size_type>(std::distance(l.begin(), l.end()));
  ASSERT_SAME_TYPE(decltype(l.remove(value)), C::size_type);
  CHECK(l.remove(value) == expected);
  CHECK(old_size - static_cast<C::size_type>(std::distance(l.begin(), l.end())) == expected);
  CHECK(consistent(l));
}

TEST_CONSTEXPR20 bool fl_remove() {
  {
    filled<C> c1({0, 5, 5, 0, 0, 0, 5});
    do_remove(c1.c, 0, 4);
    CHECK(equals(c1.c, {5, 5, 5}));
  }
  {
    filled<C> c1({0, 0, 0, 0});
    do_remove(c1.c, 0, 4);
    CHECK(c1.c.empty());
  }
  {
    filled<C> c1({5, 5, 5});
    do_remove(c1.c, 0, 0);
    CHECK(equals(c1.c, {5, 5, 5}));
  }
  {
    C c1;
    do_remove(c1, 0, 0);
    CHECK(c1.empty());
  }
  {
    filled<C> c1({5, 5, 5, 0});
    do_remove(c1.c, 0, 1);
    CHECK(equals(c1.c, {5, 5, 5}));
  }
  {  // LWG issue #526
    filled<C> c1({1, 2, 1, 3, 5, 8, 11});
    do_remove(c1.c, c1.c.front(), 2);
    CHECK(equals(c1.c, {2, 3, 5, 8, 11}));
  }
  {
    filled<C> c1({1, 2, 1, 3, 5, 8, 11, 1});
    do_remove(c1.c, c1.c.front(), 3);
    CHECK(equals(c1.c, {2, 3, 5, 8, 11}));
  }
  return true;
}

static void test_forward_list_remove(void) {
  fl_remove();
  CONSTEXPR_TEST(fl_remove);
}

// remove_if.pass

struct counting_less_than_3 {
  std::size_t *count;
  TEST_CONSTEXPR20 bool operator()(const T &i) const {
    ++*count;
    return i < 3;
  }
};

TEST_CONSTEXPR20 void do_remove_if(C &l, std::initializer_list<int> expected_list, C::size_type expected) {
  C::size_type old_size = static_cast<C::size_type>(std::distance(l.begin(), l.end()));
  std::size_t count = 0;
  ASSERT_SAME_TYPE(decltype(l.remove_if(counting_less_than_3{&count})), C::size_type);
  CHECK(l.remove_if(counting_less_than_3{&count}) == expected);
  CHECK(old_size - static_cast<C::size_type>(std::distance(l.begin(), l.end())) == expected);
  CHECK(count == old_size);
  CHECK(equals(l, expected_list));
  CHECK(consistent(l));
}

TEST_CONSTEXPR20 bool fl_remove_if() {
  {
    filled<C> c1({0, 5, 5, 0, 0, 0, 5});
    do_remove_if(c1.c, {5, 5, 5}, 4);
  }
  {
    filled<C> c1({0, 0, 0, 0});
    do_remove_if(c1.c, {}, 4);
  }
  {
    filled<C> c1({5, 5, 5});
    do_remove_if(c1.c, {5, 5, 5}, 0);
  }
  {
    C c1;
    do_remove_if(c1, {}, 0);
  }
  {
    filled<C> c1({5, 5, 5, 0});
    do_remove_if(c1.c, {5, 5, 5}, 1);
  }
  return true;
}

static void test_forward_list_remove_if(void) {
  fl_remove_if();
  CONSTEXPR_TEST(fl_remove_if);
}

// reverse.pass

TEST_CONSTEXPR20 bool fl_reverse() {
  for (int N = 0; N < 10; ++N) {
    T n[10];
    C c;
    for (int i = 0; i < N; ++i) {
      n[i].v = i;
      c.push_front(n[i]);
    }
    c.reverse();
    ASSERT_NOEXCEPT(c.reverse());
    CHECK(std::distance(c.begin(), c.end()) == N);
    C::const_iterator j = c.begin();
    for (int i = 0; i < N; ++i, ++j) {
      CHECK(*j == i);
    }
    CHECK(consistent(c));
  }
  return true;
}

static void test_forward_list_reverse(void) {
  fl_reverse();
  CONSTEXPR_TEST(fl_reverse);
}

// sort.pass, sort_pred.pass

// A Fisher-Yates shuffle with a linear congruential generator, in place of std::shuffle with
// std::mt19937, so the tests also run in constant evaluation.
template<class E> TEST_CONSTEXPR20 void shuffle(E *first, int n) {
  unsigned long x = 1;
  for (int i = n - 1; i > 0; --i) {
    x = (x * 1103515245ul + 12345ul) & 0x7ffffffful;
    int j = static_cast<int>(x % static_cast<unsigned long>(i + 1));
    E t = first[i];
    first[i] = first[j];
    first[j] = t;
  }
}

struct payload : ntd::forward_list_hook<> {
  int val;
  int side;
  TEST_CONSTEXPR20 payload(int v = 0) : val(v), side(0) {}
  TEST_CONSTEXPR20 bool operator<(const payload &rhs) const {
    return val < rhs.val;
  }
};

struct payload_greater {
  TEST_CONSTEXPR20 bool operator()(const payload &lhs, const payload &rhs) const {
    return lhs.val > rhs.val;
  }
};

template<bool Pred> TEST_CONSTEXPR20 bool fl_sort() {
  for (int N = 0; N < 40; ++N) {
    T v[40];
    for (int i = 0; i < N; ++i) {
      v[i].v = i;
    }
    shuffle(v, N);
    C c(v, v + N);
    if (Pred) {
      c.sort(greater());
    } else {
      c.sort();
    }
    CHECK(std::distance(c.begin(), c.end()) == N);
    C::const_iterator j = c.begin();
    for (int i = 0; i < N; ++i, ++j) {
      CHECK(*j == (Pred ? N - 1 - i : i));
    }
    CHECK(consistent(c));
  }
  for (int N = 0; N < 40; ++N) {  // test_stable
    payload v[40];
    for (int i = 0; i < N; ++i) {
      v[i].val = i / 2;
    }
    shuffle(v, N);
    for (int i = 0; i < N; ++i) {
      v[i].side = i;
    }
    ntd::intrusive_forward_list<payload> c(v, v + N);
    if (Pred) {
      c.sort(payload_greater());
    } else {
      c.sort();
    }
    CHECK(std::distance(c.begin(), c.end()) == N);
    auto j = c.cbegin();
    for (int i = 0; i < N; ++i, ++j) {
      CHECK(j->val == (Pred ? (N - 1 - i) / 2 : i / 2));
    }
    for (auto it = c.cbegin(); it != c.cend(); ++it) {
      auto next = std::next(it);
      if (next != c.end() && it->val == next->val) {
        CHECK(it->side < next->side);
      }
    }
    CHECK(consistent(c));
  }
  return true;
}

static void test_forward_list_sort(void) {
  fl_sort<false>();
  CONSTEXPR_TEST(fl_sort<false>);
}

static void test_forward_list_sort_pred(void) {
  fl_sort<true>();
  CONSTEXPR_TEST(fl_sort<true>);
}

// splice_after_flist.pass

constexpr int t1[] = {0, 1, 2, 3, 4, 5, 6, 7};
constexpr int t2[] = {10, 11, 12, 13, 14, 15};
constexpr std::ptrdiff_t size_t1 = sizeof(t1) / sizeof(t1[0]);
constexpr std::ptrdiff_t size_t2 = sizeof(t2) / sizeof(t2[0]);

TEST_CONSTEXPR20 void testd_flist(const C &c, int p, int l) {
  C::const_iterator i = c.begin();
  int n1 = 0;
  for (; n1 < p; ++n1, ++i) {
    CHECK(*i == t1[n1]);
  }
  for (int n2 = 0; n2 < l; ++n2, ++i) {
    CHECK(*i == t2[n2]);
  }
  for (; n1 < size_t1; ++n1, ++i) {
    CHECK(*i == t1[n1]);
  }
  CHECK(std::distance(c.begin(), c.end()) == size_t1 + l);
  CHECK(consistent(c));
}

TEST_CONSTEXPR20 bool fl_splice_after_flist() {
  for (int l = 0; l <= size_t2; ++l) {
    for (int p = 0; p <= size_t1; ++p) {
      nodes<size_t1> n1(t1);
      nodes<size_t2> n2(t2);
      C c1(n1.begin(), n1.end());
      C c2(n2.begin(), n2.begin() + l);
      c1.splice_after(std::next(c1.cbefore_begin(), p), std::move(c2));
      testd_flist(c1, p, l);
      CHECK(c2.empty());
      CHECK(consistent(c2));
    }
  }
  return true;
}

static void test_forward_list_splice_after_flist(void) {
  fl_splice_after_flist();
  CONSTEXPR_TEST(fl_splice_after_flist);
}

// splice_after_one.pass

constexpr int t2_one[] = {10, 11, 12};
constexpr std::ptrdiff_t size_t2_one = sizeof(t2_one) / sizeof(t2_one[0]);

TEST_CONSTEXPR20 void testd_one(const C &c, int p, int f) {
  C::const_iterator i = c.begin();
  int n1 = 0;
  for (; n1 < p; ++n1, ++i) {
    CHECK(*i == t1[n1]);
  }
  for (int n2 = f; n2 < f + 1; ++n2, ++i) {
    CHECK(*i == t2_one[n2]);
  }
  for (; n1 < size_t1; ++n1, ++i) {
    CHECK(*i == t1[n1]);
  }
  CHECK(std::distance(c.begin(), c.end()) == size_t1 + 1);
  CHECK(consistent(c));
}

TEST_CONSTEXPR20 void tests_one(const C &c, int p, int f) {
  C::const_iterator i = c.begin();
  int n = 0;
  if (p == f || p == f + 1) {
    for (n = 0; n < size_t1; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
  } else if (p < f) {
    for (n = 0; n < p; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = f; n < f + 1; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = p; n < f; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = f + 1; n < size_t1; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
  } else {  // p > f+1
    for (n = 0; n < f; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = f + 1; n < p; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = f; n < f + 1; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = p; n < size_t1; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
  }
  CHECK(std::distance(c.begin(), c.end()) == size_t1);
  CHECK(consistent(c));
}

TEST_CONSTEXPR20 bool fl_splice_after_one() {
  // splicing different containers
  for (int f = 0; f <= size_t2_one - 1; ++f) {
    for (int p = 0; p <= size_t1; ++p) {
      nodes<size_t1> n1(t1);
      nodes<size_t2_one> n2(t2_one);
      C c1(n1.begin(), n1.end());
      C c2(n2.begin(), n2.end());
      c1.splice_after(std::next(c1.cbefore_begin(), p), std::move(c2), std::next(c2.cbefore_begin(), f));
      testd_one(c1, p, f);
      CHECK(consistent(c2));
    }
  }
  // splicing within same container
  for (int f = 0; f <= size_t1 - 1; ++f) {
    for (int p = 0; p <= size_t1; ++p) {
      nodes<size_t1> n1(t1);
      C c1(n1.begin(), n1.end());
      c1.splice_after(std::next(c1.cbefore_begin(), p), std::move(c1), std::next(c1.cbefore_begin(), f));
      tests_one(c1, p, f);
    }
  }
  return true;
}

static void test_forward_list_splice_after_one(void) {
  fl_splice_after_one();
  CONSTEXPR_TEST(fl_splice_after_one);
}

// splice_after_range.pass

TEST_CONSTEXPR20 void testd_range(const C &c, std::ptrdiff_t p, std::ptrdiff_t f, std::ptrdiff_t l) {
  C::const_iterator i = c.begin();
  std::ptrdiff_t n1 = 0;
  for (; n1 < p; ++n1, ++i) {
    CHECK(*i == t1[n1]);
  }
  for (std::ptrdiff_t n2 = f; n2 < l - 1; ++n2, ++i) {
    CHECK(*i == t2[n2]);
  }
  for (; n1 < size_t1; ++n1, ++i) {
    CHECK(*i == t1[n1]);
  }
  CHECK(std::distance(c.begin(), c.end()) == size_t1 + (l > f + 1 ? l - 1 - f : 0));
  CHECK(consistent(c));
}

TEST_CONSTEXPR20 void tests_range(const C &c, std::ptrdiff_t p, std::ptrdiff_t f, std::ptrdiff_t l) {
  C::const_iterator i = c.begin();
  std::ptrdiff_t n = 0;
  std::ptrdiff_t d = l > f + 1 ? l - 1 - f : 0;
  if (d == 0 || p == f) {
    for (n = 0; n < size_t1; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
  } else if (p < f) {
    for (n = 0; n < p; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = f; n < l - 1; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = p; n < f; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = l - 1; n < size_t1; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
  } else {  // p > f
    for (n = 0; n < f; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = l - 1; n < p; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = f; n < l - 1; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
    for (n = p; n < size_t1; ++n, ++i) {
      CHECK(*i == t1[n]);
    }
  }
  CHECK(std::distance(c.begin(), c.end()) == size_t1);
  CHECK(consistent(c));
}

TEST_CONSTEXPR20 bool fl_splice_after_range() {
  for (std::ptrdiff_t f = 0; f <= size_t2 + 1; ++f) {
    for (std::ptrdiff_t l = f; l <= size_t2 + 1; ++l) {
      for (std::ptrdiff_t p = 0; p <= size_t1; ++p) {
        nodes<size_t1> n1(t1);
        nodes<size_t2> n2(t2);
        C c1(n1.begin(), n1.end());
        C c2(n2.begin(), n2.end());
        c1.splice_after(std::next(c1.cbefore_begin(), p), std::move(c2), std::next(c2.cbefore_begin(), f), std::next(c2.cbefore_begin(), l));
        testd_range(c1, p, f, l);
        CHECK(consistent(c2));
      }
    }
  }
  for (std::ptrdiff_t f = 0; f <= size_t1 + 1; ++f) {
    for (std::ptrdiff_t l = f; l <= size_t1; ++l) {
      for (std::ptrdiff_t p = 0; p <= f; ++p) {
        nodes<size_t1> n1(t1);
        C c1(n1.begin(), n1.end());
        c1.splice_after(std::next(c1.cbefore_begin(), p), std::move(c1), std::next(c1.cbefore_begin(), f), std::next(c1.cbefore_begin(), l));
        tests_range(c1, p, f, l);
      }
      for (std::ptrdiff_t p = l; p <= size_t1; ++p) {
        nodes<size_t1> n1(t1);
        C c1(n1.begin(), n1.end());
        c1.splice_after(std::next(c1.cbefore_begin(), p), std::move(c1), std::next(c1.cbefore_begin(), f), std::next(c1.cbefore_begin(), l));
        tests_range(c1, p, f, l);
      }
    }
  }
  return true;
}

static void test_forward_list_splice_after_range(void) {
  fl_splice_after_range();
  CONSTEXPR_TEST(fl_splice_after_range);
}

// unique.pass, unique_pred.pass

TEST_CONSTEXPR20 bool g(const T &x, const T &y) {
  return x == y;
}

template<bool Pred> TEST_CONSTEXPR20 void do_unique(std::initializer_list<int> before, std::initializer_list<int> after, C::size_type expected) {
  filled<C> l(before);
  C::size_type old_size = static_cast<C::size_type>(std::distance(l.c.begin(), l.c.end()));
  if (Pred) {
    ASSERT_SAME_TYPE(decltype(l.c.unique(g)), C::size_type);
    CHECK(l.c.unique(g) == expected);
  } else {
    ASSERT_SAME_TYPE(decltype(l.c.unique()), C::size_type);
    CHECK(l.c.unique() == expected);
  }
  CHECK(old_size - static_cast<C::size_type>(std::distance(l.c.begin(), l.c.end())) == expected);
  CHECK(equals(l.c, after));
  CHECK(consistent(l.c));
}

template<bool Pred> TEST_CONSTEXPR20 bool fl_unique() {
  do_unique<Pred>({0, 5, 5, 0, 0, 0, 5}, {0, 5, 0, 5}, 3);
  do_unique<Pred>({0, 0, 0, 0}, {0}, 3);
  do_unique<Pred>({5, 5, 5}, {5}, 2);
  do_unique<Pred>({}, {}, 0);
  do_unique<Pred>({5, 5, 5, 0}, {5, 0}, 2);
  return true;
}

static void test_forward_list_unique(void) {
  fl_unique<false>();
  CONSTEXPR_TEST(fl_unique<false>);
}

static void test_forward_list_unique_pred(void) {
  fl_unique<true>();
  CONSTEXPR_TEST(fl_unique<true>);
}

}  // namespace

void run_forward_list_ops_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_forward_list_merge);
  RUN_TEST(test_forward_list_merge_pred);
  RUN_TEST(test_forward_list_remove);
  RUN_TEST(test_forward_list_remove_if);
  RUN_TEST(test_forward_list_reverse);
  RUN_TEST(test_forward_list_sort);
  RUN_TEST(test_forward_list_sort_pred);
  RUN_TEST(test_forward_list_splice_after_flist);
  RUN_TEST(test_forward_list_splice_after_one);
  RUN_TEST(test_forward_list_splice_after_range);
  RUN_TEST(test_forward_list_unique);
  RUN_TEST(test_forward_list_unique_pred);
}
