# Task Plan: Test suite for the Python image-stylization program, then a C rewrite that passes the same tests

## Goal
A backend-agnostic pytest suite (logic + UI) passing against the Python 3.11 program, and a C rewrite in the -C repo (CMake, cairo, Tcl/Tk GUI) that passes the identical suite and runs faster.

## Next Step
All phases complete. Waiting for the user to review and commit (nothing committed in Phase 6).

## Current Phase
Done (Phase 6 complete)

## Phases

### Phase 1: Requirements & Discovery
- [x] Read all Python sources and the thesis implementation chapter
- [x] Check toolchain (cairo, Tk 8.6, libpng, libjpeg-turbo, CLion cmake)
- [x] Decide test architecture (see findings.md)
- **Status:** complete

### Phase 2: Python test suite - logic
- [x] Install pytest into .venv; tests/requirements.txt
- [x] Backend adapter interface + python backend
- [x] Golden fixture generator (from Python impl) + fixtures (reproducible, 1.5 MB)
- [x] Unit tests: convolution, color utils, geometry utils, file writer, enums, image io
- [x] Distribution tests (deterministic + property)
- [x] Tessellation tests (quadtree exact, voronoi/delaunay structural)
- [x] Rendering tests (exact for deterministic effects, property for random)
- [x] End-to-end pipeline tests over all valid combos (small image)
- **Status:** complete

### Phase 3: Python test suite - UI
- [x] Shared Tcl driver (find widgets, stub dialogs) - tests/ui/driver.tcl
- [x] Python UI driver (in-process tkinter) + C driver transport (subprocess, protocol in drivers.py)
- [x] UI tests UI-01..UI-23 (tests/test_ui.py, 42 runs, ~15 s); mutation check: 10 seeded GUI bugs all caught
- [x] Document UI scenarios in tests/docs/TEST_SCENARIOS.md and HOW_TESTS_WORK.md
- [x] Stale distribution/effect bug fixed (user approved) in gui/controller.py set_tessellation + scenario UI-24 (3 runs)
- [x] Whole suite green on Python backend (322 passed, 4:30)
- **Status:** complete

### Phase 4: C rewrite - core library
- [x] CMake project, image I/O (JPEG+EXIF orientation, PNG), RNG
- [x] Geometry, convolution, color utils
- [x] Delaunay (exact predicates) + Voronoi dual
- [x] Distributions, tessellations, rendering (cairo), points file
- [x] Flat C API + ctypes backend adapter; logic tests green
- **Status:** complete

### Phase 5: C rewrite - GUI
- [x] Tcl/Tk GUI mirroring tkinter frames/windows (src/gui/, build/stylize)
- [x] Test REPL mode + C UI driver; UI tests green (stable over repeated runs)
- [x] Whole suite on C and Python; docs updated
- **Status:** complete

### Phase 6: Verification & Delivery
- [x] Full suite green on both backends; identical tests/ dirs
- [x] Performance comparison Python vs C
- [x] READMEs, report to user
- **Status:** complete

## Decisions Made
| Decision | Rationale |
|----------|-----------|
| Shared pytest suite with backend adapters (python / c via ctypes) | "Same tests" for both implementations |
| Randomized parts tested by properties, deterministic parts bit-exact vs golden | Replicating numpy RNG + CPython set order + Qhull is impractical |
| C GUI on Tcl/Tk C API | Same toolkit as tkinter -> identical UI, one Tcl-level UI test driver for both |
| C uses Homebrew cairo (same lib as pycairo) | Pixel-identical rendering for deterministic effects |
| Tests live in Python repo, copied verbatim to C repo | Each repo self-contained |
| No git commits unless user asks | Harness rule |
| Tests never override/monkeypatch program code or constants (user) | Test the code exactly as shipped; internal steps tested only via public functions |
| UI tests replace Tk dialog commands (tk_getOpenFile/tk_getSaveFile/tk_messageBox) (user) | Only way to automate blocking native dialogs; program code untouched |
| Tests may seed global RNGs (random/np.random; C: equivalent seed fn) (user) | Same-seed reproducibility checks |
| Mitchell tested at real point count; no --runslow, every test always runs (user) | Full Python run ~4 min |
| Pipeline tests (PI-01) kept with reference comparison (user) | Only tests feeding real outputs of one step into the next |
| Test docs in English in tests/docs/; every test has a scenario ID (user) | IDs as '# XX-NN' comment above each test and in TEST_SCENARIOS.md |
| GUI tests via Tcl helpers in the app's interpreter; widgets found by class + visible text | Same driver.tcl for tkinter and the C Tk GUI; path names differ between programs |
| C GUI test mode: length-prefixed Tcl scripts over stdin/stdout (--test-driver) | Simple, binary-safe, UTF-8; verified with a wish stand-in |
| UI tests use a fresh temp working dir per test (logo.png + 3 folders) | Program uses relative paths; outputs never land in the repo |
| TE-12 accepts any colour tied for the top count (user, 2026-11-24) | Tie winner = first corner in Qhull's arbitrary order |
| RE-10 transparency band replaced by RE-13 per-shape check: one region, 40 seeds, corners + area (user) | Single-seed band failed on a correct C build by chance |
| C core = shared lib libstylize with flat st_* API; ctypes backend | Same tests, no C test harness needed |
| C GUI = executable build/stylize (CMake target stylize_gui) linking libstylize + tcl-tk@8; widgets via Tk commands from C | Same Tk as tkinter -> identical widgets/dialogs for driver.tcl |
| C reset rebuilds the window in the same interpreter (Python makes a new Tk) | Keeps the test-driver stdin handler; same visible result |
| C repo gets all 14 sample images (14 MB) (user, 2026-12-04) | Same samples in both repos; large ones used for performance |
| READMEs in Czech: Python README update + C README modelled on it (user, 2026-12-04) | Matches existing Czech README |
| Performance scripts kept in the session scratchpad, outside both repos (user) | Repos contain only program + tests |

## Errors Encountered
| Error | Attempt | Resolution |
|-------|---------|------------|
| C GUI test mode hung now and then (no reply within 300 s) | 1 | nested stdin handler inside a script's `update` blocked in a read; stdin made non-blocking + re-entry guard |
