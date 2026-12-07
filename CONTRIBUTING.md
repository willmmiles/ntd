# Contributing to ntd

## Design rules

These are rules, not guidelines. A change that breaks one needs the rule changed first. They apply to all of ntd; the design of each part is in [docs/](docs/).

- **ntd throws no exceptions of its own.** Where a standard container would throw `std::bad_alloc`, `std::length_error` or `std::out_of_range`, ntd reports the failure instead.
- **ntd extends the standard API but does not reduce it.** A type or function with a standard counterpart offers the API of the counterpart in the latest standard, in every standard, wherever an older standard can support it at no run-time cost. For example, `make_unique_for_overwrite_nothrow` exists in C++11, though `std::make_unique_for_overwrite` is C++20. It offers every operation the counterpart does, under the same name, except where these rules forbid one, such as a copy constructor or a throwing accessor. It may add operations, such as `push_back` on `forward_list`. Operations that can fail return a different type than their standard counterparts.
- **Fallible operations return `ntd::expected`**, or a nullable handle, such as a `shared_ptr`, where null has no other meaning. See [docs/expected.md](docs/expected.md).
- **Failed construction leaves an object the caller can check.** A container that cannot allocate is constructed empty. Other types provide a check that suits the type, such as `valid()`. Every constructor that allocates says so in its documentation.
- **Containers that allocate are not copy constructible.** A copy is made explicitly from a range, so its failure can be checked.
- **Containers take an ntd allocator, not a standard one.** See [docs/allocators.md](docs/allocators.md).
- **Exceptions are otherwise untouched.** ntd is exactly as exception-ful as its element types, no more and no less. An exception from element code (a constructor, an assignment, a comparison) reaches the caller as it would from the standard container. Containers stay exception safe when that happens, with the same guarantee as their standard counterpart.
- **`noexcept` matches the standard library.** A member is `noexcept`, conditionally or not, wherever its standard counterpart is. It is also `noexcept` where the standard leaves it off only so that an implementation may allocate, if the ntd member does not allocate; for example, `std::list`'s move constructor, which some implementations need for a new sentinel. A type with no standard counterpart follows the nearest one.
- **Code builds with and without exceptions.** ntd exists for `-fno-exceptions` targets, so the library contains no `try`, `catch` or `throw`. Rollback after an element throws uses RAII guards, which work in both modes.
- **No more thread safe than the standard library.** No container is safe to use from an interrupt handler unless its documentation says so.
- **Precondition checks are off unless the build turns them on**, with `NTD_CHECKS`: 0 checks none, 1 traps at a failed check, and 2 reports it through the C library's assert handler. They follow `NTD_CHECKS` alone, not `NDEBUG`, because they cost code at every use, and ntd serves code that cannot spare it.
- **Platform configuration lives in `ntd/config.h`.** It resolves everything platform specific into `NTD_` macros. Other headers use those macros, never platform macros directly. The exception is a check for the standard library beside code that names its internals, such as `__GLIBCXX__` in `ntd/memory.h`; if more headers need one, the detection moves to `ntd/config.h`.
- **Configuration that changes a layout or a type is a template parameter.** A macro may supply its default, as `max_stack_alloc` does for `temporary_buffer`, so translation units that disagree name different types and fail to link rather than silently mixing. Configuration stays out of namespace names, which appear in every error message.
- **Users override configuration for the whole build**, never with a `#define` before an include: through Kconfig on ESP-IDF, `build_flags` on PlatformIO, and the compile definitions of the `ntd::ntd` target in CMake. The Arduino IDE has no such mechanism, so the defaults must suit it.
- **Everything is in a versioned inline namespace**, so two libraries built against different versions of ntd fail to link rather than silently mixing. The namespace name carries the version and nothing else.
- **C++11, GCC 8 or later, libstdc++.** arduino-esp32 2.x and LibreTiny default to `gnu++11`, and ntd builds there unmodified.
- **Code is written for the latest standard and adapted down.** It follows best practice for later standards, with shims, or features disabled, where an older standard cannot support them. One implementation may serve every standard when the differences are only syntax. Where a feature affects what the code can do or how fast it runs, such as `constexpr`, each standard gets the best it supports, with separate implementations if necessary.
- **Header-only.** Arduino finds a library only by a header in the root of `src/`, so `src/ntd.h` stays there and users include it first. Other headers go under `src/ntd/`. Each header adds dependency checks to every build of every user, so a new one must earn its place.

## Testing

Every part ships with tests, written for Unity and run with `pio test`. The same tests run on the host and on boards:

```sh
pio test -e native -e native-noexceptions -e native-asan -e native-cxx14 -e native-cxx17 -e native-cxx20 -e native-cxx23 -e native-cxx26   # host
pio test -e esp32                                          # arduino-esp32 3.x
pio test -e esp32-arduino2                                 # arduino-esp32 2.x
pio test -e esp8266
```

The host runs are the main development loop, because building and flashing a board is slow. They build with `-std=gnu++11`, with and without exceptions, and under AddressSanitizer and UndefinedBehaviorSanitizer. `native-cxx14` to `native-cxx26` build with each later standard, from `-std=gnu++14` to `-std=gnu++26`; from C++20 they also run in constant evaluation the tests that can run there.

- Each suite is a folder, `test/test_<part>/`. Unity runs only what `RUN_TEST` lists, so the pre-commit hook `test/check_registration.py` fails if a test is never run.
- Tests check behavior through the public API, following the requirements the C++ standard places on the corresponding standard type.
- Element types that throw on their nth operation check the exception-safety guarantees. An allocator that fails its nth allocation, run for every n, checks that a failure leaves the container unchanged.
- Properties that depend on a platform's own types, such as Arduino's `String` being trivially relocatable, are checked by device-side tests on each Arduino core.
- Tests may use `try` and `catch`, in builds with exceptions. The library itself may not.

## Code size

`tools/codegen/codegen.py` compiles each operation of a container alone, for each target, with that platform's own compiler and flags, and reports its code size beside a hand-written equivalent from `tools/codegen/cases/`. ntd aims to match or beat the hand-written code on every target. A change that may affect generated code is measured before and after, with `--json` and `--compare`. [docs/codegen.md](docs/codegen.md) explains the results and how to add cases and targets.

## Packaging

ntd builds four ways, each with its own file:

| Build | File |
| --- | --- |
| Arduino IDE | `library.properties` |
| PlatformIO | `library.json` |
| ESP-IDF | `idf_component.yml`, `CMakeLists.txt` |
| CMake | `CMakeLists.txt` |

The version appears in all four files. A release updates them together.

`platformio.ini` exists for the tests. They reach ntd with `-I src`, not as a library dependency: `lib_deps = symlink://.` would root the library at the repository, where it claims `.pio/libdeps` and hides Unity from the build. Run arduino-esp32 2.x and 3.x environments in separate `pio` invocations, because their platforms overwrite each other's shared packages.

## Workflow

- Run `pre-commit install` after cloning. CI runs the same hooks: clang-format 18.1.3 and codespell. codespell reports misspellings without fixing them, and it rejects British spellings.
- Make one change per commit, split by problem rather than by size, so `git bisect` can isolate a regression. The subject says what the commit does. The body says only what the diff cannot, and a commit whose subject says it all has no body.
- Keep comments terse and in the style of the surrounding code.
- Put what you learn where the next person will meet it, not in a log: a lesson about some code in a comment at that code, a fact about a platform beside that platform's configuration, a rule for all code among the design rules above, and the story of how you found it in the commit message. Documents describe how things are now; none keeps a history of findings, because nobody remembers to update one.
