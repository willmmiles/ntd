# Allocators

ntd containers take an ntd allocator, not a standard one: the standard allocator contract requires allocation to throw on failure, and a null return is undefined behavior.

An ntd allocator is untyped, like `std::pmr::memory_resource`, so it needs no rebind machinery:

```cpp
struct some_allocator {
  void *allocate(size_t bytes, size_t align);  // nullptr on failure
  void deallocate(void *p, size_t bytes, size_t align);
};
```

A stateless allocator adds no bytes to the container that holds it.

An allocator may also provide `reallocate`:

```cpp
void *reallocate(void *p, size_t old_bytes, size_t new_bytes, size_t align);  // nullptr on failure, p untouched
```

Containers detect it at compile time and use it only for trivially copyable element types, because it may move the block by copying bytes. `realloc` and `heap_caps_realloc` can often grow a block where it is, which saves both the copy and holding two blocks at once.

## `ntd::new_allocator`

The default. It allocates with `new (std::nothrow)`. The aligned `operator new` is C++17, so it accepts alignments up to `alignof(std::max_align_t)` and rejects larger ones at compile time.

## `ntd::malloc_allocator`

Allocates with `malloc`, and provides `reallocate` through `realloc`. It is opt in: containers use it only when it is named.

## `ntd::esp::caps_allocator<Caps...>`

Allocates from Espressif's capability-based heap, as an example and for real use, such as placing buffers in PSRAM. Each template argument is a capability mask; with more than one, they are tried in order, as `heap_caps_malloc_prefer` tries its arguments:

```cpp
using psram_first = ntd::esp::caps_allocator<MALLOC_CAP_SPIRAM, MALLOC_CAP_INTERNAL>;
```

The ESP-IDF heap allocates in 32-bit words, which meets the strongest alignment its targets require, so this allocator can ignore `align` and call `heap_caps_malloc` or `heap_caps_malloc_prefer` directly. It lives in `src/ntd/esp/`, which `ntd.h` does not include, because only ESP-IDF-based targets have `esp_heap_caps.h`.
