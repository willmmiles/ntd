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

## Tests

`test/test_memory/` replaces the global `operator new` and `operator delete` to count allocations and their sizes, and to make allocations fail. The ESP8266 core defines `operator new` itself when built without exceptions, so the tests that need the replacement are ignored there.
