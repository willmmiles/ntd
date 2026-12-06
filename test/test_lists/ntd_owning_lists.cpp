// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// Owning lists, whose elements derive from an owning hook: what crosses the API, which elements
// each operation destroys, deleters, and exception safety when the caller's code throws.

#include "support.h"

#include <initializer_list>
#include <iterator>
#include <memory>
#include <type_traits>
#include <utility>

namespace {

// The ids of the elements destroyed, in order, and the list each destructor checks is consistent.
template<class C> struct record {
  int ids[16];
  int n;
  const C *on;
  TEST_CONSTEXPR23 record() : ids(), n(0), on(nullptr) {}
};

template<class C> TEST_CONSTEXPR23 bool logged(const record<C> &r, int id) {
  for (int k = 0; k < r.n; ++k) {
    if (r.ids[k] == id) {
      return true;
    }
  }
  return false;
}

// The elements destroyed, in any order.
template<class C> TEST_CONSTEXPR23 bool destroyed_any(const record<C> &r, std::initializer_list<int> ids) {
  if (static_cast<std::size_t>(r.n) != ids.size()) {
    return false;
  }
  for (int id : ids) {
    if (!logged(r, id)) {
      return false;
    }
  }
  return true;
}

template<class Hook> struct item;
template<class Hook> struct list_for;
template<> struct list_for<ntd::owning_list_hook<>> {
  typedef ntd::intrusive_list<item<ntd::owning_list_hook<>>> type;
};
template<> struct list_for<ntd::owning_forward_list_hook<>> {
  typedef ntd::intrusive_forward_list<item<ntd::owning_forward_list_hook<>>> type;
};

// An element that converts to its value, like node, and when destroyed checks that it is unlinked
// and the record's list is consistent, then records its id.
template<class Hook> struct item : Hook {
  typedef typename list_for<Hook>::type list_type;
  int v;
  int id;
  record<list_type> *rec;
  TEST_CONSTEXPR23 item(int x) : v(x), id(-1), rec(nullptr) {}
  TEST_CONSTEXPR23 item(int x, int i, record<list_type> *r) : v(x), id(i), rec(r) {}
  TEST_CONSTEXPR23 ~item() {
    CHECK(!static_cast<const Hook &>(*this).is_linked());
    if (rec) {
      if (rec->on) {
        CHECK(consistent(*rec->on));
      }
      rec->ids[rec->n++] = id;
    }
  }
  TEST_CONSTEXPR23 operator int() const {
    return v;
  }
};

typedef item<ntd::owning_list_hook<>> li;
typedef item<ntd::owning_forward_list_hook<>> fi;
typedef list_for<ntd::owning_list_hook<>>::type OL;
typedef list_for<ntd::owning_forward_list_hook<>>::type OF;

template<class Tag, class D> TEST_CONSTEXPR20 bool linked(const ntd::owning_list_hook<Tag, D> &x) {
  return x.is_linked();
}
template<class Tag, class D> TEST_CONSTEXPR20 bool linked(const ntd::owning_forward_list_hook<Tag, D> &x) {
  return x.is_linked();
}

// An element of C with value and id `id`.
template<class C> TEST_CONSTEXPR23 std::unique_ptr<typename C::value_type> make(record<C> &r, int id) {
  return std::unique_ptr<typename C::value_type>(new typename C::value_type(id, id, &r));
}

// Appends elements with the values given and ids counting from `first`.
template<class C> TEST_CONSTEXPR23 void fill(C &c, record<C> &r, std::initializer_list<int> values, int first = 0) {
  typedef typename C::value_type T;
  for (int x : values) {
    c.push_back(std::unique_ptr<T>(new T(x, first++, &r)));
  }
}

// The forms of insert_range and extract that act at the second element of either list.
template<class T, class Tag, class R> TEST_CONSTEXPR23 void insert_range_second(ntd::intrusive_list<T, Tag> &c, R &&r) {
  c.insert_range(std::next(c.cbegin()), std::forward<R>(r));
}
template<class T, class Tag, class R> TEST_CONSTEXPR23 void insert_range_second(ntd::intrusive_forward_list<T, Tag> &c, R &&r) {
  c.insert_range_after(c.cbegin(), std::forward<R>(r));
}

template<class T, class Tag> TEST_CONSTEXPR23 auto extract_second(ntd::intrusive_list<T, Tag> &c) -> decltype(c.extract(c.begin())) {
  return c.extract(std::next(c.begin()));
}
template<class T, class Tag> TEST_CONSTEXPR23 auto extract_second(ntd::intrusive_forward_list<T, Tag> &c) -> decltype(c.extract_after(c.begin())) {
  return c.extract_after(c.begin());
}

// An owning list takes std::unique_ptr rvalues and hands them back.

static_assert(takes<OL, std::unique_ptr<li>>::value, "");
static_assert(takes_none<OL, std::unique_ptr<li> &>::value, "");
static_assert(takes_none<OL, li &>::value, "");
static_assert(takes_none<OL, li *>::value, "");
static_assert(takes<OF, std::unique_ptr<fi>>::value, "");
static_assert(takes_none<OF, std::unique_ptr<fi> &>::value, "");
static_assert(takes_none<OF, fi &>::value, "");
static_assert(takes_none<OF, fi *>::value, "");
ASSERT_SAME_TYPE(decltype(std::declval<OL &>().pop_front()), std::unique_ptr<li>);
ASSERT_SAME_TYPE(decltype(std::declval<OL &>().pop_back()), std::unique_ptr<li>);
ASSERT_SAME_TYPE(decltype(std::declval<OL &>().extract(std::declval<OL::iterator>())), std::unique_ptr<li>);
ASSERT_SAME_TYPE(decltype(std::declval<OF &>().pop_front()), std::unique_ptr<fi>);
ASSERT_SAME_TYPE(decltype(std::declval<OF &>().extract_after(std::declval<OF::iterator>())), std::unique_ptr<fi>);
static_assert(std::is_nothrow_move_constructible<OL>::value, "");
static_assert(std::is_nothrow_move_assignable<OL>::value, "");
static_assert(std::is_nothrow_move_constructible<OF>::value, "");
static_assert(std::is_nothrow_move_assignable<OF>::value, "");

static_assert(sizeof(OF) == 2 * sizeof(void *), "");
static_assert(sizeof(OL) == 2 * sizeof(void *) + sizeof(std::size_t), "");

// Deleters

// A deleter with state, which counts what it deletes.
template<class T> struct counting_delete {
  int *count;
  constexpr counting_delete() : count(nullptr) {}
  constexpr explicit counting_delete(int *c) : count(c) {}
  TEST_CONSTEXPR23 void operator()(T *p) const {
    ++*count;
    delete p;
  }
};

struct job : ntd::owning_list_hook<void, counting_delete<job>> {
  int id;
  constexpr explicit job(int i) : id(i) {}
};

struct fjob : ntd::owning_forward_list_hook<void, counting_delete<fjob>> {
  int id;
  constexpr explicit fjob(int i) : id(i) {}
};

// An owning hook adds the size of its deleter.
static_assert(sizeof(ntd::owning_forward_list_hook<>) == sizeof(ntd::forward_list_hook<>), "");
static_assert(sizeof(ntd::owning_list_hook<>) == sizeof(ntd::list_hook<>), "");
static_assert(sizeof(ntd::owning_forward_list_hook<void, counting_delete<fjob>>) == 2 * sizeof(void *), "");
static_assert(sizeof(ntd::owning_list_hook<void, counting_delete<job>>) == 3 * sizeof(void *), "");

ASSERT_SAME_TYPE(decltype(std::declval<ntd::intrusive_list<job> &>().pop_front()), std::unique_ptr<job, counting_delete<job>>);

// Each element keeps the deleter it arrived with, and is handed back or deleted with it.
template<class C> TEST_CONSTEXPR23 bool owning_deleters() {
  typedef typename C::value_type T;
  typedef std::unique_ptr<T, counting_delete<T>> P;
  int d1 = 0;
  int d2 = 0;
  int d3 = 0;
  {
    C c;
    c.push_back(P(new T(1), counting_delete<T>(&d1)));
    c.push_back(P(new T(2), counting_delete<T>(&d2)));
    c.push_back(P(new T(3), counting_delete<T>(&d3)));
    P q = extract_second(c);
    CHECK(q->id == 2);
    CHECK(q.get_deleter().count == &d2);
    P p = c.pop_front();
    CHECK(p->id == 1);
    CHECK(p.get_deleter().count == &d1);
    { C m(std::move(c)); }
    CHECK(d1 == 0 && d2 == 0 && d3 == 1);
  }
  CHECK(d1 == 1 && d2 == 1 && d3 == 1);
  return true;
}

static void test_owning_deleters(void) {
  owning_deleters<ntd::intrusive_list<job>>();
  owning_deleters<ntd::intrusive_forward_list<fjob>>();
  CONSTEXPR23_TEST(owning_deleters<ntd::intrusive_list<job>>);
  CONSTEXPR23_TEST(owning_deleters<ntd::intrusive_forward_list<fjob>>);
}

// A copy of an element is unlinked; assigning to a listed element keeps its place and its deleter.
template<class C> TEST_CONSTEXPR23 bool owning_copies() {
  typedef typename C::value_type T;
  typedef std::unique_ptr<T, counting_delete<T>> P;
  int d1 = 0;
  int d2 = 0;
  C c;
  c.push_back(P(new T(1), counting_delete<T>(&d1)));
  c.push_back(P(new T(2), counting_delete<T>(&d2)));
  T t(c.front());
  CHECK(!linked(t));
  c.front() = c.back();
  P p = c.pop_front();
  CHECK(p->id == 2);
  CHECK(p.get_deleter().count == &d1);
  return true;
}

static void test_owning_copies(void) {
  owning_copies<ntd::intrusive_list<job>>();
  owning_copies<ntd::intrusive_forward_list<fjob>>();
  CONSTEXPR23_TEST(owning_copies<ntd::intrusive_list<job>>);
  CONSTEXPR23_TEST(owning_copies<ntd::intrusive_forward_list<fjob>>);
}

// Owning lists and elements with static storage duration are constant initialized.
#if __cplusplus >= 202002L
constinit OL static_owning_list;
constinit OF static_owning_forward_list;
constinit job static_job(0);
#endif

// Insertion takes a std::unique_ptr rvalue and leaves it null.

template<class C> TEST_CONSTEXPR23 bool owning_insert() {
  typedef typename C::value_type T;
  record<C> r;
  C c;
  std::unique_ptr<T> p = make(r, 2);
  T *e = p.get();
  c.push_back(std::move(p));
  CHECK(!p);
  CHECK(&c.front() == e);
  CHECK(linked(*e));
  p = make(r, 0);
  c.push_front(std::move(p));
  CHECK(!p);
  p = make(r, 3);
  c.push_back(std::move(p));
  CHECK(!p);
  p = make(r, 1);
  typename C::iterator i = insert_second(c, std::move(p));
  CHECK(!p);
  CHECK(*i == 1);
  CHECK(equals(c, {0, 1, 2, 3}));
  CHECK(consistent(c));
  CHECK(r.n == 0);
  return true;
}

static void test_owning_insert(void) {
  owning_insert<OL>();
  owning_insert<OF>();
  CONSTEXPR23_TEST(owning_insert<OL>);
  CONSTEXPR23_TEST(owning_insert<OF>);
}

// Removal destroys, each element once it is unlinked.

TEST_CONSTEXPR23 bool owning_erase() {
  record<OL> r;
  OL c;
  fill(c, r, {0, 1, 2, 3, 4, 5});
  r.on = &c;
  OL::iterator i = c.erase(std::next(c.cbegin()));
  CHECK(*i == 2);
  CHECK(destroyed_any(r, {1}));
  i = c.erase(std::next(c.cbegin()), std::next(c.cbegin(), 3));
  CHECK(*i == 4);
  CHECK(destroyed_any(r, {1, 2, 3}));
  CHECK(equals(c, {0, 4, 5}));
  c.clear();
  CHECK(destroyed_any(r, {0, 1, 2, 3, 4, 5}));
  CHECK(c.empty());
  CHECK(consistent(c));
  return true;
}

TEST_CONSTEXPR23 bool owning_erase_after() {
  record<OF> r;
  OF c;
  fill(c, r, {0, 1, 2, 3, 4, 5});
  r.on = &c;
  OF::iterator i = c.erase_after(c.cbegin());
  CHECK(*i == 2);
  CHECK(destroyed_any(r, {1}));
  i = c.erase_after(c.cbegin(), std::next(c.cbegin(), 3));
  CHECK(*i == 4);
  CHECK(destroyed_any(r, {1, 2, 3}));
  CHECK(equals(c, {0, 4, 5}));
  c.erase_after(std::next(c.cbegin()));
  CHECK(destroyed_any(r, {1, 2, 3, 5}));
  c.clear();
  CHECK(destroyed_any(r, {0, 1, 2, 3, 4, 5}));
  CHECK(c.empty());
  CHECK(consistent(c));
  return true;
}

static void test_owning_erase(void) {
  owning_erase();
  owning_erase_after();
  CONSTEXPR23_TEST(owning_erase);
  CONSTEXPR23_TEST(owning_erase_after);
}

template<class C> TEST_CONSTEXPR23 bool owning_remove() {
  typedef typename C::value_type T;
  {
    // remove() and non-member erase() destroy the element their argument refers to only after
    // comparing the rest.
    record<C> r;
    C c;
    fill(c, r, {1, 0, 1, 2, 1, 0});
    r.on = &c;
    CHECK(c.remove(c.front()) == 3);
    CHECK(destroyed_any(r, {0, 2, 4}));
    CHECK(equals(c, {0, 2, 0}));
    CHECK(erase(c, c.front()) == 2);
    CHECK(destroyed_any(r, {0, 2, 4, 1, 5}));
    CHECK(equals(c, {2}));
    CHECK(consistent(c));
  }
  record<C> r;
  C c;
  fill(c, r, {0, 1, 1, 2, 3, 3, 3, 4, 5, 6});
  r.on = &c;
  CHECK(c.unique() == 3);
  CHECK(destroyed_any(r, {2, 5, 6}));
  CHECK(c.remove_if([](const T &x) {
    return x % 3 == 0;
  }) == 3);
  CHECK(destroyed_any(r, {2, 5, 6, 0, 4, 9}));
  CHECK(erase(c, 2) == 1);
  CHECK(destroyed_any(r, {2, 5, 6, 0, 4, 9, 3}));
  CHECK(
    erase_if(
      c,
      [](const T &x) {
        return x > 4;
      }
    )
    == 1
  );
  CHECK(destroyed_any(r, {2, 5, 6, 0, 4, 9, 3, 8}));
  CHECK(equals(c, {1, 4}));
  CHECK(consistent(c));
  return true;
}

static void test_owning_remove(void) {
  owning_remove<OL>();
  owning_remove<OF>();
  CONSTEXPR23_TEST(owning_remove<OL>);
  CONSTEXPR23_TEST(owning_remove<OF>);
}

// Move assignment destroys the target's elements; the destructor destroys the rest.
template<class C> TEST_CONSTEXPR23 bool owning_assign() {
  record<C> r;
  {
    C a;
    C b;
    fill(a, r, {0, 1, 2});
    fill(b, r, {3, 4}, 3);
    r.on = &a;
    a = std::move(b);
    CHECK(destroyed_any(r, {0, 1, 2}));
    CHECK(equals(a, {3, 4}));
    CHECK(b.empty());
    CHECK(consistent(a));
    CHECK(consistent(b));
  }
  CHECK(destroyed_any(r, {0, 1, 2, 3, 4}));
  return true;
}

static void test_owning_assign(void) {
  owning_assign<OL>();
  owning_assign<OF>();
  CONSTEXPR23_TEST(owning_assign<OL>);
  CONSTEXPR23_TEST(owning_assign<OF>);
}

// pop_front(), pop_back(), extract() and extract_after() hand the element back, unlinked; a
// caller that ignores it destroys it.

template<class C> TEST_CONSTEXPR23 bool owning_hand_back() {
  typedef typename C::value_type T;
  record<C> r;
  C c;
  fill(c, r, {0, 1, 2, 3});
  r.on = &c;
  T *e = &c.front();
  std::unique_ptr<T> p = c.pop_front();
  CHECK(p.get() == e);
  e = &*std::next(c.begin());
  std::unique_ptr<T> q = extract_second(c);
  CHECK(q.get() == e);
  CHECK(r.n == 0);
  CHECK(equals(c, {1, 3}));
  CHECK(consistent(c));
  c.pop_front();
  CHECK(destroyed_any(r, {1}));
  return true;
}

TEST_CONSTEXPR23 bool owning_pop_back() {
  record<OL> r;
  OL c;
  fill(c, r, {0, 1});
  r.on = &c;
  li *e = &c.back();
  std::unique_ptr<li> p = c.pop_back();
  CHECK(p.get() == e);
  CHECK(r.n == 0);
  c.pop_back();
  CHECK(destroyed_any(r, {0}));
  CHECK(c.empty());
  return true;
}

static void test_owning_hand_back(void) {
  owning_hand_back<OL>();
  owning_hand_back<OF>();
  owning_pop_back();
  CONSTEXPR23_TEST(owning_hand_back<OL>);
  CONSTEXPR23_TEST(owning_hand_back<OF>);
  CONSTEXPR23_TEST(owning_pop_back);
}

// An element holding an owning list of its own kind, declared while the element is incomplete.

struct dir : ntd::owning_list_hook<> {
  ntd::intrusive_list<dir> children;
  int id;
  record<ntd::intrusive_list<dir>> *rec;
  TEST_CONSTEXPR23 dir(int i, record<ntd::intrusive_list<dir>> *r) : children(), id(i), rec(r) {}
  TEST_CONSTEXPR23 ~dir() {
    CHECK(!static_cast<const ntd::owning_list_hook<> &>(*this).is_linked());
    rec->ids[rec->n++] = id;
  }
};

TEST_CONSTEXPR23 bool owning_tree() {
  record<ntd::intrusive_list<dir>> r;
  std::unique_ptr<dir> root(new dir(0, &r));
  root->children.push_back(std::unique_ptr<dir>(new dir(1, &r)));
  root->children.push_back(std::unique_ptr<dir>(new dir(2, &r)));
  root->children.front().children.push_back(std::unique_ptr<dir>(new dir(3, &r)));
  root.reset();
  CHECK(destroyed_any(r, {0, 1, 2, 3}));
  return true;
}

static void test_owning_tree(void) {
  owning_tree();
  CONSTEXPR23_TEST(owning_tree);
}

// An element with an owning hook and non-owning hooks; its other lists unlink it before its owner
// destroys it.

struct by_id;
struct task : ntd::owning_list_hook<>, ntd::list_hook<by_id>, ntd::forward_list_hook<> {
  int id;
  record<ntd::intrusive_list<task>> *rec;
  TEST_CONSTEXPR23 task(int i, record<ntd::intrusive_list<task>> *r) : id(i), rec(r) {}
  TEST_CONSTEXPR23 ~task() {
    CHECK(!static_cast<const ntd::owning_list_hook<> &>(*this).is_linked());
    CHECK(!static_cast<const ntd::list_hook<by_id> &>(*this).is_linked());
    CHECK(!static_cast<const ntd::forward_list_hook<> &>(*this).is_linked());
    rec->ids[rec->n++] = id;
  }
};

TEST_CONSTEXPR23 bool owning_and_other_hooks() {
  record<ntd::intrusive_list<task>> r;
  {
    ntd::intrusive_list<task> owner;
    ntd::intrusive_list<task, by_id> index;
    ntd::intrusive_forward_list<task> recent;
    for (int k = 0; k < 3; ++k) {
      owner.push_back(std::unique_ptr<task>(new task(k, &r)));
    }
    for (task &t : owner) {
      index.push_front(t);
      recent.push_front(t);
    }
    index.pop_front();
    recent.pop_front();
    owner.pop_back();
    CHECK(destroyed_any(r, {2}));
  }
  CHECK(destroyed_any(r, {0, 1, 2}));
  return true;
}

static void test_owning_and_other_hooks(void) {
  owning_and_other_hooks();
  CONSTEXPR23_TEST(owning_and_other_hooks);
}

// The range forms take std::unique_ptr rvalues and leave them null.

// A range reading an array of std::unique_ptrs as rvalues.
template<class E> struct move_range {
  E *b;
  E *e;
  TEST_CONSTEXPR23 move_range(E *b_, E *e_) : b(b_), e(e_) {}
  TEST_CONSTEXPR23 std::move_iterator<E *> begin() const {
    return std::move_iterator<E *>(b);
  }
  TEST_CONSTEXPR23 std::move_iterator<E *> end() const {
    return std::move_iterator<E *>(e);
  }
};

#if defined(__cpp_deduction_guides)
static_assert(
  std::is_same<
    decltype(ntd::intrusive_list(std::declval<std::move_iterator<std::unique_ptr<li> *>>(), std::declval<std::move_iterator<std::unique_ptr<li> *>>())),
    OL>::value,
  ""
);
static_assert(std::is_same<decltype(ntd::intrusive_list(ntd::from_range, std::declval<move_range<std::unique_ptr<li>>>())), OL>::value, "");
static_assert(
  std::is_same<
    decltype(ntd::intrusive_forward_list(std::declval<std::move_iterator<std::unique_ptr<fi> *>>(), std::declval<std::move_iterator<std::unique_ptr<fi> *>>())),
    OF>::value,
  ""
);
static_assert(std::is_same<decltype(ntd::intrusive_forward_list(ntd::from_range, std::declval<move_range<std::unique_ptr<fi>>>())), OF>::value, "");
#endif

template<class C> TEST_CONSTEXPR23 bool owning_ranges() {
  typedef typename C::value_type T;
  typedef std::move_iterator<std::unique_ptr<T> *> M;
  typedef move_range<std::unique_ptr<T>> R;
  record<C> r;
  std::unique_ptr<T> p[10];
  for (int k = 0; k < 10; ++k) {
    p[k] = make(r, k);
  }
  C a(M(p), M(p + 2));
  insert_second(a, M(p + 2), M(p + 3));
  a.append_range(R(p + 3, p + 4));
  a.prepend_range(R(p + 4, p + 5));
  insert_range_second(a, R(p + 5, p + 6));
  CHECK(equals(a, {4, 5, 0, 2, 1, 3}));
  CHECK(consistent(a));
  C b(ntd::from_range, R(p + 6, p + 7));
  CHECK(equals(b, {6}));
  b.assign(M(p + 7), M(p + 8));
  CHECK(destroyed_any(r, {6}));
  CHECK(equals(b, {7}));
  b.assign_range(R(p + 8, p + 10));
  CHECK(destroyed_any(r, {6, 7}));
  CHECK(equals(b, {8, 9}));
  CHECK(consistent(b));
  for (const std::unique_ptr<T> &x : p) {
    CHECK(!x);
  }
  return true;
}

static void test_owning_ranges(void) {
  owning_ranges<OL>();
  owning_ranges<OF>();
  CONSTEXPR23_TEST(owning_ranges<OL>);
  CONSTEXPR23_TEST(owning_ranges<OF>);
}

#ifndef TEST_HAS_NO_EXCEPTIONS

template<class It> struct throwing_range {
  It b;
  It e;
  It begin() const {
    return b;
  }
  It end() const {
    return e;
  }
};

// A list holding elements 10 and 11, and a range over elements 0 to 3 that throws at the kth.
template<class C> struct range_case {
  typedef typename C::value_type T;
  typedef throwing_iterator<std::unique_ptr<T>, std::unique_ptr<T> &&> It;
  record<C> r;
  std::unique_ptr<T> p[4];
  C c;
  It first;
  It last;
  throwing_range<It> range;
  int k;

  explicit range_case(int k_) : r(), p(), c(), first{p, p + k_}, last{p + 4, p + k_}, range{first, last}, k(k_) {
    for (int j = 0; j < 4; ++j) {
      p[j] = make(r, j);
    }
    fill(c, r, {10, 11}, 10);
  }

  // Whether the range's first k elements were taken, and the rest left in it.
  bool taken() const {
    for (int j = 0; j < 4; ++j) {
      if (j < k ? !!p[j] : (!p[j] || p[j]->id != j || linked(*p[j]))) {
        return false;
      }
    }
    return true;
  }

  // Whether the list holds `pre`, then the elements taken, then `post`.
  bool holds(std::initializer_list<int> pre, std::initializer_list<int> post) const {
    int want[8] = {};
    int n = 0;
    for (int x : pre) {
      want[n++] = x;
    }
    for (int j = 0; j < k; ++j) {
      want[n++] = j;
    }
    for (int x : post) {
      want[n++] = x;
    }
    int m = 0;
    for (auto i = c.begin(); i != c.end(); ++i, ++m) {
      if (m == n || i->id != want[m]) {
        return false;
      }
    }
    return m == n && consistent(c);
  }
};

// An iterator that throws leaves what the list took in place, and the rest in the range.
template<class C> static void check_range_throws() {
  for (int k = 0; k < 4; ++k) {
    {
      range_case<C> t(k);
      try {
        insert_second(t.c, t.first, t.last);
        CHECK(false);
      } catch (int) {}
      CHECK(t.holds({10}, {11}));
      CHECK(t.taken());
      CHECK(t.r.n == 0);
    }
    {
      range_case<C> t(k);
      try {
        t.c.append_range(t.range);
        CHECK(false);
      } catch (int) {}
      CHECK(t.holds({10, 11}, {}));
      CHECK(t.taken());
      CHECK(t.r.n == 0);
    }
    {
      range_case<C> t(k);
      try {
        t.c.prepend_range(t.range);
        CHECK(false);
      } catch (int) {}
      CHECK(t.holds({}, {10, 11}));
      CHECK(t.taken());
      CHECK(t.r.n == 0);
    }
    {
      // assign removes the old elements first.
      range_case<C> t(k);
      try {
        t.c.assign(t.first, t.last);
        CHECK(false);
      } catch (int) {}
      CHECK(destroyed_any(t.r, {10, 11}));
      CHECK(t.holds({}, {}));
      CHECK(t.taken());
    }
    {
      // The constructor destroys what it took.
      range_case<C> t(k);
      try {
        C c(t.first, t.last);
        CHECK(false);
      } catch (int) {}
      CHECK(t.r.n == k);
      for (int j = 0; j < k; ++j) {
        CHECK(logged(t.r, j));
      }
      CHECK(t.taken());
    }
  }
}

static void test_owning_range_throws(void) {
  check_range_throws<OL>();
  check_range_throws<OF>();
}

// A predicate that throws leaves the list valid, without the elements already removed, which are
// destroyed.
template<class C> static void check_remove_throws() {
  typedef typename C::value_type T;
  {
    record<C> r;
    C c;
    fill(c, r, {0, 1, 2, 3, 4});
    r.on = &c;
    int num = 4;
    try {
      c.remove_if([&num](const T &x) {
        if (--num == 0) {
          throw 1;
        }
        return x % 2 == 0;
      });
      CHECK(false);
    } catch (int) {}
    CHECK(destroyed_any(r, {0, 2}));
    CHECK(equals(c, {1, 3, 4}));
    CHECK(consistent(c));
  }
  {
    record<C> r;
    C c;
    fill(c, r, {1, 1, 2, 2, 3, 3});
    r.on = &c;
    int num = 4;
    try {
      c.unique([&num](const T &x, const T &y) {
        if (--num == 0) {
          throw 1;
        }
        return x == y;
      });
      CHECK(false);
    } catch (int) {}
    CHECK(destroyed_any(r, {1, 3}));
    CHECK(equals(c, {1, 2, 3, 3}));
    CHECK(consistent(c));
  }
}

static void test_owning_remove_throws(void) {
  check_remove_throws<OL>();
  check_remove_throws<OF>();
}

#endif

}  // namespace

void run_ntd_owning_lists_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_owning_deleters);
  RUN_TEST(test_owning_copies);
  RUN_TEST(test_owning_insert);
  RUN_TEST(test_owning_erase);
  RUN_TEST(test_owning_remove);
  RUN_TEST(test_owning_assign);
  RUN_TEST(test_owning_hand_back);
  RUN_TEST(test_owning_tree);
  RUN_TEST(test_owning_and_other_hooks);
  RUN_TEST(test_owning_ranges);
#ifndef TEST_HAS_NO_EXCEPTIONS
  RUN_TEST(test_owning_range_throws);
  RUN_TEST(test_owning_remove_throws);
#endif
}
