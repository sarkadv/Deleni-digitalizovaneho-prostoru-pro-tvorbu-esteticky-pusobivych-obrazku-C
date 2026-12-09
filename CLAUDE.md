# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

C11 rewrite of a Python image-stylization program (sibling repo:
`~/PycharmProjects/Deleni-digitalizovaneho-prostoru-pro-tvorbu-esteticky-pusobivych-obrazku`). The C program must
give the same results as the Python one and pass the same test suite. Each `src/` file names its Python counterpart (see README).

## Build

`cmake -S . -B build && cmake --build build`. If `cmake` is not on PATH, use the one bundled with CLion
(on macOS: `/Applications/CLion.app/Contents/bin/cmake/mac/aarch64/bin/cmake`).
→ `build/libstylize.dylib` (all logic, flat `st_*` API in `include/stylize.h`) and `build/stylize` (Tcl/Tk 8.6 GUI).
Needs Homebrew `tcl-tk@8`, not Tk 9.

## Tests

The tests are pytest (Python 3.11) and load the C library through ctypes. There is no C test harness.
```
.venv/bin/pytest --backend=c --c-lib=$PWD/build/libstylize.dylib --c-app=$PWD/build/stylize
.venv/bin/pytest --backend=c --c-lib=$PWD/build/libstylize.dylib -m "not ui"   # logic only, no GUI windows
```
- A hook (`.claude/settings.json` → `.claude/hooks/build-and-test.sh`) rebuilds and runs the logic tests after
  every edit to `src/` or `include/`. A failure blocks the edit with the build or test output. Fix it; don't work around the hook.
- Pass path options as `--opt=value`. With a space, pytest reads the value as a test path.
- `tests/` is copied verbatim from the Python repo and must stay identical (`diff -r -x __pycache__ <python>/tests tests`).
  Do not edit tests here. Change them in the Python repo and copy them over.
- Tests must never monkeypatch program code or constants. The only allowed changes are seeding the RNG and stubbing Tk dialogs.
- `.venv` may not exist: `python3.11 -m venv .venv && .venv/bin/pip install -r tests/requirements.txt`.

## Matching Python exactly

- Deterministic parts (convolution, colours, geometry, quadtree, JPEG decode, rendering) are compared bit-for-bit
  against `tests/golden/`. Keep `-ffp-contract=off -fno-fast-math`. Use `rint()` for Python's banker's `round()`,
  and plain truncation for `int()`.
- Random parts use the program's own xoshiro256** generator (`rng.c`) and are tested only by their properties.
- Python quirks the port must reproduce are listed in `.planning/2026-11-23-c-rewrite/findings.md`.

## Valgrind

Valgrind does not run on macOS (Apple Silicon), so it runs in Docker:
```
docker build -t stylize-valgrind -f valgrind/Dockerfile .
docker run --rm -v "$PWD":/src:ro -v "$PWD/build-valgrind":/out stylize-valgrind sh /src/valgrind/run.sh
```
A run takes about 10 minutes. The result is in `build-valgrind/summary.txt`, which counts only reports whose stack reaches `src/` before Tcl/Tk.

## Conventions

- Commit messages are a single short Czech title (e.g. `Oprava načtení PNG obrázku`).
- Run the GUI from the repo root. It uses relative paths (`logo.png`, `img_input/`, `img_output/`, `points_output/`).
