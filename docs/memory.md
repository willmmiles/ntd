# Smart pointer factories

`ntd/memory.h` provides factories for standard smart pointers that report allocation failure with a null pointer.

## `make_shared_nothrow`

`ntd::make_shared_nothrow<T>(args...)` is `std::make_shared`, except that it returns a null `shared_ptr` when the allocation fails, without constructing `T`. Like `make_shared`, it allocates the control block and the object together, in one block of the same size.

- **It is not `noexcept`**, as `make_shared` is not. An exception from `T`'s constructor reaches the caller, and the block is freed.
- **Its result is `[[nodiscard]]`**, through `NTD_NODISCARD`.
- **Arrays are not supported.** C++20's `make_shared<T[]>` has no counterpart yet.

It allocates the block with `new (std::nothrow)` and hands it to `std::allocate_shared` through an allocator that returns it. The allocator stored in the control block is empty, so the block is no larger than `make_shared`'s.

The block is sized from libstdc++'s internal control block type, `std::_Sp_counted_ptr_inplace`, so `make_shared_nothrow` does not build with libc++. A `static_assert` fails if libstdc++ requests a different type than the one the block was sized for. For a cv-qualified `T`, libstdc++ 14 and earlier build the block for `T` as given, and 16 for `T` without its qualifiers. The two have the same layout, so both are accepted.

Support for libc++, and a variant that takes an ntd allocator, so that shared objects can live in PSRAM, are deferred.

## `make_unique_nothrow` and `make_unique_for_overwrite_nothrow`

`ntd::make_unique_nothrow` and `ntd::make_unique_for_overwrite_nothrow` are C++20's `std::make_unique` and `std::make_unique_for_overwrite`, for `T` and `T[]`, except that they return a null `unique_ptr` when the allocation fails, without constructing anything. As in std, the forms for `T[N]` are deleted, and the results are `[[nodiscard]]`.

- **They allocate with `new (std::nothrow)`.** A class-specific `operator new` is used, as std requires, so a class that defines one must define its nothrow form too, or these do not compile. A class whose allocator can report failure only by throwing cannot be used without exceptions.
- **An array count too large to allocate returns null.** `std::make_unique` throws `std::bad_array_new_length` there, and so does GCC's `new (std::nothrow) U[n]` for some `U`, so the array forms check `n` before allocating. The bound leaves room for the array cookie below `PTRDIFF_MAX`; no allocation near it can succeed.
- **They are `constexpr` in every standard**, though only from C++23, where `unique_ptr` is a literal type, can they run in constant evaluation, and only with compilers that allow `new (std::nothrow)` there: GCC 16 does, GCC 14 does not. The array forms are not `constexpr` with GCC 10 and earlier in C++20, where GCC 10 crashes on them; `NTD_CONSTEXPR_ARRAY_NEW`, from `ntd/config.h`, handles that.

## Tests

`test/test_memory/` replaces the global `operator new` and `operator delete` to count allocations and their sizes, to fill new blocks with a pattern, and to make allocations fail. The ESP8266 core defines `operator new` itself when built without exceptions, so the tests that need the replacement are ignored there.

`make_unique.cpp` is ported from libc++'s tests of `std::make_unique` and `std::make_unique_for_overwrite`, and keeps their Apache-2.0 WITH LLVM-exception license, whose text is in `test/test_memory/LICENSE.TXT`. Its compile-fail tests become `static_assert`s on detection traits. libc++'s `make_unique.sizezero` is left out, because libstdc++'s `unique_ptr` rejects zero-sized types. As in libc++, the tests also run in constant evaluation, in the `native-cxx23` environment.
