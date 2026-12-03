//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Ported from libc++'s test/std/utilities/smartptr/unique.ptr/unique.ptr.create to C++11 and
// ntd::make_unique_nothrow.  The compile.fail tests are static_asserts on HasMakeUnique.
// make_unique.sizezero is left out: libstdc++'s unique_ptr rejects zero-sized types.

#include <ntd.h>

#include "heap.h"

#include <cstddef>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include <unity.h>

using ntd::make_unique_for_overwrite_nothrow;
using ntd::make_unique_nothrow;

// From C++23, where std::make_unique's tests run in constant evaluation too, so do these, with
// compilers that allow new (std::nothrow) there.  CHECK fails to compile there, and fails the test
// at run time.
#if __cplusplus > 202002L && __GNUC__ >= 16
#define TEST_CONSTEXPR23  constexpr
#define CONSTEXPR_TEST(f) static_assert(f(), #f)
#else
#define TEST_CONSTEXPR23
#define CONSTEXPR_TEST(f)
#endif

namespace {

inline void check_failed(const char *expr, int line) {
  UNITY_TEST_FAIL(line, expr);
}

#define CHECK(cond) ((cond) ? static_cast<void>(0) : check_failed(#cond, __LINE__))

#define ASSERT_SAME_TYPE(...) static_assert(std::is_same<__VA_ARGS__>::value, #__VA_ARGS__)

template<class T, class... Args> struct HasMakeUniqueImpl {
  template<class U, class = decltype(make_unique_nothrow<U>(std::declval<Args>()...))> static std::true_type test(int);
  template<class> static std::false_type test(...);
  using type = decltype(test<T>(0));
};
template<class T, class... Args> struct HasMakeUnique : HasMakeUniqueImpl<T, Args...>::type {};

template<class T, class... Args> struct HasMakeUniqueForOverwriteImpl {
  template<class U, class = decltype(make_unique_for_overwrite_nothrow<U>(std::declval<Args>()...))> static std::true_type test(int);
  template<class> static std::false_type test(...);
  using type = decltype(test<T>(0));
};
template<class T, class... Args> struct HasMakeUniqueForOverwrite : HasMakeUniqueForOverwriteImpl<T, Args...>::type {};

// make_unique.array1.compile.fail: no bound.
static_assert(!HasMakeUnique<std::string[], const char *>::value, "");
// make_unique.array2.compile.fail
static_assert(!HasMakeUnique<int[], int, int, int, int>::value, "");
// make_unique.array3.compile.fail: deleted.
static_assert(!HasMakeUnique<int[5]>::value, "");
// make_unique.array4.compile.fail: deleted.
static_assert(!HasMakeUnique<int[5], int, int, int, int, int>::value, "");

// make_unique.single.pass

TEST_CONSTEXPR23 bool make_unique_single() {
  {
    std::unique_ptr<int> p1 = make_unique_nothrow<int>(1);
    CHECK(*p1 == 1);
    p1 = make_unique_nothrow<int>();
    CHECK(*p1 == 0);
  }

  {
    std::unique_ptr<std::string> p2 = make_unique_nothrow<std::string>("Meow!");
    CHECK(*p2 == "Meow!");
    p2 = make_unique_nothrow<std::string>();
    CHECK(*p2 == "");
    p2 = make_unique_nothrow<std::string>(6, 'z');
    CHECK(*p2 == "zzzzzz");
  }

  return true;
}

static void test_make_unique_single(void) {
  make_unique_single();
  CONSTEXPR_TEST(make_unique_single);
}

// make_unique.array.pass

class foo {
public:
  TEST_CONSTEXPR23 foo() : val_(3) {}
  TEST_CONSTEXPR23 int get() const {
    return val_;
  }

private:
  int val_;
};

TEST_CONSTEXPR23 bool make_unique_array() {
  {
    auto p1 = make_unique_nothrow<int[]>(5);
    for (int i = 0; i < 5; ++i) {
      CHECK(p1[i] == 0);
    }
  }

  {
    auto p2 = make_unique_nothrow<std::string[]>(5);
    for (int i = 0; i < 5; ++i) {
      CHECK(p2[i].size() == 0);
    }
  }

  {
    auto p3 = make_unique_nothrow<foo[]>(7);
    for (int i = 0; i < 7; ++i) {
      CHECK(p3[i].get() == 3);
    }
  }

  return true;
}

static void test_make_unique_array(void) {
  make_unique_array();
  CONSTEXPR_TEST(make_unique_array);
}

// make_unique_for_overwrite.pass

struct Foo {
  int i;
};

// template<class T>
//   constexpr unique_ptr<T> make_unique_for_overwrite();
static_assert(HasMakeUniqueForOverwrite<int>::value, "");
static_assert(HasMakeUniqueForOverwrite<Foo>::value, "");
static_assert(!HasMakeUniqueForOverwrite<int, int>::value, "");
static_assert(!HasMakeUniqueForOverwrite<Foo, Foo>::value, "");

// template<class T>
//   constexpr unique_ptr<T> make_unique_for_overwrite(size_t n);
static_assert(HasMakeUniqueForOverwrite<int[], std::size_t>::value, "");
static_assert(HasMakeUniqueForOverwrite<Foo[], std::size_t>::value, "");
static_assert(!HasMakeUniqueForOverwrite<int[]>::value, "");
static_assert(!HasMakeUniqueForOverwrite<Foo[]>::value, "");
static_assert(!HasMakeUniqueForOverwrite<int[], std::size_t, int>::value, "");
static_assert(!HasMakeUniqueForOverwrite<Foo[], std::size_t, int>::value, "");

// template<class T, class... Args>
//   unspecified make_unique_for_overwrite(Args&&...) = delete;
static_assert(!HasMakeUniqueForOverwrite<int[2]>::value, "");
static_assert(!HasMakeUniqueForOverwrite<int[2], std::size_t>::value, "");
static_assert(!HasMakeUniqueForOverwrite<int[2], int>::value, "");
static_assert(!HasMakeUniqueForOverwrite<int[2], int, int>::value, "");
static_assert(!HasMakeUniqueForOverwrite<Foo[2]>::value, "");
static_assert(!HasMakeUniqueForOverwrite<Foo[2], std::size_t>::value, "");
static_assert(!HasMakeUniqueForOverwrite<Foo[2], int>::value, "");
static_assert(!HasMakeUniqueForOverwrite<Foo[2], int, int>::value, "");

ASSERT_SAME_TYPE(decltype(make_unique_for_overwrite_nothrow<int>()), std::unique_ptr<int>);
ASSERT_SAME_TYPE(decltype(make_unique_for_overwrite_nothrow<int[]>(3)), std::unique_ptr<int[]>);

struct WithDefaultConstructor {
  int i;
  constexpr WithDefaultConstructor() : i(5) {}
};

TEST_CONSTEXPR23 bool make_unique_for_overwrite() {
  // single int
  {
    auto ptr = make_unique_for_overwrite_nothrow<int>();
    // memory is available for write, otherwise constexpr test would fail
    *ptr = 5;
  }

  // unbounded array int[]
  {
    auto ptrs = make_unique_for_overwrite_nothrow<int[]>(3);

    // memory is available for write, otherwise constexpr test would fail
    ptrs[0] = 3;
    ptrs[1] = 4;
    ptrs[2] = 5;
  }

  // single with default constructor
  {
    auto ptr = make_unique_for_overwrite_nothrow<WithDefaultConstructor>();
    CHECK(ptr->i == 5);
  }

  // unbounded array with default constructor
  {
    auto ptrs = make_unique_for_overwrite_nothrow<WithDefaultConstructor[]>(3);
    CHECK(ptrs[0].i == 5);
    CHECK(ptrs[1].i == 5);
    CHECK(ptrs[2].i == 5);
  }

  return true;
}

static void test_make_unique_for_overwrite(void) {
  make_unique_for_overwrite();
  CONSTEXPR_TEST(make_unique_for_overwrite);
}

// The standard specifically says to use `new (p) T`, which means that we should pick up any
// custom in-class operator new if there is one.  ntd allocates with new (std::nothrow), so the
// class provides that form.
struct WithCustomNew {
  static bool customNewCalled;
  static bool customNewArrCalled;

