# `ntd::expected`

Fallible operations return `ntd::expected<T, E>`. It follows C++23's `std::expected`, with these differences:

- **No throwing accessors.** `value()` is absent, because `std::expected::value()` throws `bad_expected_access`. `operator*` and `operator->` check that a value is present with `NTD_ASSERT`, from `ntd/config.h`. `has_value()`, `operator bool`, `error()` and `value_or()` behave as in `std::expected`.
- **References are supported.** `expected<T &, E>` stores a pointer. `emplace_back` and similar operations return a reference to the new element this way. A null pointer alone cannot say which error occurred, so either the error is encoded as an invalid pointer value, keeping the result one word, or it is stored beside the pointer. Which is undecided.
- **`expected<void, E>` is the common case.** With a one-byte `E`, it is returned in a register and costs no more than a `bool`.
- **Results are `[[nodiscard]]`**, so an unchecked failure warns. `[[nodiscard]]` is C++17; GCC and clang accept it in C++11 mode with a pedantic warning, and `NTD_NODISCARD` wraps it. The Arduino IDE builds with `-w` by default, which silences the warning, so `[[nodiscard]]` helps but does not guarantee that errors are checked.
- **`E` defaults to `ntd::errc`**, the one error type the library itself uses. It names the failures a standard container would throw for: out of memory, length error and out of range. Other libraries can supply their own `E`.
- **No monadic operations** (`and_then`, `transform`) until a caller needs them.

## Triviality

`expected<T, E>` is trivially copyable and trivially destructible whenever `T` and `E` are. This is a requirement, checked with `static_assert`, not an optimization: the ABI returns a small trivially copyable object in registers, but returns one with a user-provided destructor through memory, followed by a destructor call.

The C++11 implementation therefore selects trivial or non-trivial base classes according to `T` and `E`, and manages a `union` of the two by hand, so it is long. A simpler implementation for later standards is acceptable alongside it, if the generated code justifies one.
