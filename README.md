# ntd - no throw std

`ntd` is a header-only C++ library of containers and utilities for handling out-of-memory cases without exceptions.

In this library, allocating operations report failure in their return type instead of throwing `std::bad_alloc`. Nothing else about exceptions changes: an exception thrown by an element type propagates as it would from the standard containers, and the containers stay exception safe. The library does not add `noexcept` beyond what the element types allow.

Where `std` has an equivalent, `ntd` containers and utilities follow the C++23 standard or proposed enhancements, and everything is built to work all the way down to C++11, bringing the power of modern standards to your existing environment today.

## Features

TODO

## Using it

- **Arduino**: install into your libraries folder and `#include <ntd.h>`.
- **PlatformIO**: add it to `lib_deps`.
- **ESP-IDF**: add it as a component (or through the component manager) and `REQUIRES ntd`.
- **CMake**: `add_subdirectory()` or `FetchContent` it, then link `ntd::ntd`.

## Examples

Here are some examples of `ntd` in action:

### Efficient and safe `shared_ptr` creation

`std::shared_ptr<>` is a powerful tool for resource management, but there's no way in `std` to create one without a throwing allocation: even if you create your object ahead of time, the allocation of the control block with the reference count can still throw.  `ntd::make_shared_nothrow<>` guarantees that the object and control block will be allocated together, without throwing an exception should allocation fail.

```cpp
#include <memory>
#include <ntd.h>

std::shared_ptr<int> unsafe_shared(int val) {
  int* vptr = new (std::nothrow) int (val);
  if (!vptr) return {}; // aww, couldn't allocate it
  return std::shared_ptr<int>(vptr);  // oops!  can still throw std::bad_alloc
}

std::shared_ptr<int> safe_shared(int val) noexcept {
  return ntd::make_shared_nothrow<int>(val);  // null if out of memory
}
```

### Job queue

With any `std` container, a failure to allocate an element will result in an exception.  An `ntd::intrusive_list` queue can fail only at allocation, prior to queueing.  Queueing, canceling and draining cannot fail because the queue links jobs through a hook already inside each element.

```cpp
#include <ntd.h>

struct job : ntd::list_hook<> {
  int id;
  explicit job(int i) : id(i) {}
};

ntd::intrusive_list<job> queue;  // constant initialized: safe to use from any constructor

job *submit(int id) {
  auto j = ntd::make_unique_nothrow<job>(id);
  if (!j) {
    return nullptr;  // out of memory: the caller decides what to do
  }
  queue.push_back(*j);  // links the job; allocates nothing
  return j.release();   // the queue now holds it
}

void cancel(job *j) {
  queue.erase_and_dispose(queue.iterator_to(*j), [](job *done) { delete done; });  // O(1)
}

void run_all() {
  queue.clear_and_dispose([](job *j) {
    run(*j);  // each job is off the queue before it runs
    delete j;
  });
}
```

The same code builds with or without exceptions, from C++11 on. See [docs/](docs/) for each part.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).
