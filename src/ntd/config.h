// SPDX-License-Identifier: MIT
// Copyright 2026 Will Miles

// Platform configuration.  Each NTD_ macro has a default; users override them for the whole
// build, never with a #define before an include.

#pragma once

// The versioned inline namespace.  It carries the version and nothing else.
#define NTD_ABI_NAMESPACE v0_1_0

// Which preconditions are checked, such as that an expected holds a value before it is
// dereferenced: 0 checks none; 1 traps at a failed check, without a message; 2 reports the check,
// file, line and function through the C library's assert handler.  Checks cost code at every use,
// so they follow this alone, not NDEBUG, and are off unless the build turns them on.
#ifndef NTD_CHECKS
#define NTD_CHECKS 0
#endif

// Checks a precondition, as NTD_CHECKS chooses.  It must expand to an expression of type void
// that is a constant expression when `cond` holds, because constexpr functions use it, and C++11
// ones with the comma operator.  assert() itself cannot be used, because newlib's declares a
// static variable.
#ifndef NTD_ASSERT
#if NTD_CHECKS == 0
#define NTD_ASSERT(cond) static_cast<void>(0)
#elif NTD_CHECKS == 1
#define NTD_ASSERT(cond) ((cond) ? static_cast<void>(0) : __builtin_trap())
#else
#include <cassert>
#include <cstdlib>

namespace ntd {
inline namespace NTD_ABI_NAMESPACE {
namespace detail {
[[noreturn]]
inline void assert_failed(const char *expr, const char *file, int line, const char *func) noexcept {
#if defined(__GLIBC__)
  __assert_fail(expr, file, static_cast<unsigned>(line), func);
#elif defined(__NEWLIB__)
  __assert_func(file, line, func, expr);
#else
  (void)expr, (void)file, (void)line, (void)func;
  std::abort();
#endif
}
}  // namespace detail
}  // namespace NTD_ABI_NAMESPACE
}  // namespace ntd

#define NTD_ASSERT(cond) ((cond) ? static_cast<void>(0) : ::ntd::detail::assert_failed(#cond, __FILE__, __LINE__, __func__))
#endif
#endif

// GCC and clang accept [[nodiscard]] in C++11 mode.
#ifndef NTD_NODISCARD
#if defined(__has_cpp_attribute)
#if __has_cpp_attribute(nodiscard)
#define NTD_NODISCARD [[nodiscard]]
#endif
#endif
#endif
#ifndef NTD_NODISCARD
#define NTD_NODISCARD
#endif

// constexpr where the language allows it: C++14 lifts C++11's single-return limit and its
// implicit const on member functions; C++20 adds std::construct_at, constexpr destructors and
// changing the active member of a union.
#if __cpp_constexpr >= 201304L
#define NTD_CONSTEXPR14 constexpr
#else
#define NTD_CONSTEXPR14
#endif

#if __cplusplus >= 202002L && __cpp_constexpr >= 201907L
#define NTD_CONSTEXPR20     constexpr
#define NTD_HAS_CONSTEXPR20 1
#else
#define NTD_CONSTEXPR20
#define NTD_HAS_CONSTEXPR20 0
#endif

// constexpr on a function holding a nothrow array new.  GCC 10 in C++20 crashes on it when the
// element is a class type; GCC 8 and 14 do not.
#if !defined(__clang__) && defined(__GNUC__) && __GNUC__ < 11 && __cplusplus > 201703L
#define NTD_CONSTEXPR_ARRAY_NEW
#else
#define NTD_CONSTEXPR_ARRAY_NEW constexpr
#endif