  static void *operator new(std::size_t n, const std::nothrow_t &tag) noexcept {
    customNewCalled = true;
    return ::operator new(n, tag);
  }

  static void *operator new[](std::size_t n, const std::nothrow_t &tag) noexcept {
    customNewArrCalled = true;
    return ::operator new[](n, tag);
  }
};
bool WithCustomNew::customNewCalled = false;
bool WithCustomNew::customNewArrCalled = false;

static void test_make_unique_for_overwrite_custom_new(void) {
  // single with custom operator new
  {
    auto ptr = make_unique_for_overwrite_nothrow<WithCustomNew>();
    ASSERT_SAME_TYPE(decltype(ptr), std::unique_ptr<WithCustomNew>);

    CHECK(WithCustomNew::customNewCalled);
  }

  // unbounded array with custom operator new
  {
    auto ptr = make_unique_for_overwrite_nothrow<WithCustomNew[]>(3);
    ASSERT_SAME_TYPE(decltype(ptr), std::unique_ptr<WithCustomNew[]>);

    CHECK(WithCustomNew::customNewArrCalled);
  }
}

// make_unique_for_overwrite.default_init.pass: the object is not value initialized.  heap.cpp
// fills each new block with heap::pattern.

static void test_make_unique_for_overwrite_default_init(void) {
  if (!HEAP_REPLACED) {
    TEST_IGNORE_MESSAGE("operator new is not replaceable");
  }
  {
    auto ptr = make_unique_for_overwrite_nothrow<int>();
    CHECK(*(reinterpret_cast<unsigned char *>(ptr.get())) == heap::pattern);
  }
  {
    auto ptr = make_unique_for_overwrite_nothrow<int[]>(3);
    CHECK(*(reinterpret_cast<unsigned char *>(&ptr[0])) == heap::pattern);
    CHECK(*(reinterpret_cast<unsigned char *>(&ptr[1])) == heap::pattern);
    CHECK(*(reinterpret_cast<unsigned char *>(&ptr[2])) == heap::pattern);
  }
}

}  // namespace

void run_make_unique_tests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_make_unique_single);
  RUN_TEST(test_make_unique_array);
  RUN_TEST(test_make_unique_for_overwrite);
  RUN_TEST(test_make_unique_for_overwrite_custom_new);
  RUN_TEST(test_make_unique_for_overwrite_default_init);
}
