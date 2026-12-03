// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// Smart pointer factories that report allocation failure with a null pointer; docs/memory.md.

#pragma once

#include "config.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace ntd {
inline namespace NTD_ABI_NAMESPACE {
namespace detail {

// std::make_shared cannot report allocation failure without exceptions.  make_shared_nothrow
// allocates the storage up front and hands it to std::allocate_shared, so the library still
// builds its own control block and object together, and failure is reported before anything is
// built.
//
// The storage is sized from libstdc++'s control block type, so it is exact; allocate() checks
// that this is the type the library actually requests.  The allocator stored in the block is
// empty, so the block is the same size as make_shared's.  The copy that allocates is built from a
// reference to the caller's request, which is how it finds the storage.
//
// T here is never cv-qualified.  For make_shared_nothrow<const T>, libstdc++ up to at least 14
// builds the block for const T, and 16 for T; the two have the same layout, so both are accepted.
template<class T> struct prealloc_tag;
template<class U, class T> struct prealloc_alloc;
template<class U, class T> using prealloc_rebind = typename std::conditional<std::is_same<U, T>::value, prealloc_tag<T>, prealloc_alloc<U, T>>::type;
#if defined(__GLIBCXX__)
template<class V, class T> using prealloc_block_of = std::_Sp_counted_ptr_inplace<V, prealloc_tag<T>, __gnu_cxx::__default_lock_policy>;
#else
#error "make_shared_nothrow supports only libstdc++"
#endif
template<class T> using prealloc_block = prealloc_block_of<T, T>;
template<class U, class T> struct is_prealloc_block : std::false_type {};
template<class V, class T> struct is_prealloc_block<prealloc_block_of<V, T>, T> : std::is_same<typename std::remove_cv<V>::type, T> {};

// Stored in the control block, in no bytes.  Rebinding promotes it to a prealloc_alloc.
template<class T> struct prealloc_tag {
  using value_type = T;
  template<class U> struct rebind {
    using other = prealloc_rebind<U, T>;
  };
  T *allocate(std::size_t);  // never called
  void deallocate(T *p, std::size_t) {
    delete[] reinterpret_cast<char *>(p);
  }
};

// Carries the storage; passed to allocate_shared as a prealloc_tag.
template<class T> struct prealloc_request : prealloc_tag<T> {
  char *buf;
};

// Allocates the control block from the storage.  origin is a prealloc_request when allocating.
template<class U, class T> struct prealloc_alloc {
  using value_type = U;
  template<class V> struct rebind {
    using other = prealloc_rebind<V, T>;
  };
  const prealloc_tag<T> *origin;
  prealloc_alloc(const prealloc_tag<T> &tag) : origin(&tag) {}
  U *allocate(std::size_t) {
    static_assert(is_prealloc_block<U, T>::value, "storage was sized for a different control block");
    return reinterpret_cast<U *>(static_cast<const prealloc_request<T> *>(origin)->buf);
  }
  void deallocate(U *p, std::size_t) {
    delete[] reinterpret_cast<char *>(p);
  }
};

// Selects the make_unique overload for T, U[] or U[N].
template<class T> struct unique_if {
  using single = std::unique_ptr<T>;
};
template<class T> struct unique_if<T[]> {
  using array = std::unique_ptr<T[]>;
};
template<class T, std::size_t N> struct unique_if<T[N]> {
  using bounded = void;
};

// Whether new U[n] can be attempted.  For a larger n, GCC throws std::bad_array_new_length even from
// new (std::nothrow), for some U.  The bound leaves room for the array cookie, and no allocation
// near it can succeed.
template<class U> constexpr bool array_new_fits(std::size_t n) {
  return n < (PTRDIFF_MAX - alignof(U) - sizeof(std::size_t)) / sizeof(U);
}

}  // namespace detail

// std::make_unique and std::make_unique_for_overwrite, returning a null unique_ptr if the
// allocation fails.  They allocate with new (std::nothrow), so a class-specific operator new must
// have a nothrow form.  constexpr in every standard; usable in constant evaluation from C++23,
// where the compiler allows new (std::nothrow) there.
template<class T, class... Args> NTD_NODISCARD constexpr typename detail::unique_if<T>::single make_unique_nothrow(Args &&...args) {
  return std::unique_ptr<T>(new (std::nothrow) T(std::forward<Args>(args)...));
}

template<class T> NTD_NODISCARD NTD_CONSTEXPR_ARRAY_NEW typename detail::unique_if<T>::array make_unique_nothrow(std::size_t n) {
  using U = typename std::remove_extent<T>::type;
  return detail::array_new_fits<U>(n) ? std::unique_ptr<T>(new (std::nothrow) U[n]()) : nullptr;
}

template<class T, class... Args> typename detail::unique_if<T>::bounded make_unique_nothrow(Args &&...) = delete;

template<class T> NTD_NODISCARD constexpr typename detail::unique_if<T>::single make_unique_for_overwrite_nothrow() {
  return std::unique_ptr<T>(new (std::nothrow) T);
}

template<class T> NTD_NODISCARD NTD_CONSTEXPR_ARRAY_NEW typename detail::unique_if<T>::array make_unique_for_overwrite_nothrow(std::size_t n) {
  using U = typename std::remove_extent<T>::type;
  return detail::array_new_fits<U>(n) ? std::unique_ptr<T>(new (std::nothrow) U[n]) : nullptr;
}

template<class T, class... Args> typename detail::unique_if<T>::bounded make_unique_for_overwrite_nothrow(Args &&...) = delete;

// std::make_shared, returning a null shared_ptr if the allocation fails.  Like make_shared, it
// makes one allocation for the control block and the object.
template<class T, class... Args> NTD_NODISCARD std::shared_ptr<T> make_shared_nothrow(Args &&...args) {
  static_assert(!std::is_array<T>::value, "arrays are not supported");
  using U = typename std::remove_cv<T>::type;
  static_assert(alignof(detail::prealloc_block<U>) <= alignof(std::max_align_t), "overaligned control block");
  detail::prealloc_request<U> request;
  request.buf = new (std::nothrow) char[sizeof(detail::prealloc_block<U>)];
  if (!request.buf) {
    return nullptr;
  }
  return std::allocate_shared<T>(static_cast<const detail::prealloc_tag<U> &>(request), std::forward<Args>(args)...);
}

}  // namespace NTD_ABI_NAMESPACE
}  // namespace ntd
