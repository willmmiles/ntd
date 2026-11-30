# Contributing to ntd

## Design rules

These are rules, not guidelines. A change that breaks one needs the rule changed first. They apply to all of ntd; the design of each part is in [docs/](docs/).

- **ntd throws no exceptions of its own.** Where a standard container would throw `std::bad_alloc`, `std::length_error` or `std::out_of_range`, ntd reports the failure instead.
- **Fallible operations return `ntd::expected`.** See [docs/expected.md](docs/expected.md).
- **Failed construction leaves an object the caller can check.** A container that cannot allocate is constructed empty. Other types provide a check that suits the type, such as `valid()`.
- **Containers that allocate are not copy constructible.** A copy is made explicitly from a range, so its failure can be checked.
- **Containers take an ntd allocator, not a standard one.** See [docs/allocators.md](docs/allocators.md).
- **Exceptions are otherwise untouched.** ntd is exactly as exception-ful as its element types, no more and no less. An exception from element code (a constructor, an assignment, a comparison) reaches the caller as it would from the standard container. Containers stay exception safe when that happens, with the same guarantee as their standard counterpart.
- **No `noexcept` specifiers.** ntd does not use `noexcept`, conditional or otherwise. Exception specifications are the element types' business.
- **Code builds with and without exceptions.** ntd exists for `-fno-exceptions` targets, so it contains no `try`, `catch` or `throw`. Rollback after an element throws uses RAII guards, which work in both modes.
- **Platform configuration lives in `ntd/config.h`.** It resolves everything platform specific into `NTD_` macros, each overridable by the user. Other headers use those macros, never platform macros directly.
- **C++11.** arduino-esp32 2.x and LibreTiny default to `gnu++11`, and ntd builds there unmodified.
- **Header-only.** Arduino finds a library only by a header in the root of `src/`, so `src/ntd.h` stays there and users include it first. Other headers go under `src/ntd/`. Each header adds dependency checks to every build of every user, so a new one must earn its place.

## Packaging

ntd builds four ways, each with its own file:

| Build | File |
| --- | --- |
| Arduino IDE | `library.properties` |
| PlatformIO | `library.json` |
| ESP-IDF | `idf_component.yml`, `CMakeLists.txt` |
| CMake | `CMakeLists.txt` |

The version appears in all four files. A release updates them together.

If you add a `platformio.ini` to this repository, depend on the library with `lib_deps = symlink://.` rather than `lib_dir = .`. Keep arduino-esp32 2.x and 3.x environments in separate `pio run` invocations, because their platforms overwrite each other's shared packages.

## Workflow

- Run `pre-commit install` after cloning. CI runs the same hooks: clang-format 18.1.3 and codespell. codespell reports misspellings without fixing them, and it rejects British spellings.
- Make one change per commit, split by problem rather than by size, so `git bisect` can isolate a regression. The subject says what the commit does. The body says only what the diff cannot, and a commit whose subject says it all has no body.
- Keep comments terse and in the style of the surrounding code.
