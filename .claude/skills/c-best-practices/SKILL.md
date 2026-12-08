---
name: c-best-practices
description: C coding rules for this project, taken from the KIV/PC "Chybovník" error list (ZČU) and adapted to this codebase. Use when writing, changing, refactoring or reviewing any C code in src/ or include/ (library or Tcl/Tk GUI), adding a new .c/.h module, or when asked to check the code against the course's error list.
---

# C best practices (KIV/PC error list, adapted)

Source: https://www.kiv.zcu.cz/studies/predmety/pc/errlist.php. Each rule keeps the list's code (e.g. P204) so a
review finding can cite it. Only the rules that apply to this codebase are here. The others (authorship,
the submission server, Makefile, the documentation PDF) are left out.

These rules never override CLAUDE.md. The program must still give the same results as the Python program.
When a rule and bit-exact matching conflict, matching wins. Say so in a comment.

## Memory and pointers

- **P102: free everything you allocate.** Every `malloc`/`calloc`/`realloc` has an owner and a matching free on
  every path, error paths included. Use the existing `*_init` / `*_free` pairs (`pv_free`, `rv_free`, ...). Mark
  owning struct fields with `/* owned */`, as `src/region.h` does. Valgrind (see CLAUDE.md) must report no leaks
  from `src/`.
- **P204: use pointers correctly.** Never `free` static or stack memory. Do not write `*&x` or `&*p` chains. Do not
  lose the last reference to heap memory: write `realloc` as `tmp = realloc(p, n); if (!tmp) ...; p = tmp;`.
  Check every allocation result.
- **P308: do not assume data sizes.** Image size, point count and region count come from the input. Use growable
  arrays (`PointVec`, `RegionVec`) or size the allocation from the data. Do not use fixed-size buffers unless the
  size is truly bounded (e.g. a 3×3 kernel).

## Headers and modules

- **P201: document headers.** Every function prototype and every type in a `.h` file gets a comment saying what
  it does, what its parameters mean, who owns returned memory, and its preconditions. Libraries ship as binaries
  plus headers, so a comment only in the `.c` file is not enough. Follow the existing `/* ... */` style. Each
  header starts with a comment that names its Python counterpart.
- **P207: no executable code in headers.** Headers hold only types, macros, prototypes and `extern` declarations.
  Put function bodies in `.c` files. A `static inline` helper is allowed only when it is very short and
  performance-critical.
- **P208: never `#include` a `.c` file.** Add the new file to the right target in `CMakeLists.txt`.
- **P203: one job per module and per function.** Keep the split that mirrors the Python modules. Split long
  functions into helpers, kept `static` in the `.c` file. Logic belongs in `libstylize`. GUI code in `src/gui/`
  only calls the `st_*` API.
- **P402: use `extern` only for real external linkage.** Use it only to declare, in a header, a symbol that is
  defined in another translation unit (as `convolution.h` does for the kernel matrices). Give file-local symbols
  `static`.

## Arguments, globals and side effects

- **P212: check function arguments.** Public `st_*` functions are called from Python through ctypes. On entry,
  check for NULL pointers, negative or zero sizes, and out-of-range enum values, and return an error instead of
  crashing. Internal `static` helpers may rely on documented preconditions, checked with `assert`.
- **P211: check program arguments and files.** `main` must validate `argv`. Before using an input or output path,
  check that the file opened (and the directory exists), and report a clear error.
- **P213 / P310: avoid globals and hidden side effects.** Pass state through parameters or a context struct. A
  function must not change global state that is not its parameter. Existing exceptions: the RNG state in
  `rng.c`, which mirrors Python's module-level `random`, and the test driver's I/O state. Keep each such global
  `static` in its own file and document it. Do not add new ones without a reason.

## Types and constructs

- **P206: avoid unsafe or non-standard constructs.** Do not mix `size_t` and `int` loosely. Check the range before
  narrowing, or use the right type to begin with. Do not use pointless casts, casts that bypass type checking,
  or compiler-specific tricks. Stay in standard C11 and keep the build clean under `-Wall -Wextra`.
  `-ffp-contract=off -fno-fast-math` and `rint()` vs truncation are intentional (see CLAUDE.md), not quirks.
- **P210: check that the code means what you intended.** Common traps: `=` vs `==`; integer division where you
  wanted a floating result; `abs` vs `fabs`; signed vs unsigned comparison; operator precedence with `&`, `|`
  and `<<`; `round` vs `rint`; truncation vs `floor` for negative numbers.
- **P304: no cryptic shortcuts.** Do not put `++`/`--` inside larger expressions or assignments. Do not use the
  comma operator outside `for` headers. Do not nest `?:`.
- **P301: no magic numbers.** Give each constant a name (`#define`, `enum` or a `static const`) in one place.
  When the value comes from the Python program, use the Python constant's name and keep the same value.
  Obvious values like 0, 1, 2, 0.5 or 255 for a byte channel need no name.

## Algorithms and performance

- **P202 / P205: choose a suitable algorithm.** Avoid quadratic or worse work over all pixels or points when a
  better method exists. Keep the Python algorithm when bit-exact results depend on it. Otherwise prefer the
  simpler and faster approach. Record performance notes in `PERFORMANCE.md`.
- **P309: keep the code portable.** It must build and run on macOS (arm64) and on Linux (the Valgrind Docker
  image). Avoid platform-only APIs. When you cannot, guard them with `#ifdef` and provide a fallback. Use `/` in
  paths and do not hard-code absolute paths.

## Readability

- **P303: write in one consistent style.** Use `snake_case` for functions and variables, `PascalCase` for types,
  and `UPPER_CASE` for macros and enum constants. Give public library functions the `st_` prefix and module
  helpers their module prefix (`pv_`, `rv_`, `region_`). Write `if (`, `for (` and `while (` with a space before
  the parenthesis, use 4-space indentation, and put the opening brace on the same line.
- **P401 / P305: keep code readable.** Put spaces around binary operators and after commas. One statement per
  line. Group related code and separate blocks with blank lines.
- **P307: use clear names.** Names say what a thing is, not how it is stored. They must not mislead. Short names
  are fine only for loop indices and standard math (`x`, `y`, `i`, `n`).
- **P306 / P404: comment the non-obvious.** Explain why, not what: a Python quirk being reproduced, an
  ownership rule, the source of a formula. Comments must make the code easier to understand, not harder. Keep
  them short and correct after every change.
- **P403: keep output clean.** Error messages and GUI text must be well formatted, with no typos. Saved images
  keep full resolution.

## Review checklist

When you review C code in this repo, go through the rules above and report each finding as
`P### file:line - problem`. Then build with no warnings and run the logic tests:

```
/Applications/CLion.app/Contents/bin/cmake/mac/aarch64/bin/cmake --build build
.venv/bin/pytest --backend=c --c-lib=$PWD/build/libstylize.dylib -m "not ui"
```
