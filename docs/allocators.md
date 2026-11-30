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

Containers detect it at compile time and use it only for element types where `ntd::is_trivially_relocatable<T>` holds, because it may move the block by copying bytes. The trait defaults to `std::is_trivially_copyable<T>`. ntd specializes it for types known to be safe to move by copying their bytes: `std::unique_ptr` with the default deleter, `std::shared_ptr` and `std::weak_ptr` in libstdc++, and Arduino's `String` when Arduino is available. Not every standard type qualifies: libstdc++'s `std::string` and `std::list` point into themselves. Each specialization has a test that checks the type survives being moved by copying its bytes. Users specialize the trait for their own types. `realloc` and `heap_caps_realloc` can often grow a block where it is, which saves both the copy and holding two blocks at once.

## Alignment

`NTD_HEAP_ALIGN`, from `ntd/config.h`, is the alignment the platform's heap actually provides. The general-purpose allocators below accept alignments up to it and reject larger ones at compile time. An element type that needs more, such as a DSP or DMA buffer, uses an allocator written for that purpose.

## `ntd::malloc_allocator`

The default. It allocates with `malloc` and provides `reallocate` through `realloc`.

## `ntd::new_allocator`

Allocates with `new (std::nothrow)`. It is opt in: containers use it only when it is named. It has no `reallocate`.

## `ntd::esp::caps_allocator<Caps...>`

Allocates from Espressif's capability-based heap, as an example and for real use, such as placing buffers in PSRAM. Each template argument is a capability mask; with more than one, they are tried in order, as `heap_caps_malloc_prefer` tries its arguments:

```cpp
using psram_first = ntd::esp::caps_allocator<MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT>;
```

Each mask includes `MALLOC_CAP_8BIT` unless the caller only ever accesses the memory in 32-bit words: on the original ESP32, some internal RAM faults on byte access.

The ESP-IDF heap allocates in 32-bit words, which is its `NTD_HEAP_ALIGN`, so this allocator calls `heap_caps_malloc` or `heap_caps_malloc_prefer` directly. It lives in `src/ntd/esp/`, which `ntd.h` does not include, because only ESP-IDF-based targets have `esp_heap_caps.h`.
