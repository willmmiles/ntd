//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Support for the tests ported from libc++'s test/std/containers/sequences/forwardlist and list.

#pragma once

#include <ntd.h>

#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <type_traits>
#include <utility>

#include <unity.h>

#if !defined(__cpp_exceptions)
#define TEST_HAS_NO_EXCEPTIONS
#endif

#define ASSERT_SAME_TYPE(...) static_assert(std::is_same<__VA_ARGS__>::value, #__VA_ARGS__)
#define ASSERT_NOEXCEPT(...)  static_assert(noexcept(__VA_ARGS__), "Operation must be noexcept")

// From C++20, where the lists are constexpr, the tests also run in constant evaluation: CHECK
// fails to compile there, and fails the test at run time.
#if __cplusplus >= 202002L
#define TEST_CONSTEXPR20  constexpr
#define CONSTEXPR_TEST(f) static_assert(f(), #f)
#else
#define TEST_CONSTEXPR20
#define CONSTEXPR_TEST(f)
#endif

// From C++23, where std::unique_ptr is constexpr, the owning lists' tests also run in constant
// evaluation.
#if __cplusplus > 202002L
#define TEST_CONSTEXPR23    constexpr
#define CONSTEXPR23_TEST(f) static_assert(f(), #f)
#else
#define TEST_CONSTEXPR23
#define CONSTEXPR23_TEST(f)
#endif

inline void check_failed(const char *expr, int line) {
  UNITY_TEST_FAIL(line, expr);
}

#define CHECK(cond) ((cond) ? static_cast<void>(0) : check_failed(#cond, __LINE__))

// libc++'s tests hold ints.  A node converts to and from int, so their checks read unchanged, and
// an array of nodes initialized from ints takes the place of each array of values.
struct node : ntd::forward_list_hook<>, ntd::list_hook<> {
  int v;
  TEST_CONSTEXPR20 node(int x = 0) : v(x) {}
  TEST_CONSTEXPR20 operator int() const {
    return v;
  }
};

// From libc++'s test/support/test_iterators.h.
template<class It> class cpp17_input_iterator {
  It it_;

public:
  typedef std::input_iterator_tag iterator_category;
  typedef typename std::iterator_traits<It>::value_type value_type;
  typedef typename std::iterator_traits<It>::difference_type difference_type;
  typedef It pointer;
  typedef typename std::iterator_traits<It>::reference reference;

  TEST_CONSTEXPR20 explicit cpp17_input_iterator(It it) : it_(it) {}

  TEST_CONSTEXPR20 reference operator*() const {
    return *it_;
  }
  TEST_CONSTEXPR20 cpp17_input_iterator &operator++() {
    ++it_;
    return *this;
  }
  TEST_CONSTEXPR20 cpp17_input_iterator operator++(int) {
    return cpp17_input_iterator(it_++);
  }
  friend TEST_CONSTEXPR20 bool operator==(const cpp17_input_iterator &x, const cpp17_input_iterator &y) {
    return x.it_ == y.it_;
  }
  friend TEST_CONSTEXPR20 bool operator!=(const cpp17_input_iterator &x, const cpp17_input_iterator &y) {
    return x.it_ != y.it_;
  }
};

// Nodes holding the values of an array of constants, for tests that build several lists from one.
template<std::size_t N> struct nodes {
  node n[N];
  template<class I> TEST_CONSTEXPR20 explicit nodes(const I (&t)[N]) : n() {
    for (std::size_t i = 0; i < N; ++i) {
      n[i].v = static_cast<int>(t[i]);
    }
  }
  TEST_CONSTEXPR20 node *begin() {
    return n;
  }
  TEST_CONSTEXPR20 node *end() {
    return n + N;
  }
};

// A list of C and the nodes it holds, for tests that build a list from an initializer list.
template<class C, std::size_t N = 8> struct filled {
  node n[N];
  C c;
  TEST_CONSTEXPR20 filled(std::initializer_list<int> il) : n(), c() {
    CHECK(il.size() <= N);
    std::size_t k = 0;
    for (int x : il) {
      if (k < N) {
        n[k++].v = x;
      }
    }
    c.assign(n, n + k);
  }
};

template<class C> TEST_CONSTEXPR20 bool equals(const C &c, std::initializer_list<int> il) {
  auto i = c.begin();
  auto j = il.begin();
  for (; i != c.end() && j != il.end(); ++i, ++j) {
    if (*i != *j) {
      return false;
    }
  }
  return i == c.end() && j == il.end();
}

