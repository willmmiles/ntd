// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// ntd::intrusive_forward_list and ntd::intrusive_list follow C++23's std::forward_list and
// std::list, linking elements the caller owns; docs/lists.md lists the differences.

#pragma once

#include "config.h"

#include <cstddef>
#include <iterator>
#include <limits>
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
template<class T, class Tag = void> class intrusive_forward_list;
template<class T, class Tag = void> class intrusive_list;

namespace detail {

template<class T, class Hook, bool Const> class list_iterator;

// The links are private, because a hook puts their names into the element's scope.
class forward_link {
  forward_link *next_;

  template<class> friend class ntd::forward_list_hook;
  template<class, class> friend class ntd::intrusive_forward_list;
  template<class, class, bool> friend class list_iterator;

public:
  constexpr explicit forward_link(forward_link *next) noexcept : next_(next) {}
};

class list_link {
  list_link *next_;
  list_link *prev_;

  template<class> friend class ntd::list_hook;
  template<class, class> friend class ntd::intrusive_list;
  template<class, class, bool> friend class list_iterator;

public:
  constexpr list_link(list_link *next, list_link *prev) noexcept : next_(next), prev_(prev) {}
};

// Hook is the element's base class, so these are static_casts, and T may be incomplete until
// they are instantiated.
template<class T, class Hook> struct hook_cast {
  using link = typename Hook::link_type;
  static constexpr T *value(link *l) noexcept {
    static_assert(std::is_base_of<Hook, T>::value, "T must derive publicly from the list's hook");
    return static_cast<T *>(static_cast<Hook *>(l));
  }
  static constexpr link *to_link(T &t) noexcept {
    static_assert(std::is_base_of<Hook, T>::value, "T must derive publicly from the list's hook");
    return &static_cast<Hook &>(t);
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

struct no_dispose {
  template<class P> NTD_CONSTEXPR14 void operator()(P) const noexcept {}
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

// Base class for elements of intrusive_forward_list<T, Tag>.  It points to itself while unlinked.
// Copies and moves are unlinked, and assigning to a hook leaves its links alone.
template<class Tag> class forward_list_hook : public detail::forward_link {
public:
  using link_type = detail::forward_link;

  constexpr forward_list_hook() noexcept : forward_link(this) {}
  constexpr forward_list_hook(const forward_list_hook &) noexcept : forward_link(this) {}
  NTD_CONSTEXPR14 forward_list_hook &operator=(const forward_list_hook &) noexcept {
    return *this;
  }
  NTD_CONSTEXPR20 ~forward_list_hook() {
    NTD_ASSERT(!is_linked());
  }

  constexpr bool is_linked() const noexcept {
    return next_ != this;
  }
};

// Base class for elements of intrusive_list<T, Tag>; as forward_list_hook.
template<class Tag> class list_hook : public detail::list_link {
public:
  using link_type = detail::list_link;

  constexpr list_hook() noexcept : list_link(this, this) {}
  constexpr list_hook(const list_hook &) noexcept : list_link(this, this) {}
  NTD_CONSTEXPR14 list_hook &operator=(const list_hook &) noexcept {
    return *this;
  }
  NTD_CONSTEXPR20 ~list_hook() {
    NTD_ASSERT(!is_linked());
  }

  constexpr bool is_linked() const noexcept {
    return next_ != this;
  }
};

// A singly linked list of elements deriving from forward_list_hook<Tag>.  It holds the first
// link and the last element, which is the head link while the list is empty.
template<class T, class Tag> class intrusive_forward_list {
  using hook = forward_list_hook<Tag>;
  using link = detail::forward_link;
  using cast = detail::hook_cast<T, hook>;

public:
  using value_type = T;
  using reference = T &;
  using const_reference = const T &;
  using pointer = T *;
  using const_pointer = const T *;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using iterator = detail::list_iterator<T, hook, false>;
  using const_iterator = detail::list_iterator<T, hook, true>;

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
  NTD_CONSTEXPR20 intrusive_forward_list &operator=(intrusive_forward_list &&o) noexcept {
    if (this != &o) {
      clear();
      take(o);
    }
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

  NTD_CONSTEXPR20 void push_front(T &t) {
    insert_after(cbefore_begin(), t);
  }
  void push_front(T &&) = delete;
  NTD_CONSTEXPR20 void push_back(T &t) {
    insert_after(const_iterator(tail_), t);
  }
  void push_back(T &&) = delete;
  template<class R> NTD_CONSTEXPR20 void prepend_range(R &&r) {
    insert_range_after(cbefore_begin(), r);
  }
  template<class R> NTD_CONSTEXPR20 void append_range(R &&r) {
    insert_range_after(const_iterator(tail_), r);
  }
  NTD_CONSTEXPR20 void pop_front() {
    NTD_ASSERT(!empty());
    erase_after(cbefore_begin());
  }

  NTD_CONSTEXPR20 iterator insert_after(const_iterator pos, T &t) {
    link *p = pos.p_;
    link *n = cast::to_link(t);
    NTD_ASSERT(n->next_ == n);
    n->next_ = p->next_;
    p->next_ = n;
    if (tail_ == p) {
      tail_ = n;
    }
    return iterator(n);
  }
  iterator insert_after(const_iterator, T &&) = delete;
  template<class It> NTD_CONSTEXPR20 iterator insert_after(const_iterator pos, It first, It last) {
    return insert_after_(pos, first, last);
  }
  template<class R> NTD_CONSTEXPR20 iterator insert_range_after(const_iterator pos, R &&r) {
    return insert_after_(pos, detail::range_begin(r), detail::range_end(r));
  }

  NTD_CONSTEXPR20 iterator erase_after(const_iterator pos) {
    return erase_after_and_dispose(pos, detail::no_dispose());
  }
  NTD_CONSTEXPR20 iterator erase_after(const_iterator first, const_iterator last) {
    return erase_after_and_dispose(first, last, detail::no_dispose());
  }
  template<class D> NTD_CONSTEXPR20 iterator erase_after_and_dispose(const_iterator pos, D d) {
    link *p = pos.p_;
    link *n = p->next_;
    NTD_ASSERT(n != nullptr);
    p->next_ = n->next_;
    if (tail_ == n) {
      tail_ = p;
    }
    n->next_ = n;
    d(cast::value(n));
    return iterator(p->next_);
  }
  template<class D> NTD_CONSTEXPR20 iterator erase_after_and_dispose(const_iterator first, const_iterator last, D d) {
    while (first != last && first.p_->next_ != last.p_) {
      erase_after_and_dispose(first, d);
    }
    return iterator(last.p_);
  }

  NTD_CONSTEXPR20 void swap(intrusive_forward_list &o) noexcept {
    intrusive_forward_list t(std::move(o));
    o.take(*this);
    take(t);
  }

  NTD_CONSTEXPR20 void clear() noexcept {
    for (link *p = head_.next_; p != nullptr;) {
      link *n = p->next_;
      p->next_ = p;
      p = n;
    }
    head_.next_ = nullptr;
    tail_ = &head_;
  }
  template<class D> NTD_CONSTEXPR20 void clear_and_dispose(D d) {
    while (!empty()) {
      erase_after_and_dispose(cbefore_begin(), d);
    }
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
    return remove_and_dispose_if(equal_to_value{value}, detail::no_dispose());
  }
  template<class P> NTD_CONSTEXPR20 size_type remove_if(P pred) {
    return remove_and_dispose_if(pred, detail::no_dispose());
  }
  template<class P, class D> NTD_CONSTEXPR20 size_type remove_and_dispose_if(P pred, D d) {
    size_type n = 0;
    link *p = &head_;
    while (link *c = p->next_) {
      if (pred(*cast::value(c))) {
        erase_after_and_dispose(const_iterator(p), d);
        ++n;
      } else {
        p = c;
      }
    }
    return n;
  }

  NTD_CONSTEXPR20 size_type unique() {
    return unique_and_dispose(detail::equal_to(), detail::no_dispose());
  }
  template<class P> NTD_CONSTEXPR20 size_type unique(P pred) {
    return unique_and_dispose(pred, detail::no_dispose());
  }
  template<class D> NTD_CONSTEXPR20 size_type unique_and_dispose(D d) {
    return unique_and_dispose(detail::equal_to(), d);
  }
  // Compares each element with the first of its group.
  template<class P, class D> NTD_CONSTEXPR20 size_type unique_and_dispose(P pred, D d) {
    size_type n = 0;
    link *r = head_.next_;
    if (r == nullptr) {
      return 0;
    }
    while (link *c = r->next_) {
      if (pred(*cast::value(r), *cast::value(c))) {
        erase_after_and_dispose(const_iterator(r), d);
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

  // Links the range into a local list first, so an iterator that throws leaves this list unchanged
  // and the local list unlinks what it holds.
  template<class It, class S> NTD_CONSTEXPR20 iterator insert_after_(const_iterator pos, It first, S last) {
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

  link head_;
  link *tail_;
};

// A doubly linked list of elements deriving from list_hook<Tag>, circular through a sentinel
// link held in the list.
template<class T, class Tag> class intrusive_list {
  using hook = list_hook<Tag>;
  using link = detail::list_link;
  using cast = detail::hook_cast<T, hook>;

public:
  using value_type = T;
  using reference = T &;
  using const_reference = const T &;
  using pointer = T *;
  using const_pointer = const T *;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using iterator = detail::list_iterator<T, hook, false>;
  using const_iterator = detail::list_iterator<T, hook, true>;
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
  NTD_CONSTEXPR20 intrusive_list &operator=(intrusive_list &&o) noexcept {
    if (this != &o) {
      clear();
      take(o);
    }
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

  NTD_NODISCARD NTD_CONSTEXPR20 bool empty() const noexcept {
    return size_ == 0;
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

  NTD_CONSTEXPR20 void push_front(T &t) {
    insert(cbegin(), t);
  }
  void push_front(T &&) = delete;
  NTD_CONSTEXPR20 void push_back(T &t) {
    insert(cend(), t);
  }
  void push_back(T &&) = delete;
  template<class R> NTD_CONSTEXPR20 void prepend_range(R &&r) {
    insert_range(cbegin(), r);
  }
  template<class R> NTD_CONSTEXPR20 void append_range(R &&r) {
    insert_range(cend(), r);
  }
  NTD_CONSTEXPR20 void pop_front() {
    NTD_ASSERT(!empty());
    erase(cbegin());
  }
  NTD_CONSTEXPR20 void pop_back() {
    NTD_ASSERT(!empty());
    erase(const_iterator(end_.prev_));
  }

  NTD_CONSTEXPR20 iterator insert(const_iterator pos, T &t) {
    link *p = pos.p_;
    link *n = cast::to_link(t);
    NTD_ASSERT(n->next_ == n);
    n->next_ = p;
    n->prev_ = p->prev_;
    p->prev_->next_ = n;
    p->prev_ = n;
    ++size_;
    return iterator(n);
  }
  iterator insert(const_iterator, T &&) = delete;
  template<class It> NTD_CONSTEXPR20 iterator insert(const_iterator pos, It first, It last) {
    return insert_(pos, first, last);
  }
  template<class R> NTD_CONSTEXPR20 iterator insert_range(const_iterator pos, R &&r) {
    return insert_(pos, detail::range_begin(r), detail::range_end(r));
  }

  NTD_CONSTEXPR20 iterator erase(const_iterator pos) {
    return erase_and_dispose(pos, detail::no_dispose());
  }
  NTD_CONSTEXPR20 iterator erase(const_iterator first, const_iterator last) {
    return erase_and_dispose(first, last, detail::no_dispose());
  }
  template<class D> NTD_CONSTEXPR20 iterator erase_and_dispose(const_iterator pos, D d) {
    link *n = pos.p_;
    NTD_ASSERT(n != &end_);
    link *next = n->next_;
    unlink(n);
    n->next_ = n;
    n->prev_ = n;
    --size_;
    d(cast::value(n));
    return iterator(next);
  }
  template<class D> NTD_CONSTEXPR20 iterator erase_and_dispose(const_iterator first, const_iterator last, D d) {
    while (first != last) {
      first = erase_and_dispose(first, d);
    }
    return iterator(last.p_);
  }

  NTD_CONSTEXPR20 void swap(intrusive_list &o) noexcept {
    intrusive_list t(std::move(o));
    o.take(*this);
    take(t);
  }

  NTD_CONSTEXPR20 void clear() noexcept {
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
  template<class D> NTD_CONSTEXPR20 void clear_and_dispose(D d) {
    while (!empty()) {
      erase_and_dispose(cbegin(), d);
    }
  }

  NTD_CONSTEXPR20 void splice(const_iterator pos, intrusive_list &o) {
    NTD_ASSERT(&o != this);
    transfer(pos.p_, o.end_.next_, &o.end_);
    size_ += o.size_;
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
    return remove_and_dispose_if(equal_to_value{value}, detail::no_dispose());
  }
  template<class P> NTD_CONSTEXPR20 size_type remove_if(P pred) {
    return remove_and_dispose_if(pred, detail::no_dispose());
  }
  template<class P, class D> NTD_CONSTEXPR20 size_type remove_and_dispose_if(P pred, D d) {
    size_type n = 0;
    for (link *c = end_.next_; c != &end_;) {
      link *next = c->next_;
      if (pred(*cast::value(c))) {
        erase_and_dispose(const_iterator(c), d);
        ++n;
      }
      c = next;
    }
    return n;
  }

  NTD_CONSTEXPR20 size_type unique() {
    return unique_and_dispose(detail::equal_to(), detail::no_dispose());
  }
  template<class P> NTD_CONSTEXPR20 size_type unique(P pred) {
    return unique_and_dispose(pred, detail::no_dispose());
  }
  template<class D> NTD_CONSTEXPR20 size_type unique_and_dispose(D d) {
    return unique_and_dispose(detail::equal_to(), d);
  }
  // Compares each element with the first of its group.
  template<class P, class D> NTD_CONSTEXPR20 size_type unique_and_dispose(P pred, D d) {
    size_type n = 0;
    link *r = end_.next_;
    if (r == &end_) {
      return 0;
    }
    for (link *c = r->next_; c != &end_;) {
      link *next = c->next_;
      if (pred(*cast::value(r), *cast::value(c))) {
        erase_and_dispose(const_iterator(c), d);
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

  static NTD_CONSTEXPR20 void unlink(link *n) noexcept {
    n->prev_->next_ = n->next_;
    n->next_->prev_ = n->prev_;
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
    intrusive_list t;
    for (; first != last; ++first) {
      t.push_back(*first);
    }
    iterator r = t.empty() ? iterator(pos.p_) : t.begin();
    splice(pos, t);
    return r;
  }

  link end_;
  size_type size_;
};

#if __cpp_deduction_guides >= 201703L
template<class It> intrusive_forward_list(It, It) -> intrusive_forward_list<typename std::iterator_traits<It>::value_type>;
template<class It> intrusive_list(It, It) -> intrusive_list<typename std::iterator_traits<It>::value_type>;
template<class R>
intrusive_forward_list(from_range_t, R &&) -> intrusive_forward_list<typename std::remove_reference<decltype(*std::begin(std::declval<R &>()))>::type>;
template<class R> intrusive_list(from_range_t, R &&) -> intrusive_list<typename std::remove_reference<decltype(*std::begin(std::declval<R &>()))>::type>;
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
  return c.remove_if([&](const T &e) {
    return e == value;
  });
}
template<class T, class Tag, class P> NTD_CONSTEXPR20 typename intrusive_forward_list<T, Tag>::size_type erase_if(intrusive_forward_list<T, Tag> &c, P pred) {
  return c.remove_if(pred);
}
template<class T, class Tag, class U> NTD_CONSTEXPR20 typename intrusive_list<T, Tag>::size_type erase(intrusive_list<T, Tag> &c, const U &value) {
  return c.remove_if([&](const T &e) {
    return e == value;
  });
}
template<class T, class Tag, class P> NTD_CONSTEXPR20 typename intrusive_list<T, Tag>::size_type erase_if(intrusive_list<T, Tag> &c, P pred) {
  return c.remove_if(pred);
}

}  // namespace NTD_ABI_NAMESPACE
}  // namespace ntd
