# Roadmap

What ntd plans to provide, where each part comes from, and what it replaces. The survey of call sites was taken in November 2026, from AsyncTCP, ESPAsyncWebServer, ESPAsyncTCP and async-mqtt-client.

## Migrating

ntd offers several constructs where the standard library offers one. A library moving to ntd chooses each one deliberately rather than translating type for type; existing choices, such as `std::list` where a `vector` would do, are not always the best ones.

## Planned, in order

The order follows dependencies first, then how many call sites each part unblocks.

| # | Part | Source | Replaces |
| --- | --- | --- | --- |
| 1 | `ntd/config.h` | new | — |
| 2 | `expected`, `errc` | new; see [expected.md](expected.md) | — |
| 3 | `new_allocator`, `malloc_allocator`, `esp::caps_allocator` | new; see [allocators.md](allocators.md) | PSRAM preference in ESPAsyncWebServerWLED's `DynamicBuffer` |
| 4 | `make_shared_nothrow` | AsyncTCP, `src/AsyncTCP.cpp` | `std::make_shared` in ESPAsyncWebServer (9 sites) |
| 4 | `make_unique_nothrow`, for `T` and `T[]` | new | `unique_ptr<T[]>(new (std::nothrow) ...)` in ESPAsyncWebServer (7 sites) |
| 5 | `vector` | new | `std::vector` in ESPAsyncWebServer (14) and async-mqtt-client (12) |
| 6 | `intrusive_forward_list`, `intrusive_list` | AsyncTCP's `ready_fifo` and `SimpleIntrusiveList` | both of those |
| 7 | `forward_list`, `list` | new, on the intrusive lists | `std::list` in ESPAsyncWebServer (19) |
| 8 | `function` | WLED's `inplace_fn`, `stream-json` branch, commit e3b1285 | `std::function` in all four libraries |
| 9 | ring buffer FIFOs, fixed and dynamic | new | `std::deque` in `AsyncWebSocket` (2), `cbuf` in `AsyncResponseStream` |
| 10 | `MaybeOwned` | ESPAsyncWebServer, `asyncsrv::MaybeOwned` | the same |
| 11 | flat map | new, on `vector` | `std::unordered_map` for request attributes (1) |
| 12 | `small_vector<T, N>` | new | — |
| 13 | `temporary_buffer<T, N, Limit>` | new | `unique_ptr<T[]>(new (std::nothrow) T[n])` scratch buffers |
| — | C++14/17 polyfills | ESPAsyncWebServer's `asyncsrv::detail::is_callable_with` | see below |

## Notes on each part

**`ntd/config.h`** resolves all platform-specific configuration, such as the default for `max_stack_alloc`, into `NTD_` macros. Each has a default for each platform and can be overridden by defining the macro before including ntd.

**`make_shared_nothrow`** builds the control block and object in one allocation, like `make_shared`, by preallocating the storage and handing it to `std::allocate_shared`. It names libstdc++'s internal control-block type and does not build with libc++. Support for libc++ is deferred. A variant that takes an ntd allocator would let shared buffers live in PSRAM.

**`vector`.** Its growth strategy is one axis of the design. It is either a template parameter or a choice between separate implementations; this is undecided. The targets have little or no CPU cache, so poor locality costs little, while unused capacity costs RAM. Growth uses the allocator's `reallocate` where the element type allows it; see [allocators.md](allocators.md).

**Intrusive lists** take the link member as a template parameter and do not own their elements. They keep `ready_fifo`'s convention that an element's link points to itself while the element is on no list, which makes "is it listed?" O(1) without a flag. `SimpleIntrusiveList` owns its elements and deletes them on `clear()`; callers that need that keep their own cleanup. AsyncTCP's `pbuf_ring` is specific to lwIP and stays in AsyncTCP.

- `intrusive_forward_list` is singly linked and holds a tail pointer, for `push_back`. Its iterators are plain element pointers, so `erase` at an iterator is O(n). Making it O(1) would need iterators that point at the previous link, which adds an indirection to every access. It keeps no size counter; `size()` walks the chain.
- `intrusive_list` is doubly linked, for callers that erase out of order. It keeps a size counter.

The split follows `std::forward_list` and `std::list`.

**Owning lists** wrap each element in a node that carries the links, and hold the nodes in an intrusive list. `emplace_back` allocates the node, constructs the element under an RAII guard that frees the node if the element throws, and only then links it. Linking never fails, so a failure leaves the list unchanged. `forward_list` and `list` follow `intrusive_forward_list` and `intrusive_list`, counter included. ESPAsyncWebServer never iterates backwards, erases at an iterator in several places, and calls `size()` on the message queues for every send.

**Ring buffer FIFOs** come in two forms. The fixed form holds up to `N` elements inside the object and never allocates; pushing onto a full one fails with `errc::length_error`. The dynamic form grows through its allocator. With flat storage, growing a ring that has wrapped round moves elements to straighten it out, even when `reallocate` extends the block in place. Chained storage, as `std::deque` uses, avoids the moves at the cost of a link per chunk; which the dynamic form uses is undecided. Both forms know their size from their indices, so neither needs a separate counter.

**`small_vector<T, N>`** holds up to `N` elements inline, in the object itself, and moves them to the heap when it grows past that.

**`temporary_buffer<T, N, Limit>`** holds a size given at run time, up to `N`, and chooses its form at compile time. When `N` elements fit within `Limit` bytes, it reserves `N` elements inside the object, which is on the stack when the object is. Otherwise it allocates only the size asked for, as an `ntd::vector<T>`. Code using it is the same in both forms. `Limit` is typically `ntd::max_stack_alloc`, whose default is platform specific and set in `ntd/config.h`. A `temporary_buffer` is close to a `small_vector` that never grows, and the two may share an implementation.

## Under consideration

- **A caching allocator.** It keeps a bounded number of freed blocks for quick reuse, which suits containers that allocate many blocks of one size, such as list nodes.
- **A chain of byte buffers.** ESPAsyncWebServerWLED's `DynamicBufferList` spreads one large payload over several allocations when the heap is fragmented. `vector<uint8_t>` and `make_shared_nothrow` cover the rest of `DynamicBuffer` and `SharedBuffer`.

## Out of scope

- **Arduino `String`.** It does not throw; it fails by leaving itself invalid.
- **`std::regex`.** It cannot be made fallible.
- **The mutex shims** in ESPAsyncWebServer. They are not about memory.
