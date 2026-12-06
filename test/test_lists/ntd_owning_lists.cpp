// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// Owning lists, whose elements derive from an owning hook, and the operations that hand elements
// back: what crosses the API, which elements each operation destroys, deleters, and exception
// safety when the caller's code throws.

#include "support.h"

#include <initializer_list>
#include <iterator>
#include <memory>
#include <type_traits>
#include <utility>

// From C++23, where std::unique_ptr is constexpr, the owning lists' tests also run in constant
// evaluation.
#if __cplusplus > 202002L
#define TEST_CONSTEXPR23    constexpr
#define CONSTEXPR23_TEST(f) static_assert(f(), #f)
#else
#define TEST_CONSTEXPR23
#define CONSTEXPR23_TEST(f)
#endif

namespace {

typedef ntd::intrusive_forward_list<node> F;
typedef ntd::intrusive_list<node> L;

// The ids of the elements destroyed, in order, and a list to check as each is.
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

// The elements destroyed, in order.
template<class C> TEST_CONSTEXPR23 bool destroyed(const record<C> &r, std::initializer_list<int> ids) {
  if (static_cast<std::size_t>(r.n) != ids.size()) {
    return false;
  }
  const int *k = r.ids;
  for (int id : ids) {
    if (*k++ != id) {
      return false;
    }
  }
  return true;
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

template<class Hook> TEST_CONSTEXPR23 bool linked(const item<Hook> &x) {
  return static_cast<const Hook &>(x).is_linked();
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

// The forms of insert, insert_range and extract that act at the second element of either list.
template<class T, class Tag, class... A>
TEST_CONSTEXPR23 auto insert_second(ntd::intrusive_list<T, Tag> &c, A &&...a) -> decltype(c.insert(c.cbegin(), std::forward<A>(a)...)) {
  return c.insert(std::next(c.cbegin()), std::forward<A>(a)...);
}
template<class T, class Tag, class... A>
TEST_CONSTEXPR23 auto insert_second(ntd::intrusive_forward_list<T, Tag> &c, A &&...a) -> decltype(c.insert_after(c.cbegin(), std::forward<A>(a)...)) {
  return c.insert_after(c.cbegin(), std::forward<A>(a)...);
}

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

// What crosses the API: an owning list takes std::unique_ptr rvalues and hands them back; a
// non-owning list takes non-const lvalues and hands back references.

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

static_assert(takes<OL, std::unique_ptr<li>>::value, "");
static_assert(takes_none<OL, std::unique_ptr<li> &>::value, "");
static_assert(takes_none<OL, li &>::value, "");
static_assert(takes_none<OL, li *>::value, "");
static_assert(takes<OF, std::unique_ptr<fi>>::value, "");
static_assert(takes_none<OF, std::unique_ptr<fi> &>::value, "");
static_assert(takes_none<OF, fi &>::value, "");
static_assert(takes_none<OF, fi *>::value, "");
static_assert(takes<L, node &>::value, "");
static_assert(takes_none<L, node>::value, "");
static_assert(takes_none<L, const node &>::value, "");
static_assert(takes<F, node &>::value, "");
static_assert(takes_none<F, node>::value, "");
static_assert(takes_none<F, const node &>::value, "");

ASSERT_SAME_TYPE(decltype(std::declval<OL &>().pop_front()), std::unique_ptr<li>);
ASSERT_SAME_TYPE(decltype(std::declval<OL &>().pop_back()), std::unique_ptr<li>);
ASSERT_SAME_TYPE(decltype(std::declval<OL &>().extract(std::declval<OL::iterator>())), std::unique_ptr<li>);
ASSERT_SAME_TYPE(decltype(std::declval<OF &>().pop_front()), std::unique_ptr<fi>);
ASSERT_SAME_TYPE(decltype(std::declval<OF &>().extract_after(std::declval<OF::iterator>())), std::unique_ptr<fi>);
ASSERT_SAME_TYPE(decltype(std::declval<L &>().pop_front()), node &);
ASSERT_SAME_TYPE(decltype(std::declval<L &>().pop_back()), node &);
ASSERT_SAME_TYPE(decltype(std::declval<L &>().extract(std::declval<L::iterator>())), node &);
ASSERT_SAME_TYPE(decltype(std::declval<F &>().pop_front()), node &);
ASSERT_SAME_TYPE(decltype(std::declval<F &>().extract_after(std::declval<F::iterator>())), node &);

static_assert(std::is_nothrow_move_constructible<OL>::value, "");
static_assert(std::is_nothrow_move_assignable<OL>::value, "");
static_assert(std::is_nothrow_move_constructible<OF>::value, "");
static_assert(std::is_nothrow_move_assignable<OF>::value, "");

static_assert(sizeof(OF) == sizeof(F), "");
static_assert(sizeof(OL) == sizeof(L), "");

// Deleters

// A deleter with state, which counts what it deletes.
template<class T> struct counting_delete {
  int *count;
  TEST_CONSTEXPR23 counting_delete() : count(nullptr) {}
  TEST_CONSTEXPR23 explicit counting_delete(int *c) : count(c) {}
  TEST_CONSTEXPR23 void operator()(T *p) const {
    ++*count;
    delete p;
  }
};

struct job : ntd::owning_list_hook<void, counting_delete<job>> {
  int id;
  TEST_CONSTEXPR23 explicit job(int i) : id(i) {}
};

struct fjob : ntd::owning_forward_list_hook<void, counting_delete<fjob>> {
  int id;
  TEST_CONSTEXPR23 explicit fjob(int i) : id(i) {}
};

// An owning hook adds the size of its deleter.
static_assert(sizeof(ntd::owning_forward_list_hook<>) == sizeof(ntd::forward_list_hook<>), "");
static_assert(sizeof(ntd::owning_list_hook<>) == sizeof(ntd::list_hook<>), "");
static_assert(sizeof(ntd::owning_forward_list_hook<void, counting_delete<fjob>>) == 2 * sizeof(void *), "");
static_assert(sizeof(ntd::owning_list_hook<void, counting_delete<job>>) == 3 * sizeof(void *), "");

ASSERT_SAME_TYPE(decltype(std::declval<ntd::intrusive_list<job> &>().pop_front()), std::unique_ptr<job, counting_delete<job>>);

// Each element keeps the deleter it arrived with, and is handed back or deleted with it.
template<class C> TEST_CONSTEXPR23 bool deleters() {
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

static void test_deleters(void) {
  deleters<ntd::intrusive_list<job>>();
  deleters<ntd::intrusive_forward_list<fjob>>();
  CONSTEXPR23_TEST(deleters<ntd::intrusive_list<job>>);
  CONSTEXPR23_TEST(deleters<ntd::intrusive_forward_list<fjob>>);
}

// Non-owning lists hand back the element they remove.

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
    CHECK(!static_cast<const ntd::list_hook<> &>(n[k]).is_linked());
  }
  for (int k : {0, 2}) {
    CHECK(!static_cast<const ntd::forward_list_hook<> &>(n[k]).is_linked());
  }
  return true;
}

static void test_hand_back(void) {
  hand_back();
  CONSTEXPR_TEST(hand_back);
}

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
  CHECK(destroyed(r, {1}));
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
  CHECK(destroyed(r, {1}));
  i = c.erase_after(c.cbegin(), std::next(c.cbegin(), 3));
  CHECK(*i == 4);
  CHECK(destroyed_any(r, {1, 2, 3}));
  CHECK(equals(c, {0, 4, 5}));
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
    r.on = nullptr;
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
  r.on = nullptr;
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
    r.on = nullptr;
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
  CHECK(!linked(*p));
  e = &*std::next(c.begin());
  std::unique_ptr<T> q = extract_second(c);
  CHECK(q.get() == e);
  CHECK(!linked(*q));
  CHECK(r.n == 0);
  CHECK(equals(c, {1, 3}));
  CHECK(consistent(c));
  c.pop_front();
  CHECK(destroyed(r, {1}));
  r.on = nullptr;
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
  CHECK(!linked(*p));
  CHECK(r.n == 0);
  c.pop_back();
  CHECK(destroyed(r, {0}));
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

// Ownership moves with the element in splice, merge, sort, swap and move construction: nothing is
// destroyed until the list that ends up with it is.

TEST_CONSTEXPR23 bool list_ownership_moves() {
  record<OL> r;
  {
    OL a;
    OL b;
    fill(a, r, {0, 1, 2});
    fill(b, r, {3, 4, 5}, 3);
    a.splice(a.end(), std::move(b));
    b.splice(b.end(), a, std::next(a.begin(), 4));
    b.splice(b.begin(), a, a.begin(), std::next(a.begin(), 2));
    CHECK(equals(a, {2, 3, 5}));
    CHECK(equals(b, {0, 1, 4}));
    a.merge(b);
    a.sort([](const li &x, const li &y) {
      return y < x;
    });
    OL c(std::move(a));
    swap(b, c);
    CHECK(equals(b, {5, 4, 3, 2, 1, 0}));
    CHECK(a.empty() && c.empty());
    CHECK(consistent(b));
    CHECK(r.n == 0);
  }
  CHECK(destroyed_any(r, {0, 1, 2, 3, 4, 5}));
  return true;
}

TEST_CONSTEXPR23 bool forward_list_ownership_moves() {
  record<OF> r;
  {
    OF a;
    OF b;
    fill(a, r, {0, 1, 2});
    fill(b, r, {3, 4, 5}, 3);
    a.splice_after(std::next(a.cbegin(), 2), std::move(b));
    b.splice_after(b.cbefore_begin(), a, std::next(a.cbegin(), 3));
    b.splice_after(b.cbefore_begin(), a, a.cbefore_begin(), std::next(a.cbegin(), 2));
    CHECK(equals(a, {2, 3, 5}));
    CHECK(equals(b, {0, 1, 4}));
    a.merge(b);
    a.sort([](const fi &x, const fi &y) {
      return y < x;
    });
    OF c(std::move(a));
    swap(b, c);
    CHECK(equals(b, {5, 4, 3, 2, 1, 0}));
    CHECK(a.empty() && c.empty());
    CHECK(consistent(b));
    CHECK(r.n == 0);
  }
  CHECK(destroyed_any(r, {0, 1, 2, 3, 4, 5}));
  return true;
}

static void test_ownership_moves(void) {
  list_ownership_moves();
  forward_list_ownership_moves();
  CONSTEXPR23_TEST(list_ownership_moves);
  CONSTEXPR23_TEST(forward_list_ownership_moves);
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

TEST_CONSTEXPR23 bool tree() {
  record<ntd::intrusive_list<dir>> r;
  std::unique_ptr<dir> root(new dir(0, &r));
  root->children.push_back(std::unique_ptr<dir>(new dir(1, &r)));
  root->children.push_back(std::unique_ptr<dir>(new dir(2, &r)));
  root->children.front().children.push_back(std::unique_ptr<dir>(new dir(3, &r)));
  root.reset();
  CHECK(destroyed_any(r, {0, 1, 2, 3}));
  return true;
}

static void test_tree(void) {
  tree();
  CONSTEXPR23_TEST(tree);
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
    CHECK(static_cast<const ntd::owning_list_hook<> &>(owner.back()).is_linked());
    CHECK(static_cast<const ntd::list_hook<by_id> &>(owner.back()).is_linked());
    CHECK(static_cast<const ntd::forward_list_hook<> &>(owner.back()).is_linked());
    CHECK(&index.pop_front() == &owner.back());
    CHECK(&recent.pop_front() == &owner.back());
    owner.pop_back();
    CHECK(destroyed(r, {2}));
    CHECK(index.size() == 2 && owner.size() == 2);
    CHECK(&index.front() == &owner.back());
    CHECK(&recent.front() == &owner.back());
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
  CHECK(destroyed(r, {6}));
  CHECK(equals(b, {7}));
  b.assign_range(R(p + 8, p + 10));
  CHECK(destroyed(r, {6, 7}));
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

// Owning lists with static storage duration are constant initialized.

#if __cplusplus >= 202002L
constinit OL static_owning_list;
constinit OF static_owning_forward_list;
#else
OL static_owning_list;
OF static_owning_forward_list;
#endif

static void test_owning_static_storage(void) {
  CHECK(static_owning_list.empty());
  CHECK(static_owning_forward_list.empty());
}

#ifndef TEST_HAS_NO_EXCEPTIONS

// An input iterator over std::unique_ptrs, yielding rvalues, that throws when it reaches throw_at.
template<class T> struct throwing_iterator {
  typedef std::input_iterator_tag iterator_category;
  typedef std::unique_ptr<T> value_type;
  typedef std::ptrdiff_t difference_type;
  typedef std::unique_ptr<T> *pointer;
  typedef std::unique_ptr<T> &&reference;

  std::unique_ptr<T> *p;
  std::unique_ptr<T> *throw_at;

  std::unique_ptr<T> &&operator*() const {
    if (p == throw_at) {
      throw 1;
    }
    return std::move(*p);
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

template<class T> struct throwing_range {
  throwing_iterator<T> b;
  throwing_iterator<T> e;
  throwing_iterator<T> begin() const {
    return b;
  }
  throwing_iterator<T> end() const {
    return e;
  }
};

// A list holding elements 10 and 11, and a range over elements 0 to 3 that throws at the kth.
template<class C> struct range_case {
  typedef typename C::value_type T;
  record<C> r;
  std::unique_ptr<T> p[4];
  C c;
  throwing_iterator<T> first;
  throwing_iterator<T> last;
  throwing_range<T> range;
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
    r.on = nullptr;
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
    r.on = nullptr;
  }
}

static void test_owning_remove_throws(void) {
  check_remove_throws<OL>();
  check_remove_throws<OF>();
}

// A comparison that throws leaves each element on exactly one of the lists, owned once.
template<class C> static void check_merge_throws() {
  typedef typename C::value_type T;
  for (int k = 1; k < 12; ++k) {
    record<C> r;
    {
      C c1;
      C c2;
      fill(c1, r, {1, 3, 5, 7});
      fill(c2, r, {0, 2, 4, 6, 8}, 4);
      int num = k;
      try {
        c1.merge(c2, [&num](const T &x, const T &y) {
          if (--num == 0) {
            throw 1;
          }
          return x < y;
        });
      } catch (int) {}
      CHECK(std::distance(c1.begin(), c1.end()) + std::distance(c2.begin(), c2.end()) == 9);
      CHECK(consistent(c1));
      CHECK(consistent(c2));
      CHECK(r.n == 0);
    }
    CHECK(destroyed_any(r, {0, 1, 2, 3, 4, 5, 6, 7, 8}));
  }
}

static void test_owning_merge_throws(void) {
  check_merge_throws<OL>();
  check_merge_throws<OF>();
}

template<class C> static void check_sort_throws() {
  typedef typename C::value_type T;
  for (int k = 1; k < 40; ++k) {
    record<C> r;
    {
      C c;
      fill(c, r, {4, 8, 1, 0, 5, 7, 2, 3, 6, 11, 10, 9});
      int num = k;
      try {
        c.sort([&num](const T &x, const T &y) {
          if (--num == 0) {
            throw 1;
          }
          return x < y;
        });
      } catch (int) {}
      CHECK(std::distance(c.begin(), c.end()) == 12);
      CHECK(consistent(c));
      CHECK(r.n == 0);
    }
    CHECK(destroyed_any(r, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}));
  }
}

static void test_owning_sort_throws(void) {
  check_sort_throws<OL>();
  check_sort_throws<OF>();
}

#endif

}  // namespace

void run_ntd_owning_lists_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_deleters);
  RUN_TEST(test_hand_back);
  RUN_TEST(test_owning_insert);
  RUN_TEST(test_owning_erase);
  RUN_TEST(test_owning_remove);
  RUN_TEST(test_owning_assign);
  RUN_TEST(test_owning_hand_back);
  RUN_TEST(test_ownership_moves);
  RUN_TEST(test_tree);
  RUN_TEST(test_owning_and_other_hooks);
  RUN_TEST(test_owning_ranges);
  RUN_TEST(test_owning_static_storage);
#ifndef TEST_HAS_NO_EXCEPTIONS
  RUN_TEST(test_owning_range_throws);
  RUN_TEST(test_owning_remove_throws);
  RUN_TEST(test_owning_merge_throws);
  RUN_TEST(test_owning_sort_throws);
#endif
}
