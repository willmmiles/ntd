//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/containers/sequences/list/list.ops to C++11 and
// ntd::intrusive_list, as forward_list.cpp is.  The splice tests list every case of up to three
// elements one by one; here loops generate the same cases.

#include "support.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace {

typedef node T;
typedef ntd::intrusive_list<T> C;

struct greater {
  template<class U> TEST_CONSTEXPR20 bool operator()(const U &x, const U &y) const {
    return x > y;
  }
};

// merge.pass, merge_comp.pass

TEST_CONSTEXPR20 bool l_merge() {
  {
    T a1[] = {1, 3, 7, 9, 10};
    T a2[] = {0, 2, 4, 5, 6, 8, 11};
    C c1(a1, a1 + sizeof(a1) / sizeof(a1[0]));
    C c2(a2, a2 + sizeof(a2) / sizeof(a2[0]));
    c1.merge(c2);
    CHECK(equals(c1, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}));
    CHECK(c2.empty());
    CHECK(consistent(c1));
    CHECK(consistent(c2));
  }
  {
    T a1[] = {1, 3, 7, 9, 10};
    C c1(a1, a1 + sizeof(a1) / sizeof(a1[0]));
    c1.merge(c1);
    CHECK(equals(c1, {1, 3, 7, 9, 10}));
    CHECK(consistent(c1));
  }
  {
    T a1[] = {10, 9, 7, 3, 1};
    T a2[] = {11, 8, 6, 5, 4, 2, 0};
    C c1(a1, a1 + sizeof(a1) / sizeof(a1[0]));
    C c2(a2, a2 + sizeof(a2) / sizeof(a2[0]));
    c1.merge(std::move(c2), greater());
    CHECK(equals(c1, {11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0}));
    CHECK(c2.empty());
    CHECK(consistent(c1));
    CHECK(consistent(c2));
  }
  {
    T a1[] = {10, 9, 7, 3, 1};
    C c1(a1, a1 + sizeof(a1) / sizeof(a1[0]));
    c1.merge(c1, greater());
    CHECK(equals(c1, {10, 9, 7, 3, 1}));
  }
  return true;
}

static void test_list_merge(void) {
  l_merge();
  CONSTEXPR_TEST(l_merge);
}

// remove.pass

TEST_CONSTEXPR20 bool l_remove() {
  {
    filled<C> c({1, 2, 3, 4});
    CHECK(c.c.remove(3) == 1);
    ASSERT_SAME_TYPE(C::size_type, decltype(c.c.remove(3)));
    CHECK(equals(c.c, {1, 2, 4}));
    CHECK(consistent(c.c));
  }
  {  // LWG issue #526
    filled<C> c({1, 2, 1, 3, 5, 8, 11});
    c.c.remove(c.c.front());
    CHECK(equals(c.c, {2, 3, 5, 8, 11}));
    CHECK(consistent(c.c));
  }
  {
    filled<C> c({1, 2, 1, 3, 5, 8, 11, 1});
    CHECK(c.c.remove(c.c.front()) == 3);
    CHECK(equals(c.c, {2, 3, 5, 8, 11}));
    CHECK(consistent(c.c));
  }
  return true;
}

static void test_list_remove(void) {
  l_remove();
  CONSTEXPR_TEST(l_remove);
}

// remove_if.pass

struct counting_even {
  std::size_t *count;
  TEST_CONSTEXPR20 bool operator()(const T &i) const {
    ++*count;
    return i % 2 == 0;
  }
};

TEST_CONSTEXPR20 bool l_remove_if() {
  {
    filled<C> c({1, 2, 3, 4});
    std::size_t count = 0;
    ASSERT_SAME_TYPE(C::size_type, decltype(c.c.remove_if(counting_even{&count})));
    CHECK(c.c.remove_if(counting_even{&count}) == 2);
    CHECK(equals(c.c, {1, 3}));
    CHECK(count == 4);
    CHECK(consistent(c.c));
  }
  {
    filled<C> c({1, 3, 5});
    std::size_t count = 0;
    CHECK(c.c.remove_if(counting_even{&count}) == 0);
    CHECK(equals(c.c, {1, 3, 5}));
    CHECK(count == 3);
  }
  {
    C c;
    std::size_t count = 0;
    CHECK(c.remove_if(counting_even{&count}) == 0);
    CHECK(count == 0);
  }
  return true;
}

