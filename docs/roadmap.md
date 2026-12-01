# Roadmap

What ntd plans to provide, where each part comes from, and what it replaces. The survey of call sites was taken in November 2026, from AsyncTCP, ESPAsyncWebServer, ESPAsyncTCP and async-mqtt-client.

## Migrating

ntd offers several constructs where the standard library offers one. A library moving to ntd chooses each one deliberately rather than translating type for type; existing choices, such as `std::list` where a `vector` would do, are not always the best ones.

Migration changes more than the declarations it touches:

- A class with an ntd container member loses its implicit copy constructor, because ntd containers that allocate are not copy constructible.
- A function that returns a container by value, such as `AsyncEventSource::getClients()`, has to report failure, so its signature changes.
- Containers in public APIs, such as ESPAsyncWebServer's `getClients()`, `getHeaders()` and its `std::function` callback types, are API changes for downstream code.
- `std::back_inserter` and the other insert iterators discard the result of `push_back`, so they lose allocation failures silently. Code that uses them moves to ntd's range operations, which return `expected`.

## Planned, in order

Proven code is extracted before new code is designed, so that AsyncTCP can adopt ntd early and the packaging and dependency path is exercised for real. `function` comes last, because replacing `std::function` is an API change for every consumer.

| # | Part | Source | Replaces |
| --- | --- | --- | --- |
| 1 | `ntd/config.h`, test harness, CI | new | — |
| 2 | `expected`, `errc` | new; see [expected.md](expected.md) | — |
| 3 | `make_shared_nothrow` | AsyncTCP, `src/AsyncTCP.cpp` | `std::make_shared` in ESPAsyncWebServer (9 sites) |
| 3 | `make_unique_nothrow`, for `T` and `T[]` | new | `unique_ptr<T[]>(new (std::nothrow) ...)` in ESPAsyncWebServer (7 sites) |
| 4 | `intrusive_forward_list`, `intrusive_list` | AsyncTCP's `ready_fifo` and `SimpleIntrusiveList` | both of those |
| 5 | `malloc_allocator`, `new_allocator`, `esp::caps_allocator` | new; see [allocators.md](allocators.md) | PSRAM preference in ESPAsyncWebServerWLED's `DynamicBuffer` |
| 6 | `vector` | new | `std::vector` in ESPAsyncWebServer (14) and async-mqtt-client (12); `DynamicBuffer` |
| 7 | `forward_list`, `list` | new, on the intrusive lists | `std::list` in ESPAsyncWebServer (19) |
| 8 | ring buffer FIFOs, fixed and dynamic | new | `std::deque` in `AsyncWebSocket` (2), `cbuf` in `AsyncResponseStream` |
| 9 | flat map | new, on `vector` | `std::unordered_map` for request attributes (1) |
| 10 | `small_vector<T, N>` | new | — |
| 11 | `temporary_buffer<T, N, Limit>` | new | `unique_ptr<T[]>(new (std::nothrow) T[n])` scratch buffers |
| 12 | `ntd::util`: `MaybeOwned`, polyfills | ESPAsyncWebServer's `asyncsrv::MaybeOwned` and `asyncsrv::detail::is_callable_with` | the same |
| 13 | `function` | WLED's `inplace_fn`, `stream-json` branch, commit e3b1285 | `std::function` in all four libraries |

## Notes on each part

**`ntd/config.h`** resolves all platform-specific configuration into `NTD_` macros, such as `NTD_HEAP_ALIGN`, `NTD_ASSERT` and the default for `max_stack_alloc`. Each has a default for each platform. Users override them for the whole build, as [CONTRIBUTING.md](../CONTRIBUTING.md) describes. ESP-IDF builds take them from a `Kconfig`.

`ntd/config.h` also detects Arduino. Integration with Arduino types, such as treating `String` as trivially relocatable and letting `vector` adopt a `String`'s buffer, is built only when Arduino is available, so ntd has no dependency on it.

