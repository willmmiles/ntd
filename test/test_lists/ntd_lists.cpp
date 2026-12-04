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
    // A copy of a linked element is unlinked.
    node c(a);
    CHECK(!linked(c));
    CHECK(c == 1);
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

// Disposers receive each element once it is unlinked.

struct recorder {
  int *log;
  int *count;
  TEST_CONSTEXPR20 void operator()(node *n) const {
    CHECK(!linked(*n));
    CHECK(!fwd_linked(*n));
    log[(*count)++] = n->v;
  }
};

TEST_CONSTEXPR20 bool log_is(const int *log, int count, std::initializer_list<int> expected) {
  if (static_cast<std::size_t>(count) != expected.size()) {
    return false;
  }
  for (int x : expected) {
    if (*log++ != x) {
      return false;
    }
  }
  return true;
}

TEST_CONSTEXPR20 bool dispose_list() {
  int log[8] = {};
  int count = 0;
  recorder d{log, &count};
  node n[] = {0, 1, 1, 2, 3, 4, 5, 6};
  L l(n, n + 8);
  L::iterator i = l.erase_and_dispose(std::next(l.cbegin()), d);
  CHECK(*i == 1);
  CHECK(log_is(log, count, {1}));
  i = l.erase_and_dispose(std::next(l.cbegin(), 3), std::next(l.cbegin(), 5), d);
  CHECK(*i == 5);
  CHECK(log_is(log, count, {1, 3, 4}));
  CHECK(equals(l, {0, 1, 2, 5, 6}));
  count = 0;
  CHECK(
    l.remove_and_dispose_if(
      [](const node &x) {
        return x.v % 2 != 0;
      },
      d
    )
    == 2
  );
  CHECK(log_is(log, count, {1, 5}));
  CHECK(equals(l, {0, 2, 6}));
  CHECK(consistent(l));
  count = 0;
  l.clear_and_dispose(d);
  CHECK(log_is(log, count, {0, 2, 6}));
  CHECK(l.empty());
  CHECK(consistent(l));
  return true;
}

static void test_dispose_list(void) {
  dispose_list();
  CONSTEXPR_TEST(dispose_list);
}

TEST_CONSTEXPR20 bool dispose_forward_list() {
  int log[8] = {};
  int count = 0;
  recorder d{log, &count};
  node n[] = {0, 1, 1, 2, 3, 4, 5, 6};
  F f(n, n + 8);
  F::iterator i = f.erase_after_and_dispose(f.cbegin(), d);
  CHECK(*i == 1);
  CHECK(log_is(log, count, {1}));
  i = f.erase_after_and_dispose(std::next(f.cbegin(), 2), std::next(f.cbegin(), 5), d);
  CHECK(*i == 5);
  CHECK(log_is(log, count, {1, 3, 4}));
  CHECK(equals(f, {0, 1, 2, 5, 6}));
  count = 0;
  CHECK(
    f.remove_and_dispose_if(
      [](const node &x) {
        return x.v % 2 == 0;
      },
      d
    )
    == 3
  );
  CHECK(log_is(log, count, {0, 2, 6}));
  CHECK(equals(f, {1, 5}));
  CHECK(consistent(f));
  count = 0;
  f.clear_and_dispose(d);
  CHECK(log_is(log, count, {1, 5}));
  CHECK(f.empty());
  CHECK(consistent(f));
  return true;
}

static void test_dispose_forward_list(void) {
  dispose_forward_list();
  CONSTEXPR_TEST(dispose_forward_list);
}

TEST_CONSTEXPR20 bool unique_and_dispose() {
  int log[8] = {};
  int count = 0;
  recorder d{log, &count};
  {
    filled<L> l({1, 1, 2, 2, 2, 3});
    CHECK(l.c.unique_and_dispose(d) == 3);
    CHECK(log_is(log, count, {1, 2, 2}));
    CHECK(equals(l.c, {1, 2, 3}));
    CHECK(consistent(l.c));
  }
  count = 0;
  {
    filled<F> f({1, 1, 2, 2, 2, 3});
    CHECK(
      f.c.unique_and_dispose(
        [](const node &a, const node &b) {
          return a / 2 == b / 2;
        },
        d
      )
      == 4
    );
    CHECK(log_is(log, count, {1, 2, 2, 3}));
    CHECK(equals(f.c, {1, 2}));
    CHECK(consistent(f.c));
  }
  return true;
}

static void test_unique_and_dispose(void) {
  unique_and_dispose();
  CONSTEXPR_TEST(unique_and_dispose);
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

// An input iterator over nodes that throws when it reaches the one at throw_at.
struct throwing_iterator {
  typedef std::input_iterator_tag iterator_category;
  typedef node value_type;
  typedef std::ptrdiff_t difference_type;
  typedef node *pointer;
  typedef node &reference;

  node *p;
  node *throw_at;

  node &operator*() const {
    if (p == throw_at) {
      throw 1;
    }
    return *p;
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

// An iterator that throws leaves the list unchanged, and the range unlinked.
static void test_range_insert_throws(void) {
  node held[] = {10, 11};
  node n[] = {0, 1, 2, 3};
  for (int k = 0; k < 4; ++k) {
    throwing_iterator first{n, n + k};
    throwing_iterator last{n + 4, n + k};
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
    CHECK(std::is_sorted(c1.begin(), c1.end()));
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

// A predicate or disposer that throws leaves the list valid, without the elements already removed.
template<class C> static void check_remove_throws() {
  {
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
    } catch (int) {}
    CHECK(equals(c, {1, 3, 4}));
    CHECK(consistent(c));
  }
  {
    node n[] = {0, 1, 2, 3, 4};
    C c(n, n + 5);
    try {
      c.clear_and_dispose([](node *x) {
        if (x->v == 2) {
          throw 1;
        }
      });
    } catch (int) {}
    CHECK(equals(c, {3, 4}));
    CHECK(consistent(c));
    CHECK(!linked(n[2]) && !fwd_linked(n[2]));
  }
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
  RUN_TEST(test_forward_push_back);
  RUN_TEST(test_dispose_list);
  RUN_TEST(test_dispose_forward_list);
  RUN_TEST(test_unique_and_dispose);
  RUN_TEST(test_static_storage);
#ifndef TEST_HAS_NO_EXCEPTIONS
  RUN_TEST(test_range_insert_throws);
  RUN_TEST(test_merge_throws);
  RUN_TEST(test_sort_throws);
  RUN_TEST(test_remove_throws);
#endif
}