static void test_list_remove_if(void) {
  l_remove_if();
  CONSTEXPR_TEST(l_remove_if);
}

// reverse.pass

TEST_CONSTEXPR20 bool l_reverse() {
  filled<C, 12> c({11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0});
  ASSERT_NOEXCEPT(c.c.reverse());
  c.c.reverse();
  CHECK(equals(c.c, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}));
  CHECK(consistent(c.c));
  for (int N = 0; N < 4; ++N) {
    T n[4];
    C l;
    for (int i = 0; i < N; ++i) {
      n[i].v = i;
      l.push_front(n[i]);
    }
    l.reverse();
    C::const_iterator j = l.begin();
    for (int i = 0; i < N; ++i, ++j) {
      CHECK(*j == i);
    }
    CHECK(consistent(l));
  }
  return true;
}

static void test_list_reverse(void) {
  l_reverse();
  CONSTEXPR_TEST(l_reverse);
}

// sort.pass, sort_comp.pass

template<class E> TEST_CONSTEXPR20 void shuffle(E *first, int n) {
  unsigned long x = 7;
  for (int i = n - 1; i > 0; --i) {
    x = (x * 1103515245ul + 12345ul) & 0x7ffffffful;
    int j = static_cast<int>(x % static_cast<unsigned long>(i + 1));
    E t = first[i];
    first[i] = first[j];
    first[j] = t;
  }
}

