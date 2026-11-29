# ntd

Header-only C++11 containers for handling out-of-memory without exceptions.

Allocating operations report failure instead of throwing `std::bad_alloc`. Nothing else about exceptions changes: an exception thrown by an element type propagates as it would from the standard containers, and the containers stay exception safe. The library does not add `noexcept` beyond what the element types allow.

## Using it

- **Arduino**: install into your libraries folder and `#include <ntd.h>`.
- **PlatformIO**: add it to `lib_deps`.
- **ESP-IDF**: add it as a component (or through the component manager) and `REQUIRES ntd`.
- **CMake**: `add_subdirectory()` or `FetchContent` it, then link `ntd::ntd`.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).
