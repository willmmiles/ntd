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

### Ready list

An `ntd::intrusive_list` links objects that already exist, through a hook inside each one, so no operation on it can fail.  Here a fixed pool owns the connections, and a ready list schedules the ones with work to do.

```cpp
#include <ntd.h>

struct connection : ntd::list_hook<> {
  int fd = -1;
};

connection pool[8];
ntd::intrusive_list<connection> ready;  // declared after the pool, so destroyed before it

void on_data(connection &c) {
  if (!c.is_linked()) {
    ready.push_back(c);  // queued once, however often it is signaled
  }
}

void drop(connection &c) {
  if (c.is_linked()) {
    ready.erase(ready.iterator_to(c));  // O(1)
  }
  c.fd = -1;
}

void service_all() {
  while (!ready.empty()) {
    connection &c = ready.pop_front();  // off the list first, so servicing may queue it again
    service(c);
  }
}
```

### Job queue

A list whose elements derive from an owning hook owns them: it takes them as `std::unique_ptr`, and destroys what it removes. Allocating a job is the only step that can fail.

```cpp
#include <ntd.h>

struct job : ntd::owning_list_hook<> {
  int id;
  explicit job(int i) : id(i) {}
};

ntd::intrusive_list<job> queue;

bool submit(int id) {
  auto j = ntd::make_unique_nothrow<job>(id);
  if (!j) {
    return false;  // out of memory: the caller decides what to do
  }
  queue.push_back(std::move(j));  // the queue owns it now
  return true;
}

void cancel(int id) {
  queue.remove_if([id](const job &j) { return j.id == id; });  // destroys the canceled jobs
}

void run_all() {
  while (!queue.empty()) {
    std::unique_ptr<job> j = queue.pop_front();  // off the queue before it runs
    run(*j);
  }  // each job is destroyed once it has run
}
```

The same code builds with or without exceptions, from C++11 on. See [docs/](docs/) for each part.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).