**Test harness and CI.** The Unity suites under `pio test` are part of item 1; see [CONTRIBUTING.md](../CONTRIBUTING.md#testing). The host runs use libstdc++, because `make_shared_nothrow` does not build with libc++. CI also runs:

- the host suites, in all three host environments;
- a build of a CMake project that consumes `ntd::ntd`, to keep the CMake packaging working;
- compile-only builds with each supported toolchain, with and without exceptions: xtensa-lx106 GCC 10 (ESP8266), xtensa-esp32 GCC 8 (arduino-esp32 2.x), GCC 14 (arduino-esp32 3.x), RISC-V, and LibreTiny's ARM;
- a flash and RAM comparison against the standard types, using ESPAsyncWebServerBench. It also checks that the RAII rollback guards compile to nothing under `-fno-exceptions`.

**`make_shared_nothrow`** builds the control block and object in one allocation, like `make_shared`, by preallocating the storage and handing it to `std::allocate_shared`. It names libstdc++'s internal control-block type and does not build with libc++; a `static_assert` catches a change in that type at compile time. Support for libc++ is deferred. A variant that takes an ntd allocator would let shared buffers live in PSRAM. It returns a null `shared_ptr` on failure, and `make_unique_nothrow` a null `unique_ptr`.

**Intrusive lists** do not own their elements. They keep `ready_fifo`'s convention that an element's link points to itself while the element is on no list, which makes "is it listed?" O(1) without a flag. `SimpleIntrusiveList` owns its elements and deletes them on `clear()`; callers that need that keep their own cleanup. AsyncTCP's `pbuf_ring` is specific to lwIP and stays in AsyncTCP.

- `intrusive_forward_list` is singly linked and holds a tail pointer, for `push_back`. Its iterators are plain element pointers. `erase` at an iterator is O(n), and `erase_after` is O(1), from `before_begin()` as in `std::forward_list`. It keeps no size counter; `size()` walks the chain.
- `intrusive_list` is doubly linked, for callers that erase out of order. It keeps a size counter.

Two hazards shape the design:

- **Taking the link member as a template parameter**, `&T::next`, fails when `T` is only forward declared. A hook type, as in Boost.Intrusive, avoids that, with the hook found inside member function bodies.
- **Copying an element copies its link**, so a copy of a listed element claims to be listed. The hook's copy constructor and copy assignment reset it to unlinked, and its destructor asserts that it is unlinked.

A list's tail pointer can point into the list object itself, so the lists have hand-written moves that fix it up.

**`malloc_allocator`** is the default allocator, because it provides `reallocate`; whether that stays the default can be revisited.

**`vector`** grows as `std::vector` does. Other growth policies, and whether they are template parameters or separate types, are deferred to a later version. Growth uses the allocator's `reallocate` for element types that are trivially relocatable; see [allocators.md](allocators.md). Internal SRAM has no data cache, so poor locality costs little there, but PSRAM is reached through a cache.

To cover `DynamicBuffer`, `vector` can adopt a buffer allocated with `malloc`, such as an Arduino `String`'s, and release its buffer to the caller, without copying.

**Owning lists** wrap each element in a node that carries the links, and hold the nodes in an intrusive list. `emplace_back` allocates the node, constructs the element under an RAII guard that frees the node if the element throws, and only then links it. Linking never fails, so a failure leaves the list unchanged. `forward_list` and `list` follow `intrusive_forward_list` and `intrusive_list`, counter included. ESPAsyncWebServer never iterates backwards, and erases at an iterator in several places.

**Ring buffer FIFOs** come in two forms. The fixed form holds up to `N` elements inside the object and never allocates; pushing onto a full one fails with `errc::length_error`. The dynamic form grows through its allocator. With flat storage, growing a ring that has wrapped round moves elements to straighten it out, even when `reallocate` extends the block in place. Chained storage, as `std::deque` uses, avoids the moves at the cost of a link per chunk; which the dynamic form uses is undecided.

Both forms know their size from their indices, so neither needs a separate counter. Wrapping an index needs either a power-of-two capacity or a modulo, and the ESP8266 has no hardware divider, so a modulo there is a library call. Which the FIFOs use is undecided. Neither form is safe between an interrupt handler and a task.

ESPAsyncWebServer's message queues, which check `size()` on every send, are bounded FIFOs, and suit these better than a list.

**`small_vector<T, N>`** holds up to `N` elements inline, in the object itself, and moves them to the heap when it grows past that.

**`temporary_buffer<T, N, Limit>`** holds a size given at run time, up to `N`, and chooses its form at compile time. When `N` elements fit within `Limit` bytes, it reserves `N` elements inside the object, which is on the stack when the object is. Otherwise it allocates only the size asked for, as an `ntd::vector<T>`. Code using it is the same in both forms. A `temporary_buffer` is close to a `small_vector` that never grows, and the two may share an implementation.

- The caller chooses `Limit`, because only the caller knows how much stack its task can spare; stack use adds up across nested calls. `ntd::max_stack_alloc` is a default for the common case, set in `ntd/config.h`. Its value is not chosen yet.
- Elements are default-initialized in both forms, as in a local array, so a buffer of trivial `T` is not zeroed.

**`ntd::util`** holds utilities that do not allocate, isolated from the containers:

- `MaybeOwned`, a pointer that either owns or borrows its target, with ownership kept in the low bit.
- Polyfills for C++11 code: `make_unique` (C++14), `is_invocable` (C++17), and `index_sequence` (C++14) if `function` or argument forwarding needs it. Each becomes `using std::...` where the language version provides it.

**`function`.** WLED's `inplace_fn` was written to save flash, not to handle allocation failure. `std::function` instantiates a manager for every target type, and `inplace_fn` needs none for small, trivially copyable targets, which it stores inline. C++23's `std::move_only_function` would serve the same purpose, so `function` is close to a polyfill. Its design is undecided, including whether it is copyable and what happens to a target too large to store inline. Replacing `std::function` in a consumer's public callback types is an API change.

## Open questions

- **`expected<T &, E>`** encodes the error in the pointer or stores it beside the pointer; see [expected.md](expected.md).
- **Ring FIFO storage and index arithmetic**; see above.
- **The value of `max_stack_alloc`.**
- **The design of `function`.**

## Under consideration

- **A caching allocator.** It keeps a bounded number of freed blocks for quick reuse, which suits containers that allocate many blocks of one size, such as list nodes.
- **A chain of byte buffers.** ESPAsyncWebServerWLED's `DynamicBufferList` spreads one large payload over several allocations when the heap is fragmented.

## Out of scope

- **Arduino `String`.** It does not throw; it fails by leaving itself invalid.
- **`std::regex`.** It cannot be made fallible.
- **The mutex shims** in ESPAsyncWebServer. They are not about memory.