struct payload : ntd::list_hook<> {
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

template<bool Pred> TEST_CONSTEXPR20 bool l_sort() {
  {
    filled<C, 12> c1({4, 8, 1, 0, 5, 7, 2, 3, 6, 11, 10, 9});
    if (Pred) {
      c1.c.sort(greater());
      CHECK(equals(c1.c, {11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0}));
    } else {
      c1.c.sort();
      CHECK(equals(c1.c, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}));
    }
    CHECK(consistent(c1.c));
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
    ntd::intrusive_list<payload> c(v, v + N);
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

static void test_list_sort(void) {
  l_sort<false>();
  CONSTEXPR_TEST(l_sort<false>);
}

static void test_list_sort_comp(void) {
  l_sort<true>();
  CONSTEXPR_TEST(l_sort<true>);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
template<class U> struct throwing_less {
  int *num_;
  bool operator()(const U &lhs, const U &rhs) const {
    if (--*num_ == 0) {
      throw 1;
    }
    return lhs < rhs;
  }
};

// sort_comp.pass: a comparison that throws leaves every element on the list.
static void test_list_sort_comp_throws(void) {
  const int a1[] = {4, 8, 1, 0, 5, 7, 2, 3, 6, 11, 10, 9};
  const std::size_t sz = sizeof(a1) / sizeof(a1[0]);
  for (int i = 0; i < 40; ++i) {
    nodes<sz> n(a1);
    C c1(n.begin(), n.end());
    int num = i;
    try {
      c1.sort(throwing_less<T>{&num});
    } catch (int) {}
    CHECK(c1.size() == sz);
    CHECK(std::is_permutation(c1.begin(), c1.end(), a1));
    CHECK(consistent(c1));
  }
}
#endif

// splice_pos_list.pass, splice_pos_list_iter.pass, splice_pos_list_iter_iter.pass

constexpr int a1[] = {1, 2, 3, 4};
constexpr int a2[] = {5, 6, 7, 8};

// Whether c holds the values of expected[0, n).
TEST_CONSTEXPR20 bool holds(const C &c, const int *expected, int n) {
  if (c.size() != static_cast<C::size_type>(n) || !consistent(c)) {
    return false;
  }
  for (C::const_iterator i = c.begin(); i != c.end(); ++i, ++expected) {
    if (*i != *expected) {
      return false;
    }
  }
  return true;
}

TEST_CONSTEXPR20 bool l_splice_pos_list() {
  for (int n1 = 0; n1 <= 3; ++n1) {
    for (int n2 = 0; n2 <= 3; ++n2) {
      for (int p = 0; p <= n1; ++p) {
        nodes<4> e1(a1);
        nodes<4> e2(a2);
        C l1(e1.begin(), e1.begin() + n1);
        C l2(e2.begin(), e2.begin() + n2);
        if (n1 % 2 == 0) {
          l1.splice(std::next(l1.cbegin(), p), l2);
        } else {
          l1.splice(std::next(l1.cbegin(), p), std::move(l2));
        }
        int expected[8];
        int k = 0;
        for (int i = 0; i < p; ++i) {
          expected[k++] = a1[i];
        }
        for (int i = 0; i < n2; ++i) {
          expected[k++] = a2[i];
        }
        for (int i = p; i < n1; ++i) {
          expected[k++] = a1[i];
        }
        CHECK(holds(l1, expected, k));
        CHECK(holds(l2, expected, 0));
      }
    }
  }
  return true;
}

static void test_list_splice_pos_list(void) {
  l_splice_pos_list();
  CONSTEXPR_TEST(l_splice_pos_list);
}

// Moves model[f, l) before model[p], as splicing within one list does; p is not in [f, l).
TEST_CONSTEXPR20 void model_splice(const int *in, int n, int p, int f, int l, int *out) {
  int k = 0;
  for (int i = 0; i < n; ++i) {
    if (i == p) {
      for (int j = f; j < l; ++j) {
        out[k++] = in[j];
      }
    }
    if (i < f || i >= l) {
      out[k++] = in[i];
    }
  }
  if (p == n) {
    for (int j = f; j < l; ++j) {
      out[k++] = in[j];
    }
  }
}

TEST_CONSTEXPR20 bool l_splice_pos_list_iter() {
  // splicing from another list
  for (int n1 = 0; n1 <= 3; ++n1) {
    for (int n2 = 1; n2 <= 3; ++n2) {
      for (int p = 0; p <= n1; ++p) {
        for (int i = 0; i < n2; ++i) {
          nodes<4> e1(a1);
          nodes<4> e2(a2);
          C l1(e1.begin(), e1.begin() + n1);
          C l2(e2.begin(), e2.begin() + n2);
          l1.splice(std::next(l1.cbegin(), p), l2, std::next(l2.cbegin(), i));
          int expected[5];
          int k = 0;
          for (int j = 0; j < p; ++j) {
            expected[k++] = a1[j];
          }
          expected[k++] = a2[i];
          for (int j = p; j < n1; ++j) {
            expected[k++] = a1[j];
          }
          CHECK(holds(l1, expected, k));
          int rest[3];
          k = 0;
          for (int j = 0; j < n2; ++j) {
            if (j != i) {
              rest[k++] = a2[j];
            }
          }
          CHECK(holds(l2, rest, k));
        }
      }
    }
  }
  // splicing within the same list
  for (int n = 1; n <= 4; ++n) {
    for (int p = 0; p <= n; ++p) {
      for (int i = 0; i < n; ++i) {
        nodes<4> e1(a1);
        C l1(e1.begin(), e1.begin() + n);
        l1.splice(std::next(l1.cbegin(), p), l1, std::next(l1.cbegin(), i));
        int expected[4];
        if (p == i || p == i + 1) {
          model_splice(a1, n, 0, 0, 0, expected);
        } else {
          model_splice(a1, n, p, i, i + 1, expected);
        }
        CHECK(holds(l1, expected, n));
      }
    }
  }
  return true;
}

static void test_list_splice_pos_list_iter(void) {
  l_splice_pos_list_iter();
  CONSTEXPR_TEST(l_splice_pos_list_iter);
}

TEST_CONSTEXPR20 bool l_splice_pos_list_iter_iter() {
  // splicing from another list
  for (int n1 = 0; n1 <= 3; ++n1) {
    for (int n2 = 0; n2 <= 3; ++n2) {
      for (int p = 0; p <= n1; ++p) {
        for (int f = 0; f <= n2; ++f) {
          for (int l = f; l <= n2; ++l) {
            nodes<4> e1(a1);
            nodes<4> e2(a2);
            C l1(e1.begin(), e1.begin() + n1);
            C l2(e2.begin(), e2.begin() + n2);
            l1.splice(std::next(l1.cbegin(), p), l2, std::next(l2.cbegin(), f), std::next(l2.cbegin(), l));
            int expected[6];
            int k = 0;
            for (int j = 0; j < p; ++j) {
              expected[k++] = a1[j];
            }
            for (int j = f; j < l; ++j) {
              expected[k++] = a2[j];
            }
            for (int j = p; j < n1; ++j) {
              expected[k++] = a1[j];
            }
            CHECK(holds(l1, expected, k));
            int rest[3];
            k = 0;
            for (int j = 0; j < n2; ++j) {
              if (j < f || j >= l) {
                rest[k++] = a2[j];
              }
            }
            CHECK(holds(l2, rest, k));
          }
        }
      }
    }
  }
  // splicing within the same list, to a position outside [f, l)
  for (int n = 0; n <= 4; ++n) {
    for (int f = 0; f <= n; ++f) {
      for (int l = f; l <= n; ++l) {
        for (int p = 0; p <= n; ++p) {
          if (p >= f && p < l) {
            continue;
          }
          nodes<4> e1(a1);
          C l1(e1.begin(), e1.begin() + n);
          l1.splice(std::next(l1.cbegin(), p), l1, std::next(l1.cbegin(), f), std::next(l1.cbegin(), l));
          int expected[4];
          model_splice(a1, n, p, f, l, expected);
          CHECK(holds(l1, expected, n));
        }
      }
    }
  }
  return true;
}

static void test_list_splice_pos_list_iter_iter(void) {
  l_splice_pos_list_iter_iter();
  CONSTEXPR_TEST(l_splice_pos_list_iter_iter);
}

// unique.pass, unique_pred.pass

TEST_CONSTEXPR20 bool g(const T &x, const T &y) {
  return x == y;
}

TEST_CONSTEXPR20 bool l_unique() {
  {
    filled<C, 9> c({2, 1, 1, 4, 4, 4, 4, 3, 3});
    ASSERT_SAME_TYPE(C::size_type, decltype(c.c.unique()));
    CHECK(c.c.unique() == 5);
    CHECK(equals(c.c, {2, 1, 4, 3}));
    CHECK(consistent(c.c));
  }
  {
    filled<C, 9> c({2, 1, 1, 4, 4, 4, 4, 3, 3});
    ASSERT_SAME_TYPE(C::size_type, decltype(c.c.unique(g)));
    CHECK(c.c.unique(g) == 5);
    CHECK(equals(c.c, {2, 1, 4, 3}));
    CHECK(consistent(c.c));
  }
  {
    C c;
    CHECK(c.unique() == 0);
    CHECK(c.unique(g) == 0);
  }
  return true;
}

static void test_list_unique(void) {
  l_unique();
  CONSTEXPR_TEST(l_unique);
}

}  // namespace

void run_list_ops_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_list_merge);
  RUN_TEST(test_list_remove);
  RUN_TEST(test_list_remove_if);
  RUN_TEST(test_list_reverse);
  RUN_TEST(test_list_sort);
  RUN_TEST(test_list_sort_comp);
#ifndef TEST_HAS_NO_EXCEPTIONS
  RUN_TEST(test_list_sort_comp_throws);
#endif
  RUN_TEST(test_list_splice_pos_list);
  RUN_TEST(test_list_splice_pos_list_iter);
  RUN_TEST(test_list_splice_pos_list_iter_iter);
  RUN_TEST(test_list_unique);
}
