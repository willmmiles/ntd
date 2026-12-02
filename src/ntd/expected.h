// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// ntd::expected follows C++23's std::expected; docs/expected.md lists the differences.

#pragma once

#include "config.h"

#include <initializer_list>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace ntd {
inline namespace NTD_ABI_NAMESPACE {

// The failures a standard container would throw for.
enum class errc : unsigned char {
  out_of_memory = 1,  // std::bad_alloc
  length_error,       // std::length_error
  out_of_range,       // std::out_of_range
};

#if __cplusplus >= 201703L
using std::in_place;
using std::in_place_t;
#else
struct in_place_t {
  explicit in_place_t() = default;
};
constexpr in_place_t in_place{};
#endif

struct unexpect_t {
  explicit unexpect_t() = default;
};
constexpr unexpect_t unexpect{};

template<class E> class unexpected;
template<class T, class E = errc> class expected;

namespace detail {

template<bool B> using enable_if_t = typename std::enable_if<B, int>::type;

template<class T> using remove_cvref_t = typename std::remove_cv<typename std::remove_reference<T>::type>::type;

template<class...> struct conjunction : std::true_type {};
template<class B, class... Bs> struct conjunction<B, Bs...> : std::conditional<B::value, conjunction<Bs...>, B>::type {};

template<class...> struct disjunction : std::false_type {};
template<class B, class... Bs> struct disjunction<B, Bs...> : std::conditional<B::value, B, disjunction<Bs...>>::type {};

template<class B> struct negation : std::integral_constant<bool, !B::value> {};

template<class...> struct make_void {
  using type = void;
};

// Whether a == b is valid and converts to bool implicitly.
template<class A, class B, class = void> struct equality_comparable : std::false_type {};
template<class A, class B>
struct equality_comparable<A, B, typename make_void<decltype(std::declval<const A &>() == std::declval<const B &>())>::type>
  : std::is_convertible<decltype(std::declval<const A &>() == std::declval<const B &>()), bool> {};

// Converts a comparison result to bool implicitly (LWG 4366).
constexpr bool to_bool(bool b) noexcept {
  return b;
}

template<class T> struct is_unexpected : std::false_type {};
template<class E> struct is_unexpected<unexpected<E>> : std::true_type {};

template<class T> struct is_expected : std::false_type {};
template<class T, class E> struct is_expected<expected<T, E>> : std::true_type {};

namespace swap_adl {
using std::swap;

template<class T> struct is_swappable {
  template<class U, class = decltype(swap(std::declval<U &>(), std::declval<U &>()))> static std::true_type test(int);
  template<class> static std::false_type test(...);
  static constexpr bool value = decltype(test<T>(0))::value;
};

template<class T, bool = is_swappable<T>::value>
struct is_nothrow_swappable : std::integral_constant<bool, noexcept(swap(std::declval<T &>(), std::declval<T &>()))> {};
template<class T> struct is_nothrow_swappable<T, false> : std::false_type {};
}  // namespace swap_adl

template<class T> struct is_swappable : std::integral_constant<bool, swap_adl::is_swappable<T>::value> {};
template<class T> struct is_nothrow_swappable : swap_adl::is_nothrow_swappable<T> {};

// std::addressof is constexpr only from C++17.
template<class T> constexpr T *addressof(T &obj) noexcept {
  return __builtin_addressof(obj);
}

template<class T, class... A> NTD_CONSTEXPR20 void construct_at(T &obj, A &&...a) {
#if NTD_HAS_CONSTEXPR20
  std::construct_at(detail::addressof(obj), std::forward<A>(a)...);
#else
  ::new (const_cast<void *>(static_cast<const volatile void *>(detail::addressof(obj)))) T(std::forward<A>(a)...);
#endif
}

template<class T> NTD_CONSTEXPR20 void destroy_at(T &obj) noexcept {
  obj.~T();
}

// Reconstructs `dst` from `src` unless dismissed: the rollback of a `try` that the library cannot use.
template<class T> struct restore_guard {
  T *dst;
  T *src;
  NTD_CONSTEXPR20 ~restore_guard() {
    if (dst) {
      detail::construct_at(*dst, std::move(*src));
    }
  }
};

// Stands in for the value of expected<void, E>, so that both share one implementation.
struct void_value {};

struct no_init_t {};

template<class T, class E, bool = std::is_trivially_destructible<T>::value && std::is_trivially_destructible<E>::value> struct expected_storage {
  union {
    T val_;
    E unex_;
  };
  bool has_val_;

  template<class... A> constexpr explicit expected_storage(in_place_t, A &&...a) : val_(std::forward<A>(a)...), has_val_(true) {}
  template<class... A> constexpr explicit expected_storage(unexpect_t, A &&...a) : unex_(std::forward<A>(a)...), has_val_(false) {}
  NTD_CONSTEXPR20 explicit expected_storage(no_init_t) noexcept {}

  NTD_CONSTEXPR14 void destroy() noexcept {}
};

template<class T, class E> struct expected_storage<T, E, false> {
  union {
    T val_;
    E unex_;
  };
  bool has_val_;

  template<class... A> constexpr explicit expected_storage(in_place_t, A &&...a) : val_(std::forward<A>(a)...), has_val_(true) {}
  template<class... A> constexpr explicit expected_storage(unexpect_t, A &&...a) : unex_(std::forward<A>(a)...), has_val_(false) {}
  NTD_CONSTEXPR20 explicit expected_storage(no_init_t) noexcept {}
  NTD_CONSTEXPR20 ~expected_storage() {
    destroy();
  }

  NTD_CONSTEXPR20 void destroy() noexcept {
    if (has_val_) {
      detail::destroy_at(val_);
    } else {
      detail::destroy_at(unex_);
    }
  }
};

template<class T, class E> struct expected_ops : expected_storage<T, E> {
  using expected_storage<T, E>::expected_storage;

  // Constructs from another expected's storage, keeping its value category.
  template<class S> NTD_CONSTEXPR20 void construct_from(S &&o) {
    if (o.has_val_) {
      detail::construct_at(this->val_, std::forward<S>(o).val_);
    } else {
      detail::construct_at(this->unex_, std::forward<S>(o).unex_);
    }
    this->has_val_ = o.has_val_;
  }

  template<class S> NTD_CONSTEXPR20 void assign_from(S &&o) {
    if (this->has_val_ && o.has_val_) {
      this->val_ = std::forward<S>(o).val_;
    } else if (this->has_val_) {
      reinit(this->unex_, this->val_, std::forward<S>(o).unex_);
    } else if (o.has_val_) {
      reinit(this->val_, this->unex_, std::forward<S>(o).val_);
    } else {
      this->unex_ = std::forward<S>(o).unex_;
    }
    this->has_val_ = o.has_val_;
  }

  // The standard's reinit-expected: replaces `oldv` with a `New` built from `a`, leaving `oldv`
  // in place if that throws.
  template<class New, class Old, class... A> static NTD_CONSTEXPR20 void reinit(New &newv, Old &oldv, A &&...a) {
    using strategy = std::integral_constant<int, std::is_nothrow_constructible<New, A...>::value ? 0 : std::is_nothrow_move_constructible<New>::value ? 1 : 2>;
    reinit_with(strategy{}, newv, oldv, std::forward<A>(a)...);
  }

  // Nothing to restore.
  template<class New, class... A> static NTD_CONSTEXPR20 void reinit(New &newv, void_value &, A &&...a) {
    detail::construct_at(newv, std::forward<A>(a)...);
  }

  template<class New, class Old, class... A> static NTD_CONSTEXPR20 void reinit_with(std::integral_constant<int, 0>, New &newv, Old &oldv, A &&...a) {
    detail::destroy_at(oldv);
    detail::construct_at(newv, std::forward<A>(a)...);
  }

  template<class New, class Old, class... A> static NTD_CONSTEXPR20 void reinit_with(std::integral_constant<int, 1>, New &newv, Old &oldv, A &&...a) {
    New tmp(std::forward<A>(a)...);
    detail::destroy_at(oldv);
    detail::construct_at(newv, std::move(tmp));
  }

  template<class New, class Old, class... A> static NTD_CONSTEXPR20 void reinit_with(std::integral_constant<int, 2>, New &newv, Old &oldv, A &&...a) {
    Old tmp(std::move(oldv));
    detail::destroy_at(oldv);
    restore_guard<Old> guard{&oldv, &tmp};
    detail::construct_at(newv, std::forward<A>(a)...);
    guard.dst = nullptr;
  }

  // Swaps when *this holds a value and o an error, leaving both unchanged if that throws.
  NTD_CONSTEXPR20 void swap_value_with_error(expected_ops &o, std::true_type /* nothrow move E */) {
    E tmp(std::move(o.unex_));
    detail::destroy_at(o.unex_);
    restore_guard<E> guard{&o.unex_, &tmp};
    detail::construct_at(o.val_, std::move(this->val_));
    guard.dst = nullptr;
    detail::destroy_at(this->val_);
    detail::construct_at(this->unex_, std::move(tmp));
    this->has_val_ = false;
    o.has_val_ = true;
  }
  NTD_CONSTEXPR20 void swap_value_with_error(expected_ops &o, std::false_type /* nothrow move E */) {
    T tmp(std::move(this->val_));
    detail::destroy_at(this->val_);
    restore_guard<T> guard{&this->val_, &tmp};
    detail::construct_at(this->unex_, std::move(o.unex_));
    guard.dst = nullptr;
    detail::destroy_at(o.unex_);
    detail::construct_at(o.val_, std::move(tmp));
    this->has_val_ = false;
    o.has_val_ = true;
  }

  NTD_CONSTEXPR20 void swap(expected_ops &o) {
    using std::swap;
    if (this->has_val_) {
      if (o.has_val_) {
        swap(this->val_, o.val_);
      } else {
        swap_value_with_error(o, std::is_nothrow_move_constructible<E>{});
      }
    } else if (o.has_val_) {
      o.swap(*this);
    } else {
      swap(this->unex_, o.unex_);
    }
  }
};

// Each special member is trivial, provided or deleted, following T and E.
enum class special {
  trivial,
  provided,
  deleted
};

constexpr special select(bool allowed, bool trivial) {
  return !allowed ? special::deleted : trivial ? special::trivial : special::provided;
}

template<class T, class E> using either_nothrow_move = disjunction<std::is_nothrow_move_constructible<T>, std::is_nothrow_move_constructible<E>>;

template<
  class T, class E,
  special = select(
    std::is_copy_constructible<T>::value && std::is_copy_constructible<E>::value,
    std::is_trivially_copy_constructible<T>::value &&std::is_trivially_copy_constructible<E>::value
  )>
struct expected_copy : expected_ops<T, E> {
  using expected_ops<T, E>::expected_ops;
};

template<class T, class E> struct expected_copy<T, E, special::provided> : expected_ops<T, E> {
  using expected_ops<T, E>::expected_ops;
  NTD_CONSTEXPR20 expected_copy(const expected_copy &o) noexcept(std::is_nothrow_copy_constructible<T>::value && std::is_nothrow_copy_constructible<E>::value)
    : expected_ops<T, E>(no_init_t{}) {
    this->construct_from(o);
  }
  expected_copy(expected_copy &&) = default;
  expected_copy &operator=(const expected_copy &) = default;
  expected_copy &operator=(expected_copy &&) = default;
};

template<class T, class E> struct expected_copy<T, E, special::deleted> : expected_ops<T, E> {
  using expected_ops<T, E>::expected_ops;
  expected_copy(const expected_copy &) = delete;
  expected_copy(expected_copy &&) = default;
  expected_copy &operator=(const expected_copy &) = default;
  expected_copy &operator=(expected_copy &&) = default;
};

template<
  class T, class E,
  special = select(
    std::is_move_constructible<T>::value && std::is_move_constructible<E>::value,
    std::is_trivially_move_constructible<T>::value &&std::is_trivially_move_constructible<E>::value
  )>
struct expected_move : expected_copy<T, E> {
  using expected_copy<T, E>::expected_copy;
};

template<class T, class E> struct expected_move<T, E, special::provided> : expected_copy<T, E> {
  using expected_copy<T, E>::expected_copy;
  expected_move(const expected_move &) = default;
  NTD_CONSTEXPR20 expected_move(expected_move &&o) noexcept(std::is_nothrow_move_constructible<T>::value && std::is_nothrow_move_constructible<E>::value)
    : expected_copy<T, E>(no_init_t{}) {
    this->construct_from(std::move(o));
  }
  expected_move &operator=(const expected_move &) = default;
  expected_move &operator=(expected_move &&) = default;
};

// No move constructor, so the copy constructor serves rvalues.
template<class T, class E> struct expected_move<T, E, special::deleted> : expected_copy<T, E> {
  using expected_copy<T, E>::expected_copy;
  expected_move(const expected_move &) = default;
  expected_move &operator=(const expected_move &) = default;
  expected_move &operator=(expected_move &&) = default;
};

template<
  class T, class E,
  special = select(
    std::is_copy_assignable<T>::value && std::is_copy_constructible<T>::value && std::is_copy_assignable<E>::value && std::is_copy_constructible<E>::value
      && either_nothrow_move<T, E>::value,
    std::is_trivially_copy_constructible<T>::value &&std::is_trivially_copy_assignable<T>::value &&std::is_trivially_destructible<T>::value
      &&std::is_trivially_copy_constructible<E>::value &&std::is_trivially_copy_assignable<E>::value &&std::is_trivially_destructible<E>::value
  )>
struct expected_copy_assign : expected_move<T, E> {
  using expected_move<T, E>::expected_move;
};

template<class T, class E> struct expected_copy_assign<T, E, special::provided> : expected_move<T, E> {
  using expected_move<T, E>::expected_move;
  expected_copy_assign(const expected_copy_assign &) = default;
  expected_copy_assign(expected_copy_assign &&) = default;
  NTD_CONSTEXPR20 expected_copy_assign &operator=(const expected_copy_assign &o) noexcept(
    std::is_nothrow_copy_constructible<T>::value && std::is_nothrow_copy_assignable<T>::value && std::is_nothrow_copy_constructible<E>::value
    && std::is_nothrow_copy_assignable<E>::value
  ) {
    this->assign_from(o);
    return *this;
  }
  expected_copy_assign &operator=(expected_copy_assign &&) = default;
};

template<class T, class E> struct expected_copy_assign<T, E, special::deleted> : expected_move<T, E> {
  using expected_move<T, E>::expected_move;
  expected_copy_assign(const expected_copy_assign &) = default;
  expected_copy_assign(expected_copy_assign &&) = default;
  expected_copy_assign &operator=(const expected_copy_assign &) = delete;
  expected_copy_assign &operator=(expected_copy_assign &&) = default;
};

template<
  class T, class E,
  special = select(
    std::is_move_assignable<T>::value && std::is_move_constructible<T>::value && std::is_move_assignable<E>::value && std::is_move_constructible<E>::value
      && either_nothrow_move<T, E>::value,
    std::is_trivially_move_constructible<T>::value &&std::is_trivially_move_assignable<T>::value &&std::is_trivially_destructible<T>::value
      &&std::is_trivially_move_constructible<E>::value &&std::is_trivially_move_assignable<E>::value &&std::is_trivially_destructible<E>::value
  )>
struct expected_move_assign : expected_copy_assign<T, E> {
  using expected_copy_assign<T, E>::expected_copy_assign;
};

template<class T, class E> struct expected_move_assign<T, E, special::provided> : expected_copy_assign<T, E> {
  using expected_copy_assign<T, E>::expected_copy_assign;
  expected_move_assign(const expected_move_assign &) = default;
  expected_move_assign(expected_move_assign &&) = default;
  expected_move_assign &operator=(const expected_move_assign &) = default;
  NTD_CONSTEXPR20 expected_move_assign &operator=(expected_move_assign &&o) noexcept(
    std::is_nothrow_move_assignable<T>::value && std::is_nothrow_move_constructible<T>::value && std::is_nothrow_move_assignable<E>::value
    && std::is_nothrow_move_constructible<E>::value
  ) {
    this->assign_from(std::move(o));
    return *this;
  }
};

// No move assignment, so the copy assignment serves rvalues.
template<class T, class E> struct expected_move_assign<T, E, special::deleted> : expected_copy_assign<T, E> {
  using expected_copy_assign<T, E>::expected_copy_assign;
  expected_move_assign(const expected_move_assign &) = default;
  expected_move_assign(expected_move_assign &&) = default;
  expected_move_assign &operator=(const expected_move_assign &) = default;
};

template<class T, class E> using expected_base = expected_move_assign<T, E>;

// Whether expected<T, E> can be built from an expected<U, G> whose members are reached as UF and GF.
template<class T, class E, class U, class G, class UF, class GF>
using can_convert = conjunction<
  std::is_constructible<T, UF>, std::is_constructible<E, GF>,
  disjunction<
    std::is_same<typename std::remove_cv<T>::type, bool>,
    negation<disjunction<
      std::is_constructible<T, expected<U, G> &>, std::is_constructible<T, expected<U, G>>, std::is_constructible<T, const expected<U, G> &>,
      std::is_constructible<T, const expected<U, G>>, std::is_convertible<expected<U, G> &, T>, std::is_convertible<expected<U, G>, T>,
      std::is_convertible<const expected<U, G> &, T>, std::is_convertible<const expected<U, G>, T>>>>,
  negation<disjunction<
    std::is_constructible<unexpected<E>, expected<U, G> &>, std::is_constructible<unexpected<E>, expected<U, G>>,
    std::is_constructible<unexpected<E>, const expected<U, G> &>, std::is_constructible<unexpected<E>, const expected<U, G>>>>>;

template<class E, class U, class G, class GF>
using can_convert_void = conjunction<
  std::is_void<U>, std::is_constructible<E, GF>,
  negation<disjunction<
    std::is_constructible<unexpected<E>, expected<U, G> &>, std::is_constructible<unexpected<E>, expected<U, G>>,
    std::is_constructible<unexpected<E>, const expected<U, G> &>, std::is_constructible<unexpected<E>, const expected<U, G>>>>>;

// Whether expected<T &, E> can refer to the object that U names: an lvalue whose address
// converts to T *, so binding never creates a temporary that would dangle.
template<class T, class U> using can_bind = conjunction<std::is_lvalue_reference<U>, std::is_convertible<typename std::remove_reference<U>::type *, T *>>;

}  // namespace detail

template<class E> class unexpected {
  static_assert(
    std::is_object<E>::value && !std::is_array<E>::value && !std::is_const<E>::value && !std::is_volatile<E>::value && !detail::is_unexpected<E>::value,
    "unexpected<E> needs a non-array, non-cv object type E that is not itself an unexpected"
  );

public:
  unexpected(const unexpected &) = default;
  unexpected(unexpected &&) = default;

  template<
    class Err = E, detail::enable_if_t<
                     !std::is_same<detail::remove_cvref_t<Err>, unexpected>::value && !std::is_same<detail::remove_cvref_t<Err>, in_place_t>::value
                     && std::is_constructible<E, Err>::value> = 0>
  constexpr explicit unexpected(Err &&e) noexcept(std::is_nothrow_constructible<E, Err>::value) : unex_(std::forward<Err>(e)) {}

  template<class... A, detail::enable_if_t<std::is_constructible<E, A...>::value> = 0>
  constexpr explicit unexpected(in_place_t, A &&...a) noexcept(std::is_nothrow_constructible<E, A...>::value) : unex_(std::forward<A>(a)...) {}

  template<class U, class... A, detail::enable_if_t<std::is_constructible<E, std::initializer_list<U> &, A...>::value> = 0>
  constexpr explicit unexpected(in_place_t, std::initializer_list<U> il, A &&...a) noexcept(
    std::is_nothrow_constructible<E, std::initializer_list<U> &, A...>::value
  )
    : unex_(il, std::forward<A>(a)...) {}

  unexpected &operator=(const unexpected &) = default;
  unexpected &operator=(unexpected &&) = default;

  constexpr const E &error() const & noexcept {
    return unex_;
  }
  NTD_CONSTEXPR14 E &error() & noexcept {
    return unex_;
  }
  constexpr const E &&error() const && noexcept {
    return std::move(unex_);
  }
  NTD_CONSTEXPR14 E &&error() && noexcept {
    return std::move(unex_);
  }

  NTD_CONSTEXPR20 void swap(unexpected &other) noexcept(detail::is_nothrow_swappable<E>::value) {
    static_assert(detail::is_swappable<E>::value, "unexpected<E>::swap needs a swappable E");
    using std::swap;
    swap(unex_, other.unex_);
  }

  template<class X = E, detail::enable_if_t<detail::is_swappable<X>::value> = 0>
  friend NTD_CONSTEXPR20 void swap(unexpected &x, unexpected &y) noexcept(noexcept(x.swap(y))) {
    x.swap(y);
  }

  template<class E2> friend constexpr bool operator==(const unexpected &x, const unexpected<E2> &y) {
    return x.error() == y.error();
  }
#if !defined(__cpp_impl_three_way_comparison)
  template<class E2> friend constexpr bool operator!=(const unexpected &x, const unexpected<E2> &y) {
    return !(x == y);
  }
#endif

private:
  // Lets expected move the error out in a C++11 constant expression, where error() && cannot be
  // constexpr.
  template<class, class> friend class expected;

  E unex_;
};

#if defined(__cpp_deduction_guides)
template<class E> unexpected(E) -> unexpected<E>;
#endif

// Deduces E, which C++11 cannot do from unexpected's constructor.
template<class E> constexpr unexpected<typename std::decay<E>::type> make_unexpected(E &&e) {
  return unexpected<typename std::decay<E>::type>(std::forward<E>(e));
}

template<class T, class E> class NTD_NODISCARD expected : private detail::expected_base<T, E> {
  static_assert(
    std::is_object<T>::value && !std::is_array<T>::value && !std::is_same<typename std::remove_cv<T>::type, in_place_t>::value
      && !std::is_same<typename std::remove_cv<T>::type, unexpect_t>::value && !detail::is_unexpected<typename std::remove_cv<T>::type>::value,
    "expected<T, E> needs a non-array object type T that is not a tag or an unexpected"
  );

  using base = detail::expected_base<T, E>;

  template<class, class> friend class expected;

  template<class U, class G> static constexpr const detail::expected_base<U, G> &storage(const expected<U, G> &x) noexcept {
    return x;
  }
  template<class U, class G> static constexpr detail::expected_base<U, G> &&storage(expected<U, G> &&x) noexcept {
    return std::move(x);
  }

  template<class U>
  using can_construct_from_value = detail::conjunction<
    detail::negation<std::is_same<detail::remove_cvref_t<U>, in_place_t>>, detail::negation<std::is_same<detail::remove_cvref_t<U>, expected>>,
    detail::negation<std::is_same<detail::remove_cvref_t<U>, unexpect_t>>, detail::negation<detail::is_unexpected<detail::remove_cvref_t<U>>>,
    std::is_constructible<T, U>,
    detail::disjunction<
      detail::negation<std::is_same<typename std::remove_cv<T>::type, bool>>, detail::negation<detail::is_expected<detail::remove_cvref_t<U>>>>>;

  template<class X>
  using can_swap = detail::conjunction<
    detail::is_swappable<X>, detail::is_swappable<E>, std::is_move_constructible<X>, std::is_move_constructible<E>, detail::either_nothrow_move<X, E>>;

  template<class T2, class E2>
  using comparable_expected = detail::conjunction<
    detail::negation<std::is_void<T2>>, detail::equality_comparable<T, typename std::remove_reference<T2>::type>, detail::equality_comparable<E, E2>>;

  template<class X, class T2>
  using comparable_value = detail::conjunction<
    std::is_same<X, T>, detail::negation<detail::is_expected<T2>>, detail::negation<detail::is_unexpected<T2>>, detail::equality_comparable<T, T2>>;

public:
  using value_type = T;
  using error_type = E;
  using unexpected_type = unexpected<E>;
  template<class U> using rebind = expected<U, error_type>;

  template<class U = T, detail::enable_if_t<std::is_default_constructible<U>::value> = 0>
  constexpr expected() noexcept(std::is_nothrow_default_constructible<T>::value) : base(in_place) {}

  expected(const expected &) = default;
  expected(expected &&) = default;

  template<
    class U, class G,
    detail::enable_if_t<
      detail::can_convert<T, E, U, G, const U &, const G &>::value && std::is_convertible<const U &, T>::value && std::is_convertible<const G &, E>::value> = 0>
  NTD_CONSTEXPR20 expected(const expected<U, G> &o) : base(detail::no_init_t{}) {
    this->construct_from(storage(o));
  }
  template<
    class U, class G,
    detail::enable_if_t<
      detail::can_convert<T, E, U, G, const U &, const G &>::value && !(std::is_convertible<const U &, T>::value && std::is_convertible<const G &, E>::value)> =
      0>
  NTD_CONSTEXPR20 explicit expected(const expected<U, G> &o) : base(detail::no_init_t{}) {
    this->construct_from(storage(o));
  }

  template<
    class U, class G,
    detail::enable_if_t<detail::can_convert<T, E, U, G, U, G>::value && std::is_convertible<U, T>::value && std::is_convertible<G, E>::value> = 0>
  NTD_CONSTEXPR20 expected(expected<U, G> &&o) : base(detail::no_init_t{}) {
    this->construct_from(storage(std::move(o)));
  }
  template<
    class U, class G,
    detail::enable_if_t<detail::can_convert<T, E, U, G, U, G>::value && !(std::is_convertible<U, T>::value && std::is_convertible<G, E>::value)> = 0>
  NTD_CONSTEXPR20 explicit expected(expected<U, G> &&o) : base(detail::no_init_t{}) {
    this->construct_from(storage(std::move(o)));
  }

  template<class U = typename std::remove_cv<T>::type, detail::enable_if_t<can_construct_from_value<U>::value && std::is_convertible<U, T>::value> = 0>
  constexpr expected(U &&v) : base(in_place, std::forward<U>(v)) {}
  template<class U = typename std::remove_cv<T>::type, detail::enable_if_t<can_construct_from_value<U>::value && !std::is_convertible<U, T>::value> = 0>
  constexpr explicit expected(U &&v) : base(in_place, std::forward<U>(v)) {}

  template<class G, detail::enable_if_t<std::is_constructible<E, const G &>::value && std::is_convertible<const G &, E>::value> = 0>
  constexpr expected(const unexpected<G> &e) : base(unexpect, e.unex_) {}
  template<class G, detail::enable_if_t<std::is_constructible<E, const G &>::value && !std::is_convertible<const G &, E>::value> = 0>
  constexpr explicit expected(const unexpected<G> &e) : base(unexpect, e.unex_) {}

  template<class G, detail::enable_if_t<std::is_constructible<E, G>::value && std::is_convertible<G, E>::value> = 0>
  constexpr expected(unexpected<G> &&e) : base(unexpect, std::move(e.unex_)) {}
  template<class G, detail::enable_if_t<std::is_constructible<E, G>::value && !std::is_convertible<G, E>::value> = 0>
  constexpr explicit expected(unexpected<G> &&e) : base(unexpect, std::move(e.unex_)) {}

  template<class... A, detail::enable_if_t<std::is_constructible<T, A...>::value> = 0>
  constexpr explicit expected(in_place_t, A &&...a) : base(in_place, std::forward<A>(a)...) {}
  template<class U, class... A, detail::enable_if_t<std::is_constructible<T, std::initializer_list<U> &, A...>::value> = 0>
  constexpr explicit expected(in_place_t, std::initializer_list<U> il, A &&...a) : base(in_place, il, std::forward<A>(a)...) {}

  template<class... A, detail::enable_if_t<std::is_constructible<E, A...>::value> = 0>
  constexpr explicit expected(unexpect_t, A &&...a) : base(unexpect, std::forward<A>(a)...) {}
  template<class U, class... A, detail::enable_if_t<std::is_constructible<E, std::initializer_list<U> &, A...>::value> = 0>
  constexpr explicit expected(unexpect_t, std::initializer_list<U> il, A &&...a) : base(unexpect, il, std::forward<A>(a)...) {}

  expected &operator=(const expected &) = default;
  expected &operator=(expected &&) = default;

  template<
    class U = typename std::remove_cv<T>::type,
    detail::enable_if_t<
      !std::is_same<expected, detail::remove_cvref_t<U>>::value && !detail::is_unexpected<detail::remove_cvref_t<U>>::value
      && std::is_constructible<T, U>::value && std::is_assignable<T &, U>::value
      && (std::is_nothrow_constructible<T, U>::value || detail::either_nothrow_move<T, E>::value)> = 0>
  NTD_CONSTEXPR14 expected &operator=(U &&v) {
    if (this->has_val_) {
      this->val_ = std::forward<U>(v);
    } else {
      this->reinit(this->val_, this->unex_, std::forward<U>(v));
      this->has_val_ = true;
    }
    return *this;
  }

  template<
    class G, detail::enable_if_t<
               std::is_constructible<E, const G &>::value && std::is_assignable<E &, const G &>::value
               && (std::is_nothrow_constructible<E, const G &>::value || detail::either_nothrow_move<T, E>::value)> = 0>
  NTD_CONSTEXPR14 expected &operator=(const unexpected<G> &e) {
    assign_unexpected(e.unex_);
    return *this;
  }

  template<
    class G, detail::enable_if_t<
               std::is_constructible<E, G>::value && std::is_assignable<E &, G>::value
               && (std::is_nothrow_constructible<E, G>::value || detail::either_nothrow_move<T, E>::value)> = 0>
  NTD_CONSTEXPR14 expected &operator=(unexpected<G> &&e) {
    assign_unexpected(std::move(e.unex_));
    return *this;
  }

  template<class... A, detail::enable_if_t<std::is_nothrow_constructible<T, A...>::value> = 0> NTD_CONSTEXPR20 T &emplace(A &&...a) noexcept {
    this->destroy();
    detail::construct_at(this->val_, std::forward<A>(a)...);
    this->has_val_ = true;
    return this->val_;
  }
  template<class U, class... A, detail::enable_if_t<std::is_nothrow_constructible<T, std::initializer_list<U> &, A...>::value> = 0>
  NTD_CONSTEXPR20 T &emplace(std::initializer_list<U> il, A &&...a) noexcept {
    this->destroy();
    detail::construct_at(this->val_, il, std::forward<A>(a)...);
    this->has_val_ = true;
    return this->val_;
  }

  template<class X = T, detail::enable_if_t<can_swap<X>::value> = 0>
  NTD_CONSTEXPR20 void swap(expected &rhs) noexcept(
    std::is_nothrow_move_constructible<T>::value && detail::is_nothrow_swappable<T>::value && std::is_nothrow_move_constructible<E>::value
    && detail::is_nothrow_swappable<E>::value
  ) {
    base::swap(rhs);
  }

  template<class X = T, detail::enable_if_t<can_swap<X>::value> = 0> friend NTD_CONSTEXPR20 void swap(expected &x, expected &y) noexcept(noexcept(x.swap(y))) {
    x.swap(y);
  }

  // C++11 constexpr functions are single return statements, so preconditions are checked with the
  // comma operator.
  constexpr const T *operator->() const noexcept {
    return NTD_ASSERT(this->has_val_), detail::addressof(this->val_);
  }
  NTD_CONSTEXPR14 T *operator->() noexcept {
    return NTD_ASSERT(this->has_val_), detail::addressof(this->val_);
  }
  constexpr const T &operator*() const & noexcept {
    return NTD_ASSERT(this->has_val_), this->val_;
  }
  NTD_CONSTEXPR14 T &operator*() & noexcept {
    return NTD_ASSERT(this->has_val_), this->val_;
  }
  constexpr const T &&operator*() const && noexcept {
    return NTD_ASSERT(this->has_val_), std::move(this->val_);
  }
  NTD_CONSTEXPR14 T &&operator*() && noexcept {
    return NTD_ASSERT(this->has_val_), std::move(this->val_);
  }

  constexpr explicit operator bool() const noexcept {
    return this->has_val_;
  }
  constexpr bool has_value() const noexcept {
    return this->has_val_;
  }

  constexpr const E &error() const & noexcept {
    return NTD_ASSERT(!this->has_val_), this->unex_;
  }
  NTD_CONSTEXPR14 E &error() & noexcept {
    return NTD_ASSERT(!this->has_val_), this->unex_;
  }
  constexpr const E &&error() const && noexcept {
    return NTD_ASSERT(!this->has_val_), std::move(this->unex_);
  }
  NTD_CONSTEXPR14 E &&error() && noexcept {
    return NTD_ASSERT(!this->has_val_), std::move(this->unex_);
  }

  template<class U = typename std::remove_cv<T>::type> constexpr T value_or(U &&v) const & {
    static_assert(std::is_copy_constructible<T>::value && std::is_convertible<U, T>::value, "value_or needs a copyable T and a U convertible to T");
    return this->has_val_ ? this->val_ : static_cast<T>(std::forward<U>(v));
  }
  template<class U = typename std::remove_cv<T>::type> NTD_CONSTEXPR14 T value_or(U &&v) && {
    static_assert(std::is_move_constructible<T>::value && std::is_convertible<U, T>::value, "value_or needs a movable T and a U convertible to T");
    return this->has_val_ ? std::move(this->val_) : static_cast<T>(std::forward<U>(v));
  }

  // Each operator takes part only when the comparisons it makes are valid (P3379).
  template<class T2, class E2, detail::enable_if_t<comparable_expected<T2, E2>::value> = 0>
  friend constexpr bool operator==(const expected &x, const expected<T2, E2> &y) {
    return x.has_value() != y.has_value() ? false : x.has_value() ? detail::to_bool(*x == *y) : detail::to_bool(x.error() == y.error());
  }

  // Takes expected<X, E> so that no conversion reaches it: one would let the constraint recurse
  // through argument-dependent lookup (https://llvm.org/PR160431).
  template<class T2, class X, detail::enable_if_t<comparable_value<X, T2>::value> = 0> friend constexpr bool operator==(const expected<X, E> &x, const T2 &v) {
    return x.has_value() ? detail::to_bool(*x == v) : false;
  }

  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator==(const expected &x, const unexpected<E2> &e) {
    return x.has_value() ? false : detail::to_bool(x.error() == e.error());
  }

#if !defined(__cpp_impl_three_way_comparison)
  template<class T2, class E2, detail::enable_if_t<comparable_expected<T2, E2>::value> = 0>
  friend constexpr bool operator!=(const expected &x, const expected<T2, E2> &y) {
    return !(x == y);
  }
  template<class T2, class X, detail::enable_if_t<comparable_value<X, T2>::value> = 0> friend constexpr bool operator==(const T2 &v, const expected<X, E> &x) {
    return x == v;
  }
  template<class T2, class X, detail::enable_if_t<comparable_value<X, T2>::value> = 0> friend constexpr bool operator!=(const expected<X, E> &x, const T2 &v) {
    return !(x == v);
  }
  template<class T2, class X, detail::enable_if_t<comparable_value<X, T2>::value> = 0> friend constexpr bool operator!=(const T2 &v, const expected<X, E> &x) {
    return !(x == v);
  }
  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator==(const unexpected<E2> &e, const expected &x) {
    return x == e;
  }
  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator!=(const expected &x, const unexpected<E2> &e) {
    return !(x == e);
  }
  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator!=(const unexpected<E2> &e, const expected &x) {
    return !(x == e);
  }
#endif

private:
  template<class G> NTD_CONSTEXPR14 void assign_unexpected(G &&g) {
    if (this->has_val_) {
      this->reinit(this->unex_, this->val_, std::forward<G>(g));
      this->has_val_ = false;
    } else {
      this->unex_ = std::forward<G>(g);
    }
  }
};

// Holds a pointer to the referenced object.  Like C++26's optional<T &>, assignment rebinds, and
// const applies to the expected, not to the object it refers to.
template<class T, class E> class NTD_NODISCARD expected<T &, E> : private detail::expected_base<T *, E> {
  using base = detail::expected_base<T *, E>;

  template<class, class> friend class expected;

  template<class U, class G> static constexpr const detail::expected_base<U *, G> &storage(const expected<U &, G> &x) noexcept {
    return x;
  }

  template<class X> using can_swap = detail::conjunction<detail::is_swappable<X>, std::is_move_constructible<X>>;

  template<class T2, class E2>
  using comparable_expected = detail::conjunction<
    detail::negation<std::is_void<T2>>, detail::equality_comparable<T, typename std::remove_reference<T2>::type>, detail::equality_comparable<E, E2>>;

  template<class X, class T2>
  using comparable_value = detail::conjunction<
    std::is_same<X, T>, detail::negation<detail::is_expected<T2>>, detail::negation<detail::is_unexpected<T2>>, detail::equality_comparable<T, T2>>;

public:
  using value_type = T;
  using error_type = E;
  using unexpected_type = unexpected<E>;
  template<class U> using rebind = expected<U, error_type>;

  // No default constructor: there is nothing to refer to.
  expected(const expected &) = default;
  expected(expected &&) = default;

  template<
    class U, class G,
    detail::enable_if_t<
      !std::is_same<U, T>::value && std::is_convertible<U *, T *>::value && std::is_constructible<E, const G &>::value
      && std::is_convertible<const G &, E>::value> = 0>
  NTD_CONSTEXPR20 expected(const expected<U &, G> &o) : base(detail::no_init_t{}) {
    this->construct_from(storage(o));
  }
  template<
    class U, class G,
    detail::enable_if_t<
      !std::is_same<U, T>::value && std::is_convertible<U *, T *>::value && std::is_constructible<E, const G &>::value
      && !std::is_convertible<const G &, E>::value> = 0>
  NTD_CONSTEXPR20 explicit expected(const expected<U &, G> &o) : base(detail::no_init_t{}) {
    this->construct_from(storage(o));
  }

  template<
    class U,
    detail::enable_if_t<
      detail::can_bind<T, U>::value && !detail::is_expected<detail::remove_cvref_t<U>>::value && !detail::is_unexpected<detail::remove_cvref_t<U>>::value> = 0>
  constexpr expected(U &&v) noexcept : base(in_place, detail::addressof(v)) {}

  template<class G, detail::enable_if_t<std::is_constructible<E, const G &>::value && std::is_convertible<const G &, E>::value> = 0>
  constexpr expected(const unexpected<G> &e) : base(unexpect, e.unex_) {}
  template<class G, detail::enable_if_t<std::is_constructible<E, const G &>::value && !std::is_convertible<const G &, E>::value> = 0>
  constexpr explicit expected(const unexpected<G> &e) : base(unexpect, e.unex_) {}

  template<class G, detail::enable_if_t<std::is_constructible<E, G>::value && std::is_convertible<G, E>::value> = 0>
  constexpr expected(unexpected<G> &&e) : base(unexpect, std::move(e.unex_)) {}
  template<class G, detail::enable_if_t<std::is_constructible<E, G>::value && !std::is_convertible<G, E>::value> = 0>
  constexpr explicit expected(unexpected<G> &&e) : base(unexpect, std::move(e.unex_)) {}

  template<class U, detail::enable_if_t<detail::can_bind<T, U &>::value> = 0>
  constexpr explicit expected(in_place_t, U &v) noexcept : base(in_place, detail::addressof(v)) {}

  template<class... A, detail::enable_if_t<std::is_constructible<E, A...>::value> = 0>
  constexpr explicit expected(unexpect_t, A &&...a) : base(unexpect, std::forward<A>(a)...) {}
  template<class U, class... A, detail::enable_if_t<std::is_constructible<E, std::initializer_list<U> &, A...>::value> = 0>
  constexpr explicit expected(unexpect_t, std::initializer_list<U> il, A &&...a) : base(unexpect, il, std::forward<A>(a)...) {}

  expected &operator=(const expected &) = default;
  expected &operator=(expected &&) = default;

  template<class G, detail::enable_if_t<std::is_constructible<E, const G &>::value && std::is_assignable<E &, const G &>::value> = 0>
  NTD_CONSTEXPR14 expected &operator=(const unexpected<G> &e) {
    assign_unexpected(e.unex_);
    return *this;
  }

  template<class G, detail::enable_if_t<std::is_constructible<E, G>::value && std::is_assignable<E &, G>::value> = 0>
  NTD_CONSTEXPR14 expected &operator=(unexpected<G> &&e) {
    assign_unexpected(std::move(e.unex_));
    return *this;
  }

  // Rebinds to v.
  template<class U, detail::enable_if_t<detail::can_bind<T, U &>::value> = 0> NTD_CONSTEXPR20 T &emplace(U &v) noexcept {
    this->destroy();
    detail::construct_at(this->val_, detail::addressof(v));
    this->has_val_ = true;
    return v;
  }

  template<class X = E, detail::enable_if_t<can_swap<X>::value> = 0>
  NTD_CONSTEXPR20 void swap(expected &rhs) noexcept(std::is_nothrow_move_constructible<E>::value && detail::is_nothrow_swappable<E>::value) {
    base::swap(rhs);
  }

  template<class X = E, detail::enable_if_t<can_swap<X>::value> = 0> friend NTD_CONSTEXPR20 void swap(expected &x, expected &y) noexcept(noexcept(x.swap(y))) {
    x.swap(y);
  }

  constexpr T *operator->() const noexcept {
    return NTD_ASSERT(this->has_val_), this->val_;
  }
  constexpr T &operator*() const noexcept {
    return NTD_ASSERT(this->has_val_), *this->val_;
  }

  constexpr explicit operator bool() const noexcept {
    return this->has_val_;
  }
  constexpr bool has_value() const noexcept {
    return this->has_val_;
  }

  constexpr const E &error() const & noexcept {
    return NTD_ASSERT(!this->has_val_), this->unex_;
  }
  NTD_CONSTEXPR14 E &error() & noexcept {
    return NTD_ASSERT(!this->has_val_), this->unex_;
  }
  constexpr const E &&error() const && noexcept {
    return NTD_ASSERT(!this->has_val_), std::move(this->unex_);
  }
  NTD_CONSTEXPR14 E &&error() && noexcept {
    return NTD_ASSERT(!this->has_val_), std::move(this->unex_);
  }

  template<class U = typename std::remove_cv<T>::type> constexpr typename std::remove_cv<T>::type value_or(U &&v) const {
    static_assert(
      std::is_copy_constructible<typename std::remove_cv<T>::type>::value && std::is_convertible<U, typename std::remove_cv<T>::type>::value,
      "value_or needs a copyable T and a U convertible to T"
    );
    return this->has_val_ ? *this->val_ : static_cast<typename std::remove_cv<T>::type>(std::forward<U>(v));
  }

  template<class T2, class E2, detail::enable_if_t<comparable_expected<T2, E2>::value> = 0>
  friend constexpr bool operator==(const expected &x, const expected<T2, E2> &y) {
    return x.has_value() != y.has_value() ? false : x.has_value() ? detail::to_bool(*x == *y) : detail::to_bool(x.error() == y.error());
  }

  template<class T2, class X, detail::enable_if_t<comparable_value<X, T2>::value> = 0>
  friend constexpr bool operator==(const expected<X &, E> &x, const T2 &v) {
    return x.has_value() ? detail::to_bool(*x == v) : false;
  }

  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator==(const expected &x, const unexpected<E2> &e) {
    return x.has_value() ? false : detail::to_bool(x.error() == e.error());
  }

#if !defined(__cpp_impl_three_way_comparison)
  template<class T2, class E2, detail::enable_if_t<comparable_expected<T2, E2>::value> = 0>
  friend constexpr bool operator!=(const expected &x, const expected<T2, E2> &y) {
    return !(x == y);
  }
  template<class T2, class X, detail::enable_if_t<comparable_value<X, T2>::value> = 0>
  friend constexpr bool operator==(const T2 &v, const expected<X &, E> &x) {
    return x == v;
  }
  template<class T2, class X, detail::enable_if_t<comparable_value<X, T2>::value> = 0>
  friend constexpr bool operator!=(const expected<X &, E> &x, const T2 &v) {
    return !(x == v);
  }
  template<class T2, class X, detail::enable_if_t<comparable_value<X, T2>::value> = 0>
  friend constexpr bool operator!=(const T2 &v, const expected<X &, E> &x) {
    return !(x == v);
  }
  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator==(const unexpected<E2> &e, const expected &x) {
    return x == e;
  }
  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator!=(const expected &x, const unexpected<E2> &e) {
    return !(x == e);
  }
  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator!=(const unexpected<E2> &e, const expected &x) {
    return !(x == e);
  }
#endif

private:
  template<class G> NTD_CONSTEXPR14 void assign_unexpected(G &&g) {
    if (this->has_val_) {
      this->reinit(this->unex_, this->val_, std::forward<G>(g));
      this->has_val_ = false;
    } else {
      this->unex_ = std::forward<G>(g);
    }
  }
};

template<class E> class NTD_NODISCARD expected<void, E> : private detail::expected_base<detail::void_value, E> {
  using base = detail::expected_base<detail::void_value, E>;

  template<class, class> friend class expected;

  template<class U, class G> static constexpr const detail::expected_base<detail::void_value, G> &storage(const expected<U, G> &x) noexcept {
    return x;
  }
  template<class U, class G> static constexpr detail::expected_base<detail::void_value, G> &&storage(expected<U, G> &&x) noexcept {
    return std::move(x);
  }

public:
  using value_type = void;
  using error_type = E;
  using unexpected_type = unexpected<E>;
  template<class U> using rebind = expected<U, error_type>;

  constexpr expected() noexcept : base(in_place) {}

  expected(const expected &) = default;
  expected(expected &&) = default;

  template<class U, class G, detail::enable_if_t<detail::can_convert_void<E, U, G, const G &>::value && std::is_convertible<const G &, E>::value> = 0>
  NTD_CONSTEXPR20 expected(const expected<U, G> &o) : base(detail::no_init_t{}) {
    this->construct_from(storage(o));
  }
  template<class U, class G, detail::enable_if_t<detail::can_convert_void<E, U, G, const G &>::value && !std::is_convertible<const G &, E>::value> = 0>
  NTD_CONSTEXPR20 explicit expected(const expected<U, G> &o) : base(detail::no_init_t{}) {
    this->construct_from(storage(o));
  }

  template<class U, class G, detail::enable_if_t<detail::can_convert_void<E, U, G, G>::value && std::is_convertible<G, E>::value> = 0>
  NTD_CONSTEXPR20 expected(expected<U, G> &&o) : base(detail::no_init_t{}) {
    this->construct_from(storage(std::move(o)));
  }
  template<class U, class G, detail::enable_if_t<detail::can_convert_void<E, U, G, G>::value && !std::is_convertible<G, E>::value> = 0>
  NTD_CONSTEXPR20 explicit expected(expected<U, G> &&o) : base(detail::no_init_t{}) {
    this->construct_from(storage(std::move(o)));
  }

  template<class G, detail::enable_if_t<std::is_constructible<E, const G &>::value && std::is_convertible<const G &, E>::value> = 0>
  constexpr expected(const unexpected<G> &e) : base(unexpect, e.unex_) {}
  template<class G, detail::enable_if_t<std::is_constructible<E, const G &>::value && !std::is_convertible<const G &, E>::value> = 0>
  constexpr explicit expected(const unexpected<G> &e) : base(unexpect, e.unex_) {}

  template<class G, detail::enable_if_t<std::is_constructible<E, G>::value && std::is_convertible<G, E>::value> = 0>
  constexpr expected(unexpected<G> &&e) : base(unexpect, std::move(e.unex_)) {}
  template<class G, detail::enable_if_t<std::is_constructible<E, G>::value && !std::is_convertible<G, E>::value> = 0>
  constexpr explicit expected(unexpected<G> &&e) : base(unexpect, std::move(e.unex_)) {}

  constexpr explicit expected(in_place_t) noexcept : base(in_place) {}

  template<class... A, detail::enable_if_t<std::is_constructible<E, A...>::value> = 0>
  constexpr explicit expected(unexpect_t, A &&...a) : base(unexpect, std::forward<A>(a)...) {}
  template<class U, class... A, detail::enable_if_t<std::is_constructible<E, std::initializer_list<U> &, A...>::value> = 0>
  constexpr explicit expected(unexpect_t, std::initializer_list<U> il, A &&...a) : base(unexpect, il, std::forward<A>(a)...) {}

  expected &operator=(const expected &) = default;
  expected &operator=(expected &&) = default;

  template<class G, detail::enable_if_t<std::is_constructible<E, const G &>::value && std::is_assignable<E &, const G &>::value> = 0>
  NTD_CONSTEXPR14 expected &operator=(const unexpected<G> &e) {
    assign_unexpected(e.unex_);
    return *this;
  }

  template<class G, detail::enable_if_t<std::is_constructible<E, G>::value && std::is_assignable<E &, G>::value> = 0>
  NTD_CONSTEXPR14 expected &operator=(unexpected<G> &&e) {
    assign_unexpected(std::move(e.unex_));
    return *this;
  }

  NTD_CONSTEXPR20 void emplace() noexcept {
    if (!this->has_val_) {
      detail::destroy_at(this->unex_);
      detail::construct_at(this->val_);
      this->has_val_ = true;
    }
  }

  template<class X = E, detail::enable_if_t<detail::is_swappable<X>::value && std::is_move_constructible<X>::value> = 0>
  NTD_CONSTEXPR20 void swap(expected &rhs) noexcept(std::is_nothrow_move_constructible<E>::value && detail::is_nothrow_swappable<E>::value) {
    if (this->has_val_) {
      if (!rhs.has_val_) {
        detail::construct_at(this->unex_, std::move(rhs.unex_));
        detail::destroy_at(rhs.unex_);
        detail::construct_at(rhs.val_);
        this->has_val_ = false;
        rhs.has_val_ = true;
      }
    } else if (rhs.has_val_) {
      rhs.swap(*this);
    } else {
      using std::swap;
      swap(this->unex_, rhs.unex_);
    }
  }

  template<class X = E, detail::enable_if_t<detail::is_swappable<X>::value && std::is_move_constructible<X>::value> = 0>
  friend NTD_CONSTEXPR20 void swap(expected &x, expected &y) noexcept(noexcept(x.swap(y))) {
    x.swap(y);
  }

  NTD_CONSTEXPR14 void operator*() const noexcept {
    NTD_ASSERT(this->has_val_);
  }

  constexpr explicit operator bool() const noexcept {
    return this->has_val_;
  }
  constexpr bool has_value() const noexcept {
    return this->has_val_;
  }

  constexpr const E &error() const & noexcept {
    return NTD_ASSERT(!this->has_val_), this->unex_;
  }
  NTD_CONSTEXPR14 E &error() & noexcept {
    return NTD_ASSERT(!this->has_val_), this->unex_;
  }
  constexpr const E &&error() const && noexcept {
    return NTD_ASSERT(!this->has_val_), std::move(this->unex_);
  }
  NTD_CONSTEXPR14 E &&error() && noexcept {
    return NTD_ASSERT(!this->has_val_), std::move(this->unex_);
  }

  template<class T2, class E2, detail::enable_if_t<std::is_void<T2>::value && detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator==(const expected &x, const expected<T2, E2> &y) {
    return x.has_value() != y.has_value() ? false : x.has_value() ? true : detail::to_bool(x.error() == y.error());
  }

  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator==(const expected &x, const unexpected<E2> &e) {
    return x.has_value() ? false : detail::to_bool(x.error() == e.error());
  }

#if !defined(__cpp_impl_three_way_comparison)
  template<class T2, class E2, detail::enable_if_t<std::is_void<T2>::value && detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator!=(const expected &x, const expected<T2, E2> &y) {
    return !(x == y);
  }
  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator==(const unexpected<E2> &e, const expected &x) {
    return x == e;
  }
  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator!=(const expected &x, const unexpected<E2> &e) {
    return !(x == e);
  }
  template<class E2, detail::enable_if_t<detail::equality_comparable<E, E2>::value> = 0>
  friend constexpr bool operator!=(const unexpected<E2> &e, const expected &x) {
    return !(x == e);
  }
#endif

private:
  template<class G> NTD_CONSTEXPR14 void assign_unexpected(G &&g) {
    if (this->has_val_) {
      detail::construct_at(this->unex_, std::forward<G>(g));
      this->has_val_ = false;
    } else {
      this->unex_ = std::forward<G>(g);
    }
  }
};

}  // namespace NTD_ABI_NAMESPACE
}  // namespace ntd
