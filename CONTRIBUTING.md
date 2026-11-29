# Contributing to ntd

## Design rules

These are rules, not guidelines. A change that breaks one needs the rule changed first.

- **Allocation failure is reported, never thrown.** No ntd operation throws `std::bad_alloc`. An operation that allocates reports failure through its return value.
- **Exceptions are otherwise untouched.** ntd is exactly as exception-ful as its element types, no more and no less. An exception from element code (a constructor, an assignment, a comparison) reaches the caller as it would from the standard container. Containers stay exception safe when that happens, with the same guarantee as their standard counterpart.
- **No `noexcept` specifiers.** ntd does not use `noexcept`, conditional or otherwise. Exception specifications are the element types' business.
- **Code builds with and without exceptions.** ntd exists for `-fno-exceptions` targets, so it contains no `try`, `catch` or `throw`. Rollback after an element throws uses RAII guards, which work in both modes.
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
