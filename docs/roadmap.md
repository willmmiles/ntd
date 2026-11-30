# Roadmap

What ntd plans to provide, where each part comes from, and what it replaces. The survey of call sites was taken in November 2026, from AsyncTCP, ESPAsyncWebServer, ESPAsyncTCP and async-mqtt-client.

## Planned, in order

The order follows dependencies first, then how many call sites each part unblocks.

| # | Part | Source | Replaces |
| --- | --- | --- | --- |
| 1 | `expected`, `errc` | new; see [expected.md](expected.md) | — |
| 2 | `new_allocator`, `esp::caps_allocator` | new; see [allocators.md](allocators.md) | PSRAM preference in ESPAsyncWebServerWLED's `DynamicBuffer` |
| 3 | `make_shared_nothrow` | AsyncTCP, `src/AsyncTCP.cpp` | `std::make_shared` in ESPAsyncWebServer (9 sites) |
| 3 | `make_unique_nothrow`, for `T` and `T[]` | new | `unique_ptr<T[]>(new (std::nothrow) ...)` in ESPAsyncWebServer (7 sites) |
| 4 | `vector` | new | `std::vector` in ESPAsyncWebServer (14) and async-mqtt-client (12) |
| 5 | `list` | new | `std::list` in ESPAsyncWebServer (19) |
| 6 | `intrusive_fifo<T, &T::link>` | AsyncTCP's `ready_fifo` and `SimpleIntrusiveList` | both of those |
| 7 | `function` | WLED's `inplace_fn`, `stream-json` branch, commit e3b1285 | `std::function` in all four libraries |
| 8 | ring buffer FIFO | new | `std::deque` in `AsyncWebSocket` (2), `cbuf` in `AsyncResponseStream` |
| 9 | `MaybeOwned` | ESPAsyncWebServer, `asyncsrv::MaybeOwned` | the same |
| 10 | flat map | new, on `vector` | `std::unordered_map` for request attributes (1) |
| — | C++14/17 polyfills | ESPAsyncWebServer's `asyncsrv::detail::is_callable_with` | see below |

## Notes on each part

**`make_shared_nothrow`** builds the control block and object in one allocation, like `make_shared`, by preallocating the storage and handing it to `std::allocate_shared`. It names libstdc++'s internal control-block type and does not build with libc++. Support for libc++ is deferred. A variant that takes an ntd allocator would let shared buffers live in PSRAM.

**`vector` and `list`.** Some of ESPAsyncWebServer's `std::list` members, such as request headers and middlewares, would be cheaper as a `vector`. Moving them is ESPAsyncWebServer's decision, not ntd's.

**`intrusive_fifo`** takes the link member as a template parameter and does not own its elements. It keeps `ready_fifo`'s convention that an element's link points to itself while the element is on no list, which makes "is it listed?" O(1) without a flag. `SimpleIntrusiveList` owns its elements and deletes them on `clear()`; callers that need that keep their own cleanup. AsyncTCP's `pbuf_ring` is specific to lwIP and stays in AsyncTCP.

**`function`.** `inplace_fn` stores small, trivially copyable targets inline and needs no per-type manager code. Other targets go on the heap. Two changes are needed before it fits ntd's rules:

- The heap fallback uses a throwing `new` inside a converting constructor. Converting construction should accept only targets that fit inline; others go through an assignment that returns `expected`.
- Its `noexcept` specifiers come out.

ESPAsyncWebServer exposes `std::function` in its public callback types, so replacing it there is an API change.

**Ring buffer FIFO.** The WebSocket queues use `std::deque` only as a FIFO, which a ring buffer on one allocation covers.

**`MaybeOwned`** is a pointer that either owns or borrows its target, with ownership kept in the low bit. Its `noexcept` specifiers come out.

**Polyfills.** These are wanted in C++11 code:

- `make_unique` (C++14)
- `is_invocable` (C++17)
- `index_sequence` (C++14), if `function` or argument forwarding needs it

Each becomes `using std::...` where the language version provides it.

## Under consideration

- **A chain of byte buffers.** ESPAsyncWebServerWLED's `DynamicBufferList` spreads one large payload over several allocations when the heap is fragmented. `vector<uint8_t>` and `make_shared_nothrow` cover the rest of `DynamicBuffer` and `SharedBuffer`.

## Out of scope

- **Arduino `String`.** It does not throw; it fails by leaving itself invalid.
- **`std::regex`.** It cannot be made fallible.
- **The mutex shims** in ESPAsyncWebServer. They are not about memory.
