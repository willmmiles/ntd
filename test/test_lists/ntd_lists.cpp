// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// What ntd's lists add to, or change from, std::forward_list and std::list: hooks, the
// operations an intrusive list needs, and exception safety when the caller's code throws.

#include "support.h"

#include <algorithm>
#include <iterator>
#include <type_traits>
#include <utility>

namespace {

typedef ntd::intrusive_forward_list<node> F;
typedef ntd::intrusive_list<node> L;

TEST_CONSTEXPR20 bool fwd_linked(const node &n) {
  return static_cast<const ntd::forward_list_hook<> &>(n).is_linked();
}

TEST_CONSTEXPR20 bool linked(const node &n) {
  return static_cast<const ntd::list_hook<> &>(n).is_linked();
}

// Hooks

static_assert(std::is_nothrow_default_constructible<ntd::list_hook<>>::value, "");
static_assert(std::is_nothrow_copy_constructible<ntd::list_hook<>>::value, "");
static_assert(std::is_nothrow_copy_assignable<ntd::list_hook<>>::value, "");
static_assert(sizeof(ntd::forward_list_hook<>) == sizeof(void *), "");
static_assert(sizeof(ntd::list_hook<>) == 2 * sizeof(void *), "");
static_assert(sizeof(F) == 2 * sizeof(void *), "");
static_assert(sizeof(L) == 2 * sizeof(void *) + sizeof(std::size_t), "");

TEST_CONSTEXPR20 bool hooks() {
  node a(1);
  node b(2);
  CHECK(!linked(a));
  CHECK(!fwd_linked(a));
  {
    L l;
    l.push_back(a);
    CHECK(linked(a));
    CHECK(!fwd_linked(a));
    // A copy or move of a linked element is unlinked.
    node c(a);
    CHECK(!linked(c));
    CHECK(c == 1);
    node d(std::move(a));
    CHECK(!linked(d));
    CHECK(d == 1);
    // Assigning to a linked element leaves it linked, and an unlinked one unlinked.
    a = b;
    CHECK(linked(a));
    CHECK(a == 2);
    b = a;
    CHECK(!linked(b));
    CHECK(l.size() == 1);
    CHECK(&l.front() == &a);
  }
  CHECK(!linked(a));
  return true;
}

static void test_hooks(void) {
  hooks();
  CONSTEXPR_TEST(hooks);
}

// An element on several lists at once, through hooks with different tags.

struct by_age;
struct by_name;
struct person : ntd::list_hook<by_age>, ntd::list_hook<by_name>, ntd::forward_list_hook<> {
  int age;
  TEST_CONSTEXPR20 explicit person(int a) : age(a) {}
};

TEST_CONSTEXPR20 bool tags() {
  person p[] = {person(3), person(1), person(2)};
  ntd::intrusive_list<person, by_age> ages(p, p + 3);
  ntd::intrusive_list<person, by_name> names(p, p + 3);
  ntd::intrusive_forward_list<person> all(p, p + 3);
  ages.sort([](const person &x, const person &y) {
    return x.age < y.age;
  });
  CHECK(ages.front().age == 1);
  CHECK(names.front().age == 3);
  CHECK(all.front().age == 3);
  ages.pop_front();
  CHECK(!static_cast<ntd::list_hook<by_age> &>(p[1]).is_linked());
  CHECK(static_cast<ntd::list_hook<by_name> &>(p[1]).is_linked());
  CHECK(names.size() == 3);
  return true;
}

static void test_tags(void) {
  tags();
  CONSTEXPR_TEST(tags);
}

// iterator_to

TEST_CONSTEXPR20 bool iterator_to() {
  node n[] = {0, 1, 2, 3};
  L l(n, n + 4);
  F f(n, n + 4);
  CHECK(L::iterator_to(n[2]) == std::next(l.begin(), 2));
  CHECK(l.iterator_to(static_cast<const node &>(n[3])) == std::next(l.cbegin(), 3));
  CHECK(F::iterator_to(n[1]) == std::next(f.begin()));
  l.erase(L::iterator_to(n[1]));
  CHECK(equals(l, {0, 2, 3}));
  f.erase_after(F::iterator_to(n[1]));
  CHECK(equals(f, {0, 1, 3}));
  CHECK(consistent(f));
  return true;
}

static void test_iterator_to(void) {
  iterator_to();
  CONSTEXPR_TEST(iterator_to);
}

// Non-owning lists take non-const lvalues and hand back references.

static_assert(takes<L, node &>::value, "");
static_assert(takes_none<L, node>::value, "");
static_assert(takes_none<L, const node &>::value, "");
static_assert(takes<F, node &>::value, "");
static_assert(takes_none<F, node>::value, "");
static_assert(takes_none<F, const node &>::value, "");

ASSERT_SAME_TYPE(decltype(std::declval<L &>().pop_front()), node &);
ASSERT_SAME_TYPE(decltype(std::declval<L &>().pop_back()), node &);
ASSERT_SAME_TYPE(decltype(std::declval<L &>().extract(std::declval<L::iterator>())), node &);
ASSERT_SAME_TYPE(decltype(std::declval<F &>().pop_front()), node &);
ASSERT_SAME_TYPE(decltype(std::declval<F &>().extract_after(std::declval<F::iterator>())), node &);

TEST_CONSTEXPR20 bool hand_back() {
  node n[] = {0, 1, 2, 3};
  L l(n, n + 4);
  F f(n, n + 4);
  CHECK(&l.pop_front() == &n[0]);
  CHECK(&l.pop_back() == &n[3]);
  CHECK(&l.extract(std::next(l.begin())) == &n[2]);
  CHECK(equals(l, {1}));
  CHECK(consistent(l));
  CHECK(&f.pop_front() == &n[0]);
  CHECK(&f.extract_after(f.begin()) == &n[2]);
  CHECK(equals(f, {1, 3}));
  CHECK(consistent(f));
  for (int k : {0, 2, 3}) {
    CHECK(!linked(n[k]));
  }
  for (int k : {0, 2}) {
    CHECK(!fwd_linked(n[k]));
  }
  return true;
}

static void test_hand_back(void) {
  hand_back();
  CONSTEXPR_TEST(hand_back);
}

// intrusive_forward_list's push_back, back and append_range

TEST_CONSTEXPR20 bool forward_push_back() {
  node n[] = {0, 1, 2, 3, 4};
  F f;
  f.push_back(n[1]);
  CHECK(f.back() == 1);
  f.push_front(n[0]);
  CHECK(f.back() == 1);
  f.push_back(n[2]);
  CHECK(f.back() == 2);
  CHECK(static_cast<const F &>(f).back() == 2);
  f.append_range(cpp17_range<node>(n + 3, n + 5));
  CHECK(equals(f, {0, 1, 2, 3, 4}));
  CHECK(f.back() == 4);
  f.erase_after(std::next(f.cbegin(), 3));
  CHECK(f.back() == 3);
  f.pop_front();
  f.pop_front();
  f.pop_front();
  CHECK(f.back() == 3);
  f.pop_front();
  CHECK(f.empty());
  f.push_back(n[4]);
  CHECK(f.back() == 4);
  CHECK(f.front() == 4);
  return true;
}

static void test_forward_push_back(void) {
  forward_push_back();
  CONSTEXPR_TEST(forward_push_back);
}

// Lists with static storage duration are constant initialized.

#if __cplusplus >= 202002L
constinit L static_list;
constinit F static_forward_list;
constinit node static_node(7);
#else
L static_list;
F static_forward_list;
node static_node(7);
#endif

static void test_static_storage(void) {
  CHECK(static_list.empty());
  CHECK(static_forward_list.empty());
  static_list.push_back(static_node);
  static_forward_list.push_back(static_node);
  CHECK(&static_list.front() == &static_node);
  CHECK(&static_forward_list.back() == &static_node);
  static_list.clear();
  static_forward_list.clear();
}

#ifndef TEST_HAS_NO_EXCEPTIONS

// An iterator that throws leaves the list unchanged, and the range unlinked.
static void test_range_insert_throws(void) {
  node held[] = {10, 11};
  node n[] = {0, 1, 2, 3};
  for (int k = 0; k < 4; ++k) {
    throwing_iterator<node> first{n, n + k};
    throwing_iterator<node> last{n + 4, n + k};
    {
      L l(held, held + 2);
      try {
        l.insert(std::next(l.cbegin()), first, last);
        CHECK(false);
      } catch (int) {}
      CHECK(equals(l, {10, 11}));
      CHECK(consistent(l));
    }
    {
      F f(held, held + 2);
      try {
        f.insert_after(f.cbegin(), first, last);
        CHECK(false);
      } catch (int) {}
      CHECK(equals(f, {10, 11}));
      CHECK(consistent(f));
    }
    try {
      L l(first, last);
      CHECK(false);
    } catch (int) {}
    try {
      F f(first, last);
      CHECK(false);
    } catch (int) {}
    for (node &e : n) {
      CHECK(!linked(e));
      CHECK(!fwd_linked(e));
    }
  }
}

// assign removes the list's elements before it reads the range, so an iterator that throws leaves
// the list holding only elements of the range, and the rest of the range unlinked.
template<class C> static void check_assign_throws(bool (*on)(const node &)) {
  for (int k = 0; k < 4; ++k) {
    node held[] = {10, 11};
    node n[] = {0, 1, 2, 3};
    C c(held, held + 2);
    try {
      c.assign(throwing_iterator<node>{n, n + k}, throwing_iterator<node>{n + 4, n + k});
      CHECK(false);
    } catch (int) {}
    for (node &e : c) {
      CHECK(std::any_of(n, n + k, [&e](const node &x) {
        return &x == &e;
      }));
    }
    CHECK(!on(held[0]) && !on(held[1]));
    for (int j = k; j < 4; ++j) {
      CHECK(!on(n[j]));
    }
    CHECK(consistent(c));
  }
}

static void test_assign_throws(void) {
  check_assign_throws<L>(linked);
  check_assign_throws<F>(fwd_linked);
}

template<class C> static void check_merge_throws() {
  for (int k = 1; k < 12; ++k) {
    node a[] = {1, 3, 5, 7};
    node b[] = {0, 2, 4, 6, 8};
    C c1(a, a + 4);
    C c2(b, b + 5);
    int num = k;
    try {
      c1.merge(c2, [&num](const node &x, const node &y) {
        if (--num == 0) {
          throw 1;
        }
        return x < y;
      });
    } catch (int) {}
    // Each element is on exactly one of the lists, and both lists are valid.
    CHECK(std::distance(c1.begin(), c1.end()) + std::distance(c2.begin(), c2.end()) == 9);
    CHECK(consistent(c1));
    CHECK(consistent(c2));
  }
}

static void test_merge_throws(void) {
  check_merge_throws<L>();
  check_merge_throws<F>();
}

template<class C> static void check_sort_throws() {
  const int v[] = {4, 8, 1, 0, 5, 7, 2, 3, 6, 11, 10, 9};
  for (int k = 1; k < 40; ++k) {
    nodes<12> n(v);
    C c(n.begin(), n.end());
    int num = k;
    try {
      c.sort([&num](const node &x, const node &y) {
        if (--num == 0) {
          throw 1;
        }
        return x < y;
      });
    } catch (int) {}
    CHECK(std::distance(c.begin(), c.end()) == 12);
    CHECK(std::is_permutation(c.begin(), c.end(), v));
    CHECK(consistent(c));
  }
}

static void test_sort_throws(void) {
  check_sort_throws<L>();
  check_sort_throws<F>();
}

// A predicate that throws leaves the list valid, without the elements already removed.
template<class C> static void check_remove_throws() {
  node n[] = {0, 1, 2, 3, 4};
  C c(n, n + 5);
  int num = 4;
  try {
    c.remove_if([&num](const node &x) {
      if (--num == 0) {
        throw 1;
      }
      return x % 2 == 0;
    });
    CHECK(false);
  } catch (int) {}
  CHECK(equals(c, {1, 3, 4}));
  CHECK(consistent(c));
}

static void test_remove_throws(void) {
  check_remove_throws<L>();
  check_remove_throws<F>();
}

#endif

}  // namespace

void run_ntd_lists_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_hooks);
  RUN_TEST(test_tags);
  RUN_TEST(test_iterator_to);
  RUN_TEST(test_hand_back);
  RUN_TEST(test_forward_push_back);
  RUN_TEST(test_static_storage);
#ifndef TEST_HAS_NO_EXCEPTIONS
  RUN_TEST(test_range_insert_throws);
  RUN_TEST(test_assign_throws);
  RUN_TEST(test_merge_throws);
  RUN_TEST(test_sort_throws);
  RUN_TEST(test_remove_throws);
#endif
}