// std::forward_list has no tail, and std::list's tests seldom walk backwards, so ported tests
// that rearrange elements also check these.
template<class T, class Tag> TEST_CONSTEXPR20 bool consistent(const ntd::intrusive_forward_list<T, Tag> &c) {
  if (c.empty()) {
    return c.begin() == c.end();
  }
  auto last = c.begin();
  for (auto i = c.begin(); i != c.end(); ++i) {
    last = i;
  }
  return &*last == &c.back();
}

template<class T, class Tag> TEST_CONSTEXPR20 bool consistent(const ntd::intrusive_list<T, Tag> &c) {
  std::size_t n = 0;
  for (auto i = c.begin(); i != c.end(); ++i) {
    auto j = i;
    if (++j != c.end() && &*--j != &*i) {
      return false;
    }
    ++n;
  }
  std::size_t r = 0;
  for (auto i = c.rbegin(); i != c.rend(); ++i) {
    ++r;
  }
  return n == c.size() && r == n && (c.empty() || (&c.front() == &*c.begin() && &c.back() == &*c.rbegin()));
}

// A range of input iterators over [b, e), for the range operations.
template<class E> struct cpp17_range {
  E *b;
  E *e;
  TEST_CONSTEXPR20 cpp17_range(E *b_, E *e_) : b(b_), e(e_) {}
  TEST_CONSTEXPR20 cpp17_input_iterator<E *> begin() const {
    return cpp17_input_iterator<E *>(b);
  }
  TEST_CONSTEXPR20 cpp17_input_iterator<E *> end() const {
    return cpp17_input_iterator<E *>(e);
  }
};

// The forms of insert that act at the second element of either list.
template<class T, class Tag, class... A>
TEST_CONSTEXPR20 auto insert_second(ntd::intrusive_list<T, Tag> &c, A &&...a) -> decltype(c.insert(c.cbegin(), std::forward<A>(a)...)) {
  return c.insert(std::next(c.cbegin()), std::forward<A>(a)...);
}
template<class T, class Tag, class... A>
TEST_CONSTEXPR20 auto insert_second(ntd::intrusive_forward_list<T, Tag> &c, A &&...a) -> decltype(c.insert_after(c.cbegin(), std::forward<A>(a)...)) {
  return c.insert_after(c.cbegin(), std::forward<A>(a)...);
}

// Whether push_front(), push_back() and insert take an A, or none of them does.
template<class...> struct make_void {
  typedef void type;
};

template<class C, class A, class = void> struct push_front_takes : std::false_type {};
template<class C, class A>
struct push_front_takes<C, A, typename make_void<decltype(std::declval<C &>().push_front(std::declval<A>()))>::type> : std::true_type {};

template<class C, class A, class = void> struct push_back_takes : std::false_type {};
template<class C, class A>
struct push_back_takes<C, A, typename make_void<decltype(std::declval<C &>().push_back(std::declval<A>()))>::type> : std::true_type {};

template<class C, class A, class = void> struct insert_takes : std::false_type {};
template<class C, class A>
struct insert_takes<C, A, typename make_void<decltype(insert_second(std::declval<C &>(), std::declval<A>()))>::type> : std::true_type {};

template<class C, class A>
struct takes : std::integral_constant<bool, push_front_takes<C, A>::value && push_back_takes<C, A>::value && insert_takes<C, A>::value> {};

template<class C, class A>
struct takes_none : std::integral_constant<bool, !push_front_takes<C, A>::value && !push_back_takes<C, A>::value && !insert_takes<C, A>::value> {};

#ifndef TEST_HAS_NO_EXCEPTIONS
// An input iterator over an array of E, yielding Ref, that throws when it reaches throw_at.
template<class E, class Ref = E &> struct throwing_iterator {
  typedef std::input_iterator_tag iterator_category;
  typedef E value_type;
  typedef std::ptrdiff_t difference_type;
  typedef E *pointer;
  typedef Ref reference;

  E *p;
  E *throw_at;

  Ref operator*() const {
    if (p == throw_at) {
      throw 1;
    }
    return static_cast<Ref>(*p);
  }
  throwing_iterator &operator++() {
    ++p;
    return *this;
  }
  throwing_iterator operator++(int) {
    throwing_iterator r = *this;
    ++p;
    return r;
  }
  friend bool operator==(const throwing_iterator &a, const throwing_iterator &b) {
    return a.p == b.p;
  }
  friend bool operator!=(const throwing_iterator &a, const throwing_iterator &b) {
    return a.p != b.p;
  }
};
#endif
