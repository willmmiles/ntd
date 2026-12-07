# Measuring generated code

`tools/codegen/codegen.py` shows you what ntd's containers compile to on each target, beside hand-written code doing the same job. Use it whenever a change might affect generated code: measure before and after, and compare.

## Running it

```sh
tools/codegen/codegen.py --json before.json         # every target, saving the results
tools/codegen/codegen.py --compare before.json      # after your change: each ntd operation's change in bytes
tools/codegen/codegen.py -t esp32-a3 -g list        # one target, one group of cases
tools/codegen/codegen.py --ref 98cfc35              # adds a column for ntd as of that revision
tools/codegen/codegen.py --variant noexc=-fno-exceptions   # adds a column built with one more flag
tools/codegen/codegen.py --asm /tmp/asm             # keeps each object's disassembly to read
tools/codegen/codegen.py --list                     # the targets and their flags
```

The first run downloads every target's compiler into `~/.cache/ntd-codegen`, which takes a while; later runs take a minute or two.

## Reading the results

Each row is one operation: a small `noinline` wrapper, such as `list_push_back(Q &q, E &e) { q.push_back(e); }`, compiled alone in an object of its own. For that object you get:

- **bytes**: every `.text`, `.literal` and `.rodata` section. That is the wrapper, each helper the compiler emitted out of line for it, literal pools, strings and exception landing pads. Functions in other objects, such as `operator delete`, `service()` and the assert handler, are not counted, nor are exception tables.
- **instructions**: the static count over the same code, without no-ops. It is not a path length.

Only the wrapper is `noinline`; the compiler inlines or outlines the rest as the platform's flags lead it to. So read each number as the cost of using that operation once in a program. An outlined helper counts in full against each operation, though a real program shares it between call sites.

The columns are the baseline; `ntd` with checks off; `ntd+trap` and `ntd+report`, at `NTD_CHECKS` 1 and 2; and `ntd@REV` and `ntd+NAME` when you ask for them. Each ntd cell gives its difference from the baseline. `n/a` means the operation did not compile, as happens against a revision that lacked it. The total sums only the operations that have a baseline. `ntd+report` overstates strings a little, because a program's linker merges duplicates that these separate objects each carry.

Two differences are expected, so don't chase them:

- **Owning drains** carry exception cleanup for the `std::unique_ptr` held while the loop body runs. The baselines leak the element if the body throws instead. The cleanup goes with `-fno-exceptions`.
- **On the host**, `-O2` pads loops for alignment. The padding shows in bytes but not in instructions.

## Adding an operation or a baseline

The cases live in `tools/codegen/cases/`, one file per implementation, named `<group>_<impl>.cpp`. The files of a group define operations of the same names; the one named `ntd` uses ntd, and the other is the baseline, so give each group exactly one. Write each operation in a block of its own, its name prefixed with the group's:

```cpp
#if CG_IS(list_push_back)
OP void list_push_back(Q &q, E &e) {
  q.push_back(e);
}
#endif
```

The tool compiles the file once per operation with `-DCG_SEL_<name>=1`, so only that block compiles, and an operation that an older revision cannot express fails alone. `common.h` defines `OP` and `CG_IS`. Call `service()` for work the compiler must not see through. Write a baseline as a careful programmer would by hand: the aim is ntd matching or beating that, not beating something easy.

## Adding a target

1. **Find the platform's flags.** Describe a board for it in a `platformio.ini`; a scratch copy passed with `-c` will do if you don't mean to keep it. Then run `pio test -c scratch.ini -e ENV -f test_lists --without-uploading --without-testing -vvv`, and take the compile line of a test `.cpp`. Keep the flags that affect code generation (`-O`, `-m`, `-f`, `-std`) in their order, since a later `-std` overrides an earlier one, and drop debug and diagnostic flags.
2. **Pin its compiler** in `TOOLCHAINS`: an archive's URL with its SHA-256, or `pio:owner/name@version` for a PlatformIO registry package, which the registry serves only to `pio`. Don't point at `~/.platformio/packages`: arduino-esp32's major versions, and arduino-pico's ARM and RISC-V builds, install different compilers under one package name and overwrite each other. pioarduino's registry zips hold only a `tools.json` pointing at Espressif's crosstool-NG archives; pin the archive and checksum it names.
3. **Add the target** to `TARGETS`, with its toolchain, compiler driver, flags and a description.

## What the tool has shown so far

These came out of the first round of measurements, and apply to code beyond ntd:

- arduino-esp32 3.x and 4.x build the classic ESP32 with `-mfix-esp32-psram-cache-issue`, which puts a `memw` between a store and any later load. In hot paths, do your loads before your stores.
- At `-Os`, GCC 10, for the ESP8266, does not inline `~unique_ptr`. To destroy an owned object, call its deleter, rather than building a `std::unique_ptr` only to let it go.
- A list's emptiness tested by its links, not its count, lets a loop that tests `empty()` and takes `front()` load once.
