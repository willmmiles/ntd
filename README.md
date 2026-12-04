# ntd

Header-only C++11 containers for handling out-of-memory without exceptions.

Allocating operations report failure instead of throwing `std::bad_alloc`. Nothing else about exceptions changes: an exception thrown by an element type propagates as it would from the standard containers, and the containers stay exception safe. The library does not add `noexcept` beyond what the element types allow.

## Example

A queue of jobs that never throws and never loses one. Allocating a job is the only step that can fail, and it says so; queueing, canceling and draining cannot fail, because the queue links jobs through a hook inside each one rather than allocating nodes.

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

## Using it

- **Arduino**: install into your libraries folder and `#include <ntd.h>`.
- **PlatformIO**: add it to `lib_deps`.
- **ESP-IDF**: add it as a component (or through the component manager) and `REQUIRES ntd`.
- **CMake**: `add_subdirectory()` or `FetchContent` it, then link `ntd::ntd`.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).
