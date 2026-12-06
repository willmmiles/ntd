// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// ntd::intrusive_forward_list and ntd::intrusive_list follow C++23's std::forward_list and
// std::list, linking elements through a hook that decides whether the list owns them;
// docs/lists.md lists the differences.

#pragma once

#include "config.h"

#include <cstddef>
#include <iterator>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>

#if __cplusplus >= 202002L
#include <compare>
#include <concepts>
#endif
#if __cplusplus > 202002L
#include <ranges>
#endif

namespace ntd {
inline namespace NTD_ABI_NAMESPACE {

#if defined(__cpp_lib_containers_ranges)
using std::from_range;
using std::from_range_t;
#else
struct from_range_t {
  explicit from_range_t() = default;
};
constexpr from_range_t from_range{};
#endif

template<class Tag = void> class forward_list_hook;
template<class Tag = void> class list_hook;
template<class Tag = void, class D = void> class owning_forward_list_hook;
template<class Tag = void, class D = void> class owning_list_hook;
template<class T, class Tag = void> class intrusive_forward_list;
template<class T, class Tag = void> class intrusive_list;

namespace detail {

template<class Tag> class forward_list_hook_base;
template<class Tag> class list_hook_base;
template<class T, class Hook, bool Const> class list_iterator;

// The links are private, because a hook puts their names into the element's scope.
class forward_link {
  forward_link *next_;

  template<class> friend class forward_list_hook_base;
  template<class, class> friend class ntd::intrusive_forward_list;
  template<class, class, bool> friend class list_iterator;

public:
  constexpr explicit forward_link(forward_link *next) noexcept : next_(next) {}
};

class list_link {
  list_link *next_;
  list_link *prev_;

  template<class> friend class list_hook_base;
  template<class, class> friend class ntd::intrusive_list;
  template<class, class, bool> friend class list_iterator;

public:
  constexpr list_link(list_link *next, list_link *prev) noexcept : next_(next), prev_(prev) {}
};

// The links of every hook for Tag, owning or not.  Lists and iterators reach elements through
// this base, so they need not know which hook T has.  It points to itself while unlinked.  Copies
// are unlinked, and assigning to it leaves its links alone.
template<class Tag> class forward_list_hook_base : public forward_link {
public:
  using link_type = forward_link;

  constexpr forward_list_hook_base() noexcept : forward_link(this) {}
  constexpr forward_list_hook_base(const forward_list_hook_base &) noexcept : forward_link(this) {}
  NTD_CONSTEXPR14 forward_list_hook_base &operator=(const forward_list_hook_base &) noexcept {
    return *this;
  }
  NTD_CONSTEXPR20 ~forward_list_hook_base() {
    NTD_ASSERT(!is_linked());
  }

  constexpr bool is_linked() const noexcept {
    return next_ != this;
  }
};

template<class Tag> class list_hook_base : public list_link {
public:
  using link_type = list_link;

  constexpr list_hook_base() noexcept : list_link(this, this) {}
  constexpr list_hook_base(const list_hook_base &) noexcept : list_link(this, this) {}
  NTD_CONSTEXPR14 list_hook_base &operator=(const list_hook_base &) noexcept {
    return *this;
  }
  NTD_CONSTEXPR20 ~list_hook_base() {
    NTD_ASSERT(!is_linked());
  }

  constexpr bool is_linked() const noexcept {
    return next_ != this;
  }
};

// Base is the element's base class, so these are static_casts, and T may be incomplete until
// they are instantiated.
template<class T, class Base> struct hook_cast {
  using link = typename Base::link_type;
  static constexpr T *value(link *l) noexcept {
    static_assert(std::is_convertible<T *, Base *>::value, "T must derive publicly from one hook for the list's Tag");
    return static_cast<T *>(static_cast<Base *>(l));
  }
  static constexpr link *to_link(T &t) noexcept {
    static_assert(std::is_convertible<T *, Base *>::value, "T must derive publicly from one hook for the list's Tag");
    // Converting a pointer, not a reference, lets GCC's constant evaluation delete the element
    // after casting back.
    return static_cast<Base *>(std::addressof(t));
  }
};

// What a list does with the elements it takes in and hands back.  `in` is what insertion takes
// and `out` what pop_front() and extract() return; dispose() is what removal does.
template<class T, class Ownership> struct owner;

struct unowned {};
template<class D> struct unique_ownership {};

template<class T> struct owner<T, unowned> {
  using owning = std::false_type;
  using in = T &;
  using out = T &;
  static NTD_CONSTEXPR14 T &adopt(T &t) noexcept {
    return t;
  }
  static NTD_CONSTEXPR14 T &release(T &t) noexcept {
    return t;
  }
  static NTD_CONSTEXPR14 void dispose(T &) noexcept {}
};

// Every owning hook derives from this, so an element with two of them is detected.
struct owning_hook_base {};

// The deleter an owning hook keeps for its element.  An empty one has no state to keep, so it
// takes no space and is made anew when the element is handed back.
template<class D, bool Empty = std::is_void<D>::value || std::is_empty<D>::value> class deleter_slot : public owning_hook_base {
  D deleter_;

  template<class, class> friend struct owner;

  template<class X> NTD_CONSTEXPR14 void keep_deleter(X &&d) noexcept {
    deleter_ = std::forward<X>(d);
  }
  template<class X> NTD_CONSTEXPR14 X take_deleter() noexcept {
    return std::move(deleter_);
  }

public:
  constexpr deleter_slot() noexcept(std::is_nothrow_default_constructible<D>::value) : deleter_() {}
  constexpr deleter_slot(const deleter_slot &) noexcept(std::is_nothrow_default_constructible<D>::value) : deleter_() {}
  NTD_CONSTEXPR14 deleter_slot &operator=(const deleter_slot &) noexcept {
    return *this;
  }
};

template<class D> class deleter_slot<D, true> : public owning_hook_base {
  template<class, class> friend struct owner;

  template<class X> NTD_CONSTEXPR14 void keep_deleter(X &&) noexcept {}
  template<class X> constexpr X take_deleter() const noexcept {
    return X();
  }
};

template<class T, class D> struct owner<T, unique_ownership<D>> {
  static_assert(std::is_convertible<T *, owning_hook_base *>::value, "An element may have only one owning hook");

  using owning = std::true_type;
  using deleter_type = typename std::conditional<std::is_void<D>::value, std::default_delete<T>, D>::type;
  using pointer = std::unique_ptr<T, deleter_type>;
  using in = pointer &&;
  using out = pointer;

  static NTD_CONSTEXPR20 T &adopt(pointer &&p) noexcept {
    NTD_ASSERT(p != nullptr);
    slot(*p).keep_deleter(std::move(p.get_deleter()));
    return *p.release();
  }
  static NTD_CONSTEXPR20 pointer release(T &t) noexcept {
    return pointer(&t, slot(t).template take_deleter<deleter_type>());
  }
  // The deleter moves out of the element first, as it is destroyed with it.  Calling it directly,
  // not through a unique_ptr, leaves nothing for a compiler that outlines ~unique_ptr to keep.
  static NTD_CONSTEXPR20 void dispose(T &t) noexcept {
    deleter_type d = slot(t).template take_deleter<deleter_type>();
    d(std::addressof(t));
  }

private:
  static NTD_CONSTEXPR14 deleter_slot<D> &slot(T &t) noexcept {
    return t;
  }
};

template<class T, class Hook, bool Const> class list_iterator {
  using link = typename Hook::link_type;
  link *p_;

  template<class, class> friend class ntd::intrusive_forward_list;
  template<class, class> friend class ntd::intrusive_list;
  template<class, class, bool> friend class list_iterator;

  constexpr explicit list_iterator(link *p) noexcept : p_(p) {}

public:
  using iterator_category = typename std::conditional<std::is_same<link, list_link>::value, std::bidirectional_iterator_tag, std::forward_iterator_tag>::type;
  using value_type = T;
  using difference_type = std::ptrdiff_t;
  using pointer = typename std::conditional<Const, const T *, T *>::type;
  using reference = typename std::conditional<Const, const T &, T &>::type;

  constexpr list_iterator() noexcept : p_(nullptr) {}
  template<bool C, typename std::enable_if<Const && !C, int>::type = 0> constexpr list_iterator(const list_iterator<T, Hook, C> &o) noexcept : p_(o.p_) {}

  constexpr reference operator*() const noexcept {
    return *hook_cast<T, Hook>::value(p_);
  }
  constexpr pointer operator->() const noexcept {
    return hook_cast<T, Hook>::value(p_);
  }

  NTD_CONSTEXPR14 list_iterator &operator++() noexcept {
    p_ = p_->next_;
    return *this;
  }
  NTD_CONSTEXPR14 list_iterator operator++(int) noexcept {
    list_iterator r = *this;
    p_ = p_->next_;
    return r;
  }
  NTD_CONSTEXPR14 list_iterator &operator--() noexcept {
    p_ = p_->prev_;
    return *this;
  }
  NTD_CONSTEXPR14 list_iterator operator--(int) noexcept {
    list_iterator r = *this;
    p_ = p_->prev_;
    return r;
  }

  friend constexpr bool operator==(const list_iterator &a, const list_iterator &b) noexcept {
    return a.p_ == b.p_;
  }
  friend constexpr bool operator!=(const list_iterator &a, const list_iterator &b) noexcept {
    return a.p_ != b.p_;
  }
};

struct equal_to {
  template<class A, class B> constexpr bool operator()(const A &a, const B &b) const {
    return a == b;
  }
};

struct less {
  template<class A, class B> constexpr bool operator()(const A &a, const B &b) const {
    return a < b;
  }
};

template<class It> NTD_CONSTEXPR14 bool range_equal(It a, It ae, It b, It be) {
  for (; a != ae && b != be; ++a, ++b) {
    if (!(*a == *b)) {
      return false;
    }
  }
  return a == ae && b == be;
}

#if __cplusplus >= 202002L
struct synth_three_way {
  template<class A> constexpr auto operator()(const A &a, const A &b) const {
    if constexpr (std::three_way_comparable<A>) {
      return a <=> b;
    } else {
      if (a < b) {
        return std::weak_ordering::less;
      }
      if (b < a) {
        return std::weak_ordering::greater;
      }
      return std::weak_ordering::equivalent;
    }
  }
};

template<class T> using synth_three_way_result = decltype(synth_three_way{}(std::declval<const T &>(), std::declval<const T &>()));

template<class T, class It> constexpr synth_three_way_result<T> range_three_way(It a, It ae, It b, It be) {
  for (; a != ae && b != be; ++a, ++b) {
    auto c = synth_three_way{}(*a, *b);
    if (c != 0) {
      return c;
    }
  }
  return a != ae ? std::strong_ordering::greater : b != be ? std::strong_ordering::less : std::strong_ordering::equal;
}
#else
template<class It> bool range_less(It a, It ae, It b, It be) {
  for (; a != ae && b != be; ++a, ++b) {
    if (*a < *b) {
      return true;
    }
    if (*b < *a) {
      return false;
    }
  }
  return a == ae && b != be;
}
#endif

template<class R> NTD_CONSTEXPR20 auto range_begin(R &r) -> decltype(std::begin(r)) {
  return std::begin(r);
}
template<class R> NTD_CONSTEXPR20 auto range_end(R &r) -> decltype(std::end(r)) {
  return std::end(r);
}

}  // namespace detail

// Base class for elements of intrusive_forward_list<T, Tag> that the list does not own.
template<class Tag> class forward_list_hook : public detail::forward_list_hook_base<Tag> {};

// Base class for elements of intrusive_list<T, Tag> that the list does not own.
template<class Tag> class list_hook : public detail::list_hook_base<Tag> {};

// Base class for elements that intrusive_forward_list<T, Tag> owns, deleting them with D, or
// with std::default_delete<T> when D is void.
template<class Tag, class D> class owning_forward_list_hook : public detail::forward_list_hook_base<Tag>, public detail::deleter_slot<D> {};

// Base class for elements that intrusive_list<T, Tag> owns; as owning_forward_list_hook.
template<class Tag, class D> class owning_list_hook : public detail::list_hook_base<Tag>, public detail::deleter_slot<D> {};

namespace detail {

// The ownership of T's hook for Tag.  Overload resolution needs T complete, so lists name these
// only inside member templates and member function bodies.  A T with no hook for Tag cannot be
// linked, but an empty list of it can still be made and destroyed.
template<class Tag> unowned forward_ownership(...);
template<class Tag> unowned forward_ownership(forward_list_hook<Tag> *);
template<class Tag, class D> unique_ownership<D> forward_ownership(owning_forward_list_hook<Tag, D> *);
template<class Tag> unowned list_ownership(...);
template<class Tag> unowned list_ownership(list_hook<Tag> *);
template<class Tag, class D> unique_ownership<D> list_ownership(owning_list_hook<Tag, D> *);

// The element type of a range of link pointers, for the deduction guides.
template<class V> struct range_element {
  using type = V;
};
template<class T, class D> struct range_element<std::unique_ptr<T, D>> {
  using type = T;
};

}  // namespace detail

// A singly linked list of elements deriving from a forward list hook for Tag.  It holds the first
// link and the last element, which is the head link while the list is empty.
template<class T, class Tag> class intrusive_forward_list {
  using base = detail::forward_list_hook_base<Tag>;
  using link = detail::forward_link;
  using cast = detail::hook_cast<T, base>;
  // U defers the lookup until T is complete; naming it while T is incomplete is an error.
  template<class U> using owner = detail::owner<T, decltype((void)sizeof(U), detail::forward_ownership<Tag>(static_cast<U *>(nullptr)))>;

public:
  using value_type = T;
  using reference = T &;
  using const_reference = const T &;
  using pointer = T *;
  using const_pointer = const T *;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using iterator = detail::list_iterator<T, base, false>;
  using const_iterator = detail::list_iterator<T, base, true>;

  constexpr intrusive_forward_list() noexcept : head_(nullptr), tail_(&head_) {}
  template<class It> NTD_CONSTEXPR20 intrusive_forward_list(It first, It last) : intrusive_forward_list() {
    insert_after(cbefore_begin(), first, last);
  }
  template<class R> NTD_CONSTEXPR20 intrusive_forward_list(from_range_t, R &&r) : intrusive_forward_list() {
    insert_range_after(cbefore_begin(), r);
  }
  intrusive_forward_list(const intrusive_forward_list &) = delete;
  NTD_CONSTEXPR20 intrusive_forward_list(intrusive_forward_list &&o) noexcept : intrusive_forward_list() {
    take(o);
  }
  NTD_CONSTEXPR20 ~intrusive_forward_list() {
    clear();
  }

  intrusive_forward_list &operator=(const intrusive_forward_list &) = delete;
  // o must not belong to one of this list's elements.  A self-move leaves the list empty.
  NTD_CONSTEXPR20 intrusive_forward_list &operator=(intrusive_forward_list &&o) noexcept {
    clear();
    take(o);
    return *this;
  }
  template<class It> NTD_CONSTEXPR20 void assign(It first, It last) {
    clear();
    insert_after(cbefore_begin(), first, last);
  }
  template<class R> NTD_CONSTEXPR20 void assign_range(R &&r) {
    clear();
    insert_range_after(cbefore_begin(), r);
  }

  NTD_CONSTEXPR20 iterator before_begin() noexcept {
    return iterator(&head_);
  }
  NTD_CONSTEXPR20 const_iterator before_begin() const noexcept {
    return const_iterator(const_cast<link *>(&head_));
  }
  NTD_CONSTEXPR20 const_iterator cbefore_begin() const noexcept {
    return before_begin();
  }
  NTD_CONSTEXPR20 iterator begin() noexcept {
    return iterator(head_.next_);
  }
  NTD_CONSTEXPR20 const_iterator begin() const noexcept {
    return const_iterator(head_.next_);
  }
  NTD_CONSTEXPR20 const_iterator cbegin() const noexcept {
    return begin();
  }
  NTD_CONSTEXPR20 iterator end() noexcept {
    return iterator(nullptr);
  }
  NTD_CONSTEXPR20 const_iterator end() const noexcept {
    return const_iterator(nullptr);
  }
  NTD_CONSTEXPR20 const_iterator cend() const noexcept {
    return end();
  }

  NTD_NODISCARD NTD_CONSTEXPR20 bool empty() const noexcept {
    return head_.next_ == nullptr;
  }
  NTD_CONSTEXPR20 size_type max_size() const noexcept {
    return static_cast<size_type>(std::numeric_limits<difference_type>::max());
  }

  NTD_CONSTEXPR20 reference front() {
    NTD_ASSERT(!empty());
    return *cast::value(head_.next_);
  }
  NTD_CONSTEXPR20 const_reference front() const {
    NTD_ASSERT(!empty());
    return *cast::value(head_.next_);
  }
  NTD_CONSTEXPR20 reference back() {
    NTD_ASSERT(!empty());
    return *cast::value(tail_);
  }
  NTD_CONSTEXPR20 const_reference back() const {
    NTD_ASSERT(!empty());
    return *cast::value(tail_);
  }

  // Insertion takes the hook's link pointer: T & for a list that does not own its elements, and
  // std::unique_ptr<T, D> && for one that does.
  template<class U = T> NTD_CONSTEXPR20 void push_front(typename owner<U>::in t) {
    insert_after<U>(cbefore_begin(), std::forward<typename owner<U>::in>(t));
  }
  template<class U = T> NTD_CONSTEXPR20 void push_back(typename owner<U>::in t) {
    link *n = cast::to_link(owner<U>::adopt(std::forward<typename owner<U>::in>(t)));
    NTD_ASSERT(n->next_ == n);
    // Loading before storing spares the ESP32 a memw, which its PSRAM workaround puts between a
    // store and a later load.
    link *last = tail_;
    n->next_ = nullptr;
    last->next_ = n;
    tail_ = n;
  }
  template<class R> NTD_CONSTEXPR20 void prepend_range(R &&r) {
    insert_range_after(cbefore_begin(), r);
  }
  template<class R> NTD_CONSTEXPR20 void append_range(R &&r) {
    insert_range_after(const_iterator(tail_), r);
  }
  template<class U = T> NTD_CONSTEXPR20 typename owner<U>::out pop_front() {
    NTD_ASSERT(!empty());
    link *n = head_.next_;
    unlink_after(&head_);
    return owner<U>::release(*cast::value(n));
  }

  template<class U = T> NTD_CONSTEXPR20 iterator insert_after(const_iterator pos, typename owner<U>::in t) {
    return iterator(link_after(pos.p_, owner<U>::adopt(std::forward<typename owner<U>::in>(t))));
  }
  template<class It> NTD_CONSTEXPR20 iterator insert_after(const_iterator pos, It first, It last) {
    return insert_after_(pos, first, last);
  }
  template<class R> NTD_CONSTEXPR20 iterator insert_range_after(const_iterator pos, R &&r) {
    return insert_after_(pos, detail::range_begin(r), detail::range_end(r));
  }

  NTD_CONSTEXPR20 iterator erase_after(const_iterator pos) {
    return iterator(erase_after(pos.p_));
  }
  NTD_CONSTEXPR20 iterator erase_after(const_iterator first, const_iterator last) {
    while (first != last && first.p_->next_ != last.p_) {
      erase_after(first);
    }
    return iterator(last.p_);
  }
  template<class U = T> NTD_CONSTEXPR20 typename owner<U>::out extract_after(const_iterator pos) {
    link *n = pos.p_->next_;
    unlink_after(pos.p_);
    return owner<U>::release(*cast::value(n));
  }

  NTD_CONSTEXPR20 void swap(intrusive_forward_list &o) noexcept {
    intrusive_forward_list t(std::move(o));
    o.take(*this);
    take(t);
  }

  NTD_CONSTEXPR20 void clear() noexcept {
    clear_(typename owner<T>::owning());
  }

  NTD_CONSTEXPR20 void splice_after(const_iterator pos, intrusive_forward_list &o) {
    NTD_ASSERT(&o != this);
    if (o.empty()) {
      return;
    }
    link *p = pos.p_;
    o.tail_->next_ = p->next_;
    p->next_ = o.head_.next_;
    if (tail_ == p) {
      tail_ = o.tail_;
    }
    o.head_.next_ = nullptr;
    o.tail_ = &o.head_;
  }
  NTD_CONSTEXPR20 void splice_after(const_iterator pos, intrusive_forward_list &&o) {
    splice_after(pos, o);
  }
  // Moves the element after i.
  NTD_CONSTEXPR20 void splice_after(const_iterator pos, intrusive_forward_list &o, const_iterator i) {
    link *p = pos.p_;
    link *b = i.p_;
    link *n = b->next_;
    if (p == b || p == n) {
      return;
    }
    b->next_ = n->next_;
    if (o.tail_ == n) {
      o.tail_ = b;
    }
    n->next_ = p->next_;
    p->next_ = n;
    if (tail_ == p) {
      tail_ = n;
    }
  }
  NTD_CONSTEXPR20 void splice_after(const_iterator pos, intrusive_forward_list &&o, const_iterator i) {
    splice_after(pos, o, i);
  }
  // Moves the elements in (first, last).
  NTD_CONSTEXPR20 void splice_after(const_iterator pos, intrusive_forward_list &o, const_iterator first, const_iterator last) {
    link *f = first.p_;
    link *l = last.p_;
    if (f == l || f->next_ == l) {
      return;
    }
    link *s = f->next_;
    link *e = s;
    while (e->next_ != l) {
      e = e->next_;
    }
    f->next_ = l;
    if (o.tail_ == e) {
      o.tail_ = f;
    }
    link *p = pos.p_;
    e->next_ = p->next_;
    p->next_ = s;
    if (tail_ == p) {
      tail_ = e;
    }
  }
  NTD_CONSTEXPR20 void splice_after(const_iterator pos, intrusive_forward_list &&o, const_iterator first, const_iterator last) {
    splice_after(pos, o, first, last);
  }

  NTD_CONSTEXPR20 size_type remove(const T &value) {
    return remove_if_(equal_to_value{value}, std::addressof(value));
  }
  template<class P> NTD_CONSTEXPR20 size_type remove_if(P pred) {
    return remove_if_(pred, nullptr);
  }

  NTD_CONSTEXPR20 size_type unique() {
    return unique(detail::equal_to());
  }
  // Compares each element with the first of its group.
  template<class P> NTD_CONSTEXPR20 size_type unique(P pred) {
    size_type n = 0;
    link *r = head_.next_;
    if (r == nullptr) {
      return 0;
    }
    while (link *c = r->next_) {
      if (pred(*cast::value(r), *cast::value(c))) {
        erase_after(const_iterator(r));
        ++n;
      } else {
        r = c;
      }
    }
    return n;
  }

  NTD_CONSTEXPR20 void merge(intrusive_forward_list &o) {
    merge(o, detail::less());
  }
  NTD_CONSTEXPR20 void merge(intrusive_forward_list &&o) {
    merge(o, detail::less());
  }
  template<class C> NTD_CONSTEXPR20 void merge(intrusive_forward_list &&o, C comp) {
    merge(o, comp);
  }
  // Moves each element of o in after the last element of this list not greater than it.
  template<class C> NTD_CONSTEXPR20 void merge(intrusive_forward_list &o, C comp) {
    if (&o == this) {
      return;
    }
    link *p = &head_;
    while (!o.empty()) {
      link *c = p->next_;
      if (c == nullptr) {
        splice_after(const_iterator(p), o);
        return;
      }
      if (comp(o.front(), *cast::value(c))) {
        splice_after(const_iterator(p), o, o.cbefore_begin());
        p = p->next_;
      } else {
        p = c;
      }
    }
  }

  NTD_CONSTEXPR20 void sort() {
    sort(detail::less());
  }
  // Bottom-up merge sort, splicing one element at a time, so the list stays valid if comp throws.
  template<class C> NTD_CONSTEXPR20 void sort(C comp) {
    for (size_type width = 1;; width *= 2) {
      size_type merges = 0;
      link *before = &head_;
      while (before->next_ != nullptr) {
        ++merges;
        link *a_last = before->next_;
        size_type ra = 1;
        while (ra < width && a_last->next_ != nullptr) {
          a_last = a_last->next_;
          ++ra;
        }
        // The run after a_last merges into the run before it, ahead of p->next_.
        link *p = before;
        size_type rb = width;
        while (ra != 0 && rb != 0 && a_last->next_ != nullptr) {
          if (comp(*cast::value(a_last->next_), *cast::value(p->next_))) {
            splice_after(const_iterator(p), *this, const_iterator(a_last));
            --rb;
          } else {
            --ra;
          }
          p = p->next_;
        }
        while (rb != 0 && a_last->next_ != nullptr) {
          a_last = a_last->next_;
          --rb;
        }
        before = a_last;
      }
      if (merges <= 1) {
        return;
      }
    }
  }

  NTD_CONSTEXPR20 void reverse() noexcept {
    link *prev = nullptr;
    link *c = head_.next_;
    if (c != nullptr) {
      tail_ = c;
    }
    while (c != nullptr) {
      link *n = c->next_;
      c->next_ = prev;
      prev = c;
      c = n;
    }
    head_.next_ = prev;
  }

  // The iterator to t, which must be on a list of this type.
  static NTD_CONSTEXPR20 iterator iterator_to(T &t) noexcept {
    return iterator(cast::to_link(t));
  }
  static NTD_CONSTEXPR20 const_iterator iterator_to(const T &t) noexcept {
    return const_iterator(cast::to_link(const_cast<T &>(t)));
  }

private:
  struct equal_to_value {
    const T &v;
    template<class U> constexpr bool operator()(const U &e) const {
      return e == v;
    }
  };

  // Takes o's elements; this list must be empty.
  NTD_CONSTEXPR20 void take(intrusive_forward_list &o) noexcept {
    if (o.empty()) {
      return;
    }
    head_.next_ = o.head_.next_;
    tail_ = o.tail_;
    o.head_.next_ = nullptr;
    o.tail_ = &o.head_;
  }

  template<class T2, class Tag2, class U>
  friend NTD_CONSTEXPR20 typename intrusive_forward_list<T2, Tag2>::size_type erase(intrusive_forward_list<T2, Tag2> &, const U &);

  // An element removed but not yet destroyed, which it is when this goes out of scope.
  struct deferred {
    T *t;
    NTD_CONSTEXPR20 ~deferred() {
      if (t != nullptr) {
        owner<T>::dispose(*t);
      }
    }
  };

  // Removes the elements pred accepts.  The one at `last`, which pred may compare with, leaves
  // the list in its turn but is destroyed only at the end, as libstdc++'s remove() does.
  template<class P> NTD_CONSTEXPR20 size_type remove_if_(P pred, const void *last) {
    deferred d{nullptr};
    size_type n = 0;
    link *p = &head_;
    while (link *c = p->next_) {
      T *e = cast::value(c);
      if (pred(*e)) {
        if (static_cast<const void *>(e) == last) {
          unlink_after(p);
          d.t = e;
        } else {
          erase_after(p);
        }
        ++n;
      } else {
        p = c;
      }
    }
    return n;
  }

  // Removes the element after p, returning the link after it.
  NTD_CONSTEXPR20 link *erase_after(link *p) noexcept {
    link *n = p->next_;
    link *next = unlink_after(p);
    owner<T>::dispose(*cast::value(n));
    return next;
  }

  NTD_CONSTEXPR20 link *link_after(link *p, T &t) noexcept {
    link *n = cast::to_link(t);
    NTD_ASSERT(n->next_ == n);
    link *next = p->next_;
    n->next_ = next;
    p->next_ = n;
    // p was last if nothing followed it; testing that needs no load of tail_.
    if (next == nullptr) {
      tail_ = n;
    }
    return n;
  }

  // Unlinks the element after p, returning the link now after p.  Returning the element instead
  // would make callers that ignore it keep p alive across the call.
  NTD_CONSTEXPR20 link *unlink_after(link *p) noexcept {
    link *n = p->next_;
    NTD_ASSERT(n != nullptr);
    link *next = n->next_;
    p->next_ = next;
    if (next == nullptr) {
      tail_ = p;
    }
    n->next_ = n;
    return next;
  }

  NTD_CONSTEXPR20 void clear_(std::false_type) noexcept {
    for (link *p = head_.next_; p != nullptr;) {
      link *n = p->next_;
      p->next_ = p;
      p = n;
    }
    head_.next_ = nullptr;
    tail_ = &head_;
  }
  // Each element leaves the list before it is destroyed.
  NTD_CONSTEXPR20 void clear_(std::true_type) noexcept {
    while (!empty()) {
      link *n = head_.next_;
      unlink_after(&head_);
      owner<T>::dispose(*cast::value(n));
    }
  }

  template<class It, class S> NTD_CONSTEXPR20 iterator insert_after_(const_iterator pos, It first, S last) {
    return insert_after_(pos, first, last, typename owner<T>::owning());
  }
  // Links the range into a local list first, so an iterator that throws leaves this list unchanged
  // and the local list unlinks what it holds.
  template<class It, class S> NTD_CONSTEXPR20 iterator insert_after_(const_iterator pos, It first, S last, std::false_type) {
    intrusive_forward_list t;
    for (; first != last; ++first) {
      t.push_back(*first);
    }
    if (t.empty()) {
      return iterator(pos.p_);
    }
    link *e = t.tail_;
    splice_after(pos, t);
    return iterator(e);
  }
  // Links each element as it is taken, since one taken from the range cannot be put back.
  template<class It, class S> NTD_CONSTEXPR20 iterator insert_after_(const_iterator pos, It first, S last, std::true_type) {
    link *p = pos.p_;
    for (; first != last; ++first) {
      p = link_after(p, owner<T>::adopt(*first));
    }
    return iterator(p);
  }

  link head_;
  link *tail_;
};

// A doubly linked list of elements deriving from a list hook for Tag, circular through a sentinel
// link held in the list.
template<class T, class Tag> class intrusive_list {
  using base = detail::list_hook_base<Tag>;
  using link = detail::list_link;
  using cast = detail::hook_cast<T, base>;
  template<class U> using owner = detail::owner<T, decltype((void)sizeof(U), detail::list_ownership<Tag>(static_cast<U *>(nullptr)))>;

public:
  using value_type = T;
  using reference = T &;
  using const_reference = const T &;
  using pointer = T *;
  using const_pointer = const T *;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using iterator = detail::list_iterator<T, base, false>;
  using const_iterator = detail::list_iterator<T, base, true>;
  using reverse_iterator = std::reverse_iterator<iterator>;
  using const_reverse_iterator = std::reverse_iterator<const_iterator>;

  constexpr intrusive_list() noexcept : end_(&end_, &end_), size_(0) {}
  template<class It> NTD_CONSTEXPR20 intrusive_list(It first, It last) : intrusive_list() {
    insert(cend(), first, last);
  }
  template<class R> NTD_CONSTEXPR20 intrusive_list(from_range_t, R &&r) : intrusive_list() {
    insert_range(cend(), r);
  }
  intrusive_list(const intrusive_list &) = delete;
  NTD_CONSTEXPR20 intrusive_list(intrusive_list &&o) noexcept : intrusive_list() {
    take(o);
  }
  NTD_CONSTEXPR20 ~intrusive_list() {
    clear();
  }

  intrusive_list &operator=(const intrusive_list &) = delete;
  // o must not belong to one of this list's elements.  A self-move leaves the list empty.
  NTD_CONSTEXPR20 intrusive_list &operator=(intrusive_list &&o) noexcept {
    clear();
    take(o);
    return *this;
  }
  template<class It> NTD_CONSTEXPR20 void assign(It first, It last) {
    clear();
    insert(cend(), first, last);
  }
  template<class R> NTD_CONSTEXPR20 void assign_range(R &&r) {
    clear();
    insert_range(cend(), r);
  }

  NTD_CONSTEXPR20 iterator begin() noexcept {
    return iterator(end_.next_);
  }
  NTD_CONSTEXPR20 const_iterator begin() const noexcept {
    return const_iterator(end_.next_);
  }
  NTD_CONSTEXPR20 iterator end() noexcept {
    return iterator(&end_);
  }
  NTD_CONSTEXPR20 const_iterator end() const noexcept {
    return const_iterator(const_cast<link *>(&end_));
  }
  NTD_CONSTEXPR20 reverse_iterator rbegin() noexcept {
    return reverse_iterator(end());
  }
  NTD_CONSTEXPR20 const_reverse_iterator rbegin() const noexcept {
    return const_reverse_iterator(end());
  }
  NTD_CONSTEXPR20 reverse_iterator rend() noexcept {
    return reverse_iterator(begin());
  }
  NTD_CONSTEXPR20 const_reverse_iterator rend() const noexcept {
    return const_reverse_iterator(begin());
  }
  NTD_CONSTEXPR20 const_iterator cbegin() const noexcept {
    return begin();
  }
  NTD_CONSTEXPR20 const_iterator cend() const noexcept {
    return end();
  }
  NTD_CONSTEXPR20 const_reverse_iterator crbegin() const noexcept {
    return rbegin();
  }
  NTD_CONSTEXPR20 const_reverse_iterator crend() const noexcept {
    return rend();
  }

  // Comparing links, not the count, lets a loop that tests empty() and takes front() load once.
  NTD_NODISCARD NTD_CONSTEXPR20 bool empty() const noexcept {
    return end_.next_ == &end_;
  }
  NTD_CONSTEXPR20 size_type size() const noexcept {
    return size_;
  }
  NTD_CONSTEXPR20 size_type max_size() const noexcept {
    return static_cast<size_type>(std::numeric_limits<difference_type>::max());
  }

  NTD_CONSTEXPR20 reference front() {
    NTD_ASSERT(!empty());
    return *cast::value(end_.next_);
  }
  NTD_CONSTEXPR20 const_reference front() const {
    NTD_ASSERT(!empty());
    return *cast::value(end_.next_);
  }
  NTD_CONSTEXPR20 reference back() {
    NTD_ASSERT(!empty());
    return *cast::value(end_.prev_);
  }
  NTD_CONSTEXPR20 const_reference back() const {
    NTD_ASSERT(!empty());
    return *cast::value(end_.prev_);
  }

  // Insertion takes the hook's link pointer, as in intrusive_forward_list.
  template<class U = T> NTD_CONSTEXPR20 void push_front(typename owner<U>::in t) {
    insert<U>(cbegin(), std::forward<typename owner<U>::in>(t));
  }
  template<class U = T> NTD_CONSTEXPR20 void push_back(typename owner<U>::in t) {
    insert<U>(cend(), std::forward<typename owner<U>::in>(t));
  }
  template<class R> NTD_CONSTEXPR20 void prepend_range(R &&r) {
    insert_range(cbegin(), r);
  }
  template<class R> NTD_CONSTEXPR20 void append_range(R &&r) {
    insert_range(cend(), r);
  }
  template<class U = T> NTD_CONSTEXPR20 typename owner<U>::out pop_front() {
    NTD_ASSERT(!empty());
    link *n = end_.next_;
    unlink(n);
    return owner<U>::release(*cast::value(n));
  }
  template<class U = T> NTD_CONSTEXPR20 typename owner<U>::out pop_back() {
    NTD_ASSERT(!empty());
    link *n = end_.prev_;
    unlink(n);
    return owner<U>::release(*cast::value(n));
  }

  template<class U = T> NTD_CONSTEXPR20 iterator insert(const_iterator pos, typename owner<U>::in t) {
    return iterator(link_before(pos.p_, owner<U>::adopt(std::forward<typename owner<U>::in>(t))));
  }
  template<class It> NTD_CONSTEXPR20 iterator insert(const_iterator pos, It first, It last) {
    return insert_(pos, first, last);
  }
  template<class R> NTD_CONSTEXPR20 iterator insert_range(const_iterator pos, R &&r) {
    return insert_(pos, detail::range_begin(r), detail::range_end(r));
  }

  NTD_CONSTEXPR20 iterator erase(const_iterator pos) {
    return iterator(erase(pos.p_));
  }
  NTD_CONSTEXPR20 iterator erase(const_iterator first, const_iterator last) {
    while (first != last) {
      first = erase(first);
    }
    return iterator(last.p_);
  }
  template<class U = T> NTD_CONSTEXPR20 typename owner<U>::out extract(const_iterator pos) {
    unlink(pos.p_);
    return owner<U>::release(*cast::value(pos.p_));
  }

  NTD_CONSTEXPR20 void swap(intrusive_list &o) noexcept {
    intrusive_list t(std::move(o));
    o.take(*this);
    take(t);
  }

  NTD_CONSTEXPR20 void clear() noexcept {
    clear_(typename owner<T>::owning());
  }

  NTD_CONSTEXPR20 void splice(const_iterator pos, intrusive_list &o) {
    NTD_ASSERT(&o != this);
    if (o.empty()) {
      return;
    }
    link *p = pos.p_;
    link *f = o.end_.next_;
    link *l = o.end_.prev_;
    f->prev_ = p->prev_;
    p->prev_->next_ = f;
    l->next_ = p;
    p->prev_ = l;
    size_ += o.size_;
    o.end_.next_ = &o.end_;
    o.end_.prev_ = &o.end_;
    o.size_ = 0;
  }
  NTD_CONSTEXPR20 void splice(const_iterator pos, intrusive_list &&o) {
    splice(pos, o);
  }
  NTD_CONSTEXPR20 void splice(const_iterator pos, intrusive_list &o, const_iterator i) {
    link *n = i.p_;
    if (pos.p_ == n || pos.p_ == n->next_) {
      return;
    }
    transfer(pos.p_, n, n->next_);
    --o.size_;
    ++size_;
  }
  NTD_CONSTEXPR20 void splice(const_iterator pos, intrusive_list &&o, const_iterator i) {
    splice(pos, o, i);
  }
  NTD_CONSTEXPR20 void splice(const_iterator pos, intrusive_list &o, const_iterator first, const_iterator last) {
    if (&o != this) {
      size_type n = static_cast<size_type>(std::distance(first, last));
      o.size_ -= n;
      size_ += n;
    }
    transfer(pos.p_, first.p_, last.p_);
  }
  NTD_CONSTEXPR20 void splice(const_iterator pos, intrusive_list &&o, const_iterator first, const_iterator last) {
    splice(pos, o, first, last);
  }

  NTD_CONSTEXPR20 size_type remove(const T &value) {
    return remove_if_(equal_to_value{value}, std::addressof(value));
  }
  template<class P> NTD_CONSTEXPR20 size_type remove_if(P pred) {
    return remove_if_(pred, nullptr);
  }

  NTD_CONSTEXPR20 size_type unique() {
    return unique(detail::equal_to());
  }
  // Compares each element with the first of its group.
  template<class P> NTD_CONSTEXPR20 size_type unique(P pred) {
    size_type n = 0;
    link *r = end_.next_;
    if (r == &end_) {
      return 0;
    }
    for (link *c = r->next_; c != &end_;) {
      link *next = c->next_;
      if (pred(*cast::value(r), *cast::value(c))) {
        erase(const_iterator(c));
        ++n;
      } else {
        r = c;
      }
      c = next;
    }
    return n;
  }

  NTD_CONSTEXPR20 void merge(intrusive_list &o) {
    merge(o, detail::less());
  }
  NTD_CONSTEXPR20 void merge(intrusive_list &&o) {
    merge(o, detail::less());
  }
  template<class C> NTD_CONSTEXPR20 void merge(intrusive_list &&o, C comp) {
    merge(o, comp);
  }
  // Moves each element of o in before the first element of this list greater than it.
  template<class C> NTD_CONSTEXPR20 void merge(intrusive_list &o, C comp) {
    if (&o == this) {
      return;
    }
    link *p = end_.next_;
    while (!o.empty()) {
      if (p == &end_) {
        splice(cend(), o);
        return;
      }
      if (comp(o.front(), *cast::value(p))) {
        splice(const_iterator(p), o, o.cbegin());
      } else {
        p = p->next_;
      }
    }
  }

  NTD_CONSTEXPR20 void sort() {
    sort(detail::less());
  }
  // Bottom-up merge sort, splicing one element at a time, so the list stays valid if comp throws.
  template<class C> NTD_CONSTEXPR20 void sort(C comp) {
    for (size_type width = 1;; width *= 2) {
      size_type merges = 0;
      link *before = &end_;
      while (before->next_ != &end_) {
        ++merges;
        link *a_last = before->next_;
        size_type ra = 1;
        while (ra < width && a_last->next_ != &end_) {
          a_last = a_last->next_;
          ++ra;
        }
        // The run after a_last merges into the run ending there, before p.
        link *p = before->next_;
        size_type rb = width;
        while (ra != 0 && rb != 0 && a_last->next_ != &end_) {
          link *b = a_last->next_;
          if (comp(*cast::value(b), *cast::value(p))) {
            transfer(p, b, b->next_);
            --rb;
          } else {
            p = p->next_;
            --ra;
          }
        }
        while (rb != 0 && a_last->next_ != &end_) {
          a_last = a_last->next_;
          --rb;
        }
        before = a_last;
      }
      if (merges <= 1) {
        return;
      }
    }
  }

  NTD_CONSTEXPR20 void reverse() noexcept {
    link *p = &end_;
    do {
      link *n = p->next_;
      p->next_ = p->prev_;
      p->prev_ = n;
      p = n;
    } while (p != &end_);
  }

  // The iterator to t, which must be on a list of this type.
  static NTD_CONSTEXPR20 iterator iterator_to(T &t) noexcept {
    return iterator(cast::to_link(t));
  }
  static NTD_CONSTEXPR20 const_iterator iterator_to(const T &t) noexcept {
    return const_iterator(cast::to_link(const_cast<T &>(t)));
  }

private:
  struct equal_to_value {
    const T &v;
    template<class U> constexpr bool operator()(const U &e) const {
      return e == v;
    }
  };

  template<class T2, class Tag2, class U> friend NTD_CONSTEXPR20 typename intrusive_list<T2, Tag2>::size_type erase(intrusive_list<T2, Tag2> &, const U &);

  // As intrusive_forward_list's.
  struct deferred {
    T *t;
    NTD_CONSTEXPR20 ~deferred() {
      if (t != nullptr) {
        owner<T>::dispose(*t);
      }
    }
  };

  // As intrusive_forward_list::remove_if_.
  template<class P> NTD_CONSTEXPR20 size_type remove_if_(P pred, const void *last) {
    deferred d{nullptr};
    size_type n = 0;
    for (link *c = end_.next_; c != &end_;) {
      T *e = cast::value(c);
      if (pred(*e)) {
        if (static_cast<const void *>(e) == last) {
          c = unlink(c);
          d.t = e;
        } else {
          c = erase(c);
        }
        ++n;
      } else {
        c = c->next_;
      }
    }
    return n;
  }

  // Removes n, returning the link after it.
  NTD_CONSTEXPR20 link *erase(link *n) noexcept {
    link *next = unlink(n);
    owner<T>::dispose(*cast::value(n));
    return next;
  }

  NTD_CONSTEXPR20 link *link_before(link *p, T &t) noexcept {
    link *n = cast::to_link(t);
    NTD_ASSERT(n->next_ == n);
    n->next_ = p;
    n->prev_ = p->prev_;
    p->prev_->next_ = n;
    p->prev_ = n;
    ++size_;
    return n;
  }

  // Unlinks n, returning the link after it; as intrusive_forward_list::unlink_after.
  NTD_CONSTEXPR20 link *unlink(link *n) noexcept {
    NTD_ASSERT(n != &end_);
    link *next = n->next_;
    n->prev_->next_ = next;
    next->prev_ = n->prev_;
    n->next_ = n;
    n->prev_ = n;
    --size_;
    return next;
  }

  NTD_CONSTEXPR20 void clear_(std::false_type) noexcept {
    for (link *p = end_.next_; p != &end_;) {
      link *n = p->next_;
      p->next_ = p;
      p->prev_ = p;
      p = n;
    }
    end_.next_ = &end_;
    end_.prev_ = &end_;
    size_ = 0;
  }
  // Each element leaves the list before it is destroyed.
  NTD_CONSTEXPR20 void clear_(std::true_type) noexcept {
    while (!empty()) {
      link *n = end_.next_;
      unlink(n);
      owner<T>::dispose(*cast::value(n));
    }
  }

  // Moves [f, l) before p, which is not in that range.
  static NTD_CONSTEXPR20 void transfer(link *p, link *f, link *l) noexcept {
    if (f == l || p == l) {
      return;
    }
    link *last = l->prev_;
    f->prev_->next_ = l;
    l->prev_ = f->prev_;
    last->next_ = p;
    f->prev_ = p->prev_;
    p->prev_->next_ = f;
    p->prev_ = last;
  }

  // Takes o's elements; this list must be empty.
  NTD_CONSTEXPR20 void take(intrusive_list &o) noexcept {
    if (o.empty()) {
      return;
    }
    end_.next_ = o.end_.next_;
    end_.prev_ = o.end_.prev_;
    end_.next_->prev_ = &end_;
    end_.prev_->next_ = &end_;
    size_ = o.size_;
    o.end_.next_ = &o.end_;
    o.end_.prev_ = &o.end_;
    o.size_ = 0;
  }

  // As intrusive_forward_list::insert_after_.
  template<class It, class S> NTD_CONSTEXPR20 iterator insert_(const_iterator pos, It first, S last) {
    return insert_(pos, first, last, typename owner<T>::owning());
  }
  template<class It, class S> NTD_CONSTEXPR20 iterator insert_(const_iterator pos, It first, S last, std::false_type) {
    intrusive_list t;
    for (; first != last; ++first) {
      t.push_back(*first);
    }
    iterator r = t.empty() ? iterator(pos.p_) : t.begin();
    splice(pos, t);
    return r;
  }
  template<class It, class S> NTD_CONSTEXPR20 iterator insert_(const_iterator pos, It first, S last, std::true_type) {
    link *f = pos.p_;
    for (; first != last; ++first) {
      link *n = link_before(pos.p_, owner<T>::adopt(*first));
      if (f == pos.p_) {
        f = n;
      }
    }
    return iterator(f);
  }

  link end_;
  size_type size_;
};

#if defined(__cpp_deduction_guides)
template<class It>
intrusive_forward_list(It, It) -> intrusive_forward_list<typename detail::range_element<typename std::iterator_traits<It>::value_type>::type>;
template<class It> intrusive_list(It, It) -> intrusive_list<typename detail::range_element<typename std::iterator_traits<It>::value_type>::type>;
template<class R>
intrusive_forward_list(from_range_t, R &&)
  -> intrusive_forward_list<typename detail::range_element<typename std::remove_reference<decltype(*std::begin(std::declval<R &>()))>::type>::type>;
template<class R>
intrusive_list(from_range_t, R &&)
  -> intrusive_list<typename detail::range_element<typename std::remove_reference<decltype(*std::begin(std::declval<R &>()))>::type>::type>;
#endif

template<class T, class Tag> NTD_CONSTEXPR20 bool operator==(const intrusive_forward_list<T, Tag> &a, const intrusive_forward_list<T, Tag> &b) {
  return detail::range_equal(a.begin(), a.end(), b.begin(), b.end());
}
#if __cplusplus >= 202002L
template<class T, class Tag>
constexpr detail::synth_three_way_result<T> operator<=>(const intrusive_forward_list<T, Tag> &a, const intrusive_forward_list<T, Tag> &b) {
  return detail::range_three_way<T>(a.begin(), a.end(), b.begin(), b.end());
}
#else
template<class T, class Tag> bool operator!=(const intrusive_forward_list<T, Tag> &a, const intrusive_forward_list<T, Tag> &b) {
  return !(a == b);
}
template<class T, class Tag> bool operator<(const intrusive_forward_list<T, Tag> &a, const intrusive_forward_list<T, Tag> &b) {
  return detail::range_less(a.begin(), a.end(), b.begin(), b.end());
}
template<class T, class Tag> bool operator>(const intrusive_forward_list<T, Tag> &a, const intrusive_forward_list<T, Tag> &b) {
  return b < a;
}
template<class T, class Tag> bool operator<=(const intrusive_forward_list<T, Tag> &a, const intrusive_forward_list<T, Tag> &b) {
  return !(b < a);
}
template<class T, class Tag> bool operator>=(const intrusive_forward_list<T, Tag> &a, const intrusive_forward_list<T, Tag> &b) {
  return !(a < b);
}
#endif

template<class T, class Tag> NTD_CONSTEXPR20 bool operator==(const intrusive_list<T, Tag> &a, const intrusive_list<T, Tag> &b) {
  return a.size() == b.size() && detail::range_equal(a.begin(), a.end(), b.begin(), b.end());
}
#if __cplusplus >= 202002L
template<class T, class Tag> constexpr detail::synth_three_way_result<T> operator<=>(const intrusive_list<T, Tag> &a, const intrusive_list<T, Tag> &b) {
  return detail::range_three_way<T>(a.begin(), a.end(), b.begin(), b.end());
}
#else
template<class T, class Tag> bool operator!=(const intrusive_list<T, Tag> &a, const intrusive_list<T, Tag> &b) {
  return !(a == b);
}
template<class T, class Tag> bool operator<(const intrusive_list<T, Tag> &a, const intrusive_list<T, Tag> &b) {
  return detail::range_less(a.begin(), a.end(), b.begin(), b.end());
}
template<class T, class Tag> bool operator>(const intrusive_list<T, Tag> &a, const intrusive_list<T, Tag> &b) {
  return b < a;
}
template<class T, class Tag> bool operator<=(const intrusive_list<T, Tag> &a, const intrusive_list<T, Tag> &b) {
  return !(b < a);
}
template<class T, class Tag> bool operator>=(const intrusive_list<T, Tag> &a, const intrusive_list<T, Tag> &b) {
  return !(a < b);
}
#endif

template<class T, class Tag> NTD_CONSTEXPR20 void swap(intrusive_forward_list<T, Tag> &a, intrusive_forward_list<T, Tag> &b) noexcept {
  a.swap(b);
}
template<class T, class Tag> NTD_CONSTEXPR20 void swap(intrusive_list<T, Tag> &a, intrusive_list<T, Tag> &b) noexcept {
  a.swap(b);
}

template<class T, class Tag, class U>
NTD_CONSTEXPR20 typename intrusive_forward_list<T, Tag>::size_type erase(intrusive_forward_list<T, Tag> &c, const U &value) {
  return c.remove_if_(
    [&](const T &e) {
      return e == value;
    },
    std::addressof(value)
  );
}
template<class T, class Tag, class P> NTD_CONSTEXPR20 typename intrusive_forward_list<T, Tag>::size_type erase_if(intrusive_forward_list<T, Tag> &c, P pred) {
  return c.remove_if(pred);
}
template<class T, class Tag, class U> NTD_CONSTEXPR20 typename intrusive_list<T, Tag>::size_type erase(intrusive_list<T, Tag> &c, const U &value) {
  return c.remove_if_(
    [&](const T &e) {
      return e == value;
    },
    std::addressof(value)
  );
}
template<class T, class Tag, class P> NTD_CONSTEXPR20 typename intrusive_list<T, Tag>::size_type erase_if(intrusive_list<T, Tag> &c, P pred) {
  return c.remove_if(pred);
}

}  // namespace NTD_ABI_NAMESPACE
}  // namespace ntd
