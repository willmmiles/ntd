# `ntd::expected`

Fallible operations return `ntd::expected<T, E>`. It follows C++23's `std::expected`, with these differences:

- **No throwing accessors.** `value()` is absent, because `std::expected::value()` throws `bad_expected_access`. `operator*` and `operator->` assert that a value is present. `has_value()`, `operator bool`, `error()` and `value_or()` behave as in `std::expected`.
- **References are supported.** `expected<T &, E>` stores a pointer, so it is one word. `emplace_back` and similar operations return a reference to the new element this way.
- **`expected<void, E>` is the common case.** With a one-byte `E`, it is returned in a register and costs no more than a `bool`.
- **Results are `[[nodiscard]]`**, so an unchecked failure warns. `[[nodiscard]]` is C++17; GCC and clang accept it in C++11 mode with a pedantic warning, and `NTD_NODISCARD` wraps it.
- **`E` defaults to `ntd::errc`**, the one error type the library itself uses. It names the failures a standard container would throw for: out of memory, length error and out of range. Other libraries can supply their own `E`.
- **No monadic operations** (`and_then`, `transform`) until a caller needs them.

The C++11 implementation manages a `union` of `T` and `E` by hand, so it is long. A simpler implementation for later standards is acceptable alongside it, if the generated code justifies one.
