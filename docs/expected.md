# `ntd::expected`

Fallible operations return `ntd::expected<T, E>`. It follows C++23's `std::expected`, with these differences:

- **No throwing accessors.** `value()` is absent, because `std::expected::value()` throws `bad_expected_access`. `operator*`, `operator->` and `error()` check their preconditions with `NTD_ASSERT`, from `ntd/config.h`, when `NTD_CHECKS` turns checks on. `has_value()`, `operator bool` and `value_or()` behave as in `std::expected`.
- **References are supported.** `expected<T &, E>` stores a pointer, so `emplace_back` and similar operations can return a reference to the new element. It follows C++26's `optional<T &>`: it binds only to an lvalue whose address converts to `T *`, so it never refers to a temporary; assignment rebinds, as does `emplace`; `const` applies to the `expected`, not to the object it refers to; and `value_type` is `T`. It has no default constructor. The pointer and the error share storage beside a flag, so `expected<T &, errc>` is two words. Encoding the error as an invalid pointer value would make it one word, but converting between pointers and integers is never a constant expression, so that encoding would give up `constexpr`.
- **`expected<void, E>` is the common case.** With a one-byte `E`, it is returned in a register and costs no more than a `bool`.
- **Results are `[[nodiscard]]`**, so an unchecked failure warns. `[[nodiscard]]` is C++17; GCC 8 and later accept it in C++11 mode, even with `-Wpedantic`, and `NTD_NODISCARD` wraps it. The Arduino IDE builds with `-w` by default, which silences the warning, so `[[nodiscard]]` helps but does not guarantee that errors are checked.
- **`E` defaults to `ntd::errc`**, the one error type the library itself uses. It names the failures a standard container would throw for: `out_of_memory`, `length_error` and `out_of_range`. Other libraries can supply their own `E`.
- **No monadic operations** (`and_then`, `transform`) until a caller needs them.
- **`make_unexpected(e)`** returns an `unexpected` of the decayed type of `e`, because C++11 cannot deduce `E` from `unexpected`'s constructor.
- **Comparisons follow C++26.** Each `operator==` takes part in overload resolution only when the comparisons it makes are valid (P3379R0), and their results convert to `bool` implicitly (LWG 4366).
- **`ntd::in_place` is `std::in_place`** from C++17. Before C++17, ntd defines its own.

## `constexpr`

Each standard gets as much `constexpr` as it allows:

- **C++11**: the constructors, except converting from another `expected`, and the observers of a `const` object. Constant evaluation needs `T` and `E` to be literal types, as always.
- **C++14**: also the observers of non-`const` objects, and assignments that keep the alternative, a value or an error, that the object already holds.
- **C++20**: everything else, through `std::construct_at`: converting constructors, assignments that switch alternatives, `emplace` and `swap`.

`NTD_CONSTEXPR14` and `NTD_CONSTEXPR20`, from `ntd/config.h`, mark the later tiers. `NTD_ASSERT` must therefore be a constant expression when its condition holds; its default is one.

## Triviality

`expected<T, E>` is trivially copyable and trivially destructible whenever `T` and `E` are. This is a requirement, checked with `static_assert`, not an optimization: the ABI returns a small trivially copyable object in registers, but returns one with a user-provided destructor through memory, followed by a destructor call.

The C++11 implementation therefore selects trivial or non-trivial base classes according to `T` and `E`, and manages a `union` of the two by hand, so it is long. A simpler implementation for later standards is acceptable alongside it, if the generated code justifies one.

## Tests

Most of the suite in `test/test_expected/` is ported from libc++'s tests of `std::expected`. Those files keep their Apache-2.0 WITH LLVM-exception license, whose text is in `test/test_expected/LICENSE.TXT`; it does not reach users of the library. The port leaves out what ntd leaves out: `value()`, `bad_expected_access`, the monadic operations, C++26's `error_or()` and `has_error()`, and checks of libc++'s own layout. As in libc++, the tests also run in constant evaluation, in the `native-cxx20` and `native-cxx23` environments. `ntd_expected.cpp` tests the differences listed above, including the C++11 and C++14 `constexpr` tiers and `expected<T &, E>`.
