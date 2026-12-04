# Progress Log

## Session: 2026-11-23

### Current Status
- **Phase:** 2 complete; Phase 3 not started (Python repo: tests/ + pytest.ini staged, not committed)
- **Started:** 2026-11-23

### Actions Taken
- Read all Python sources and thesis chapter 5 (Implementace)
- Verified toolchain: Homebrew cairo 1.18.6 (shared with pycairo), Tcl/Tk 8.6.18, libpng, libjpeg-turbo, CLion CMake 4.0.2
- Installed pytest 9.2.0 into the Python .venv
- Wrote task_plan.md / findings.md; plan reviewed by user and copied to the C repo .planning/

- Phase 2: tests/ in Python repo: backends/{base,python_backend,__init__}.py, conftest.py, helpers.py, pytest.ini (repo root),
  tools/make_test_images.py (data: blocks, blocks_large, halves, photo.png/.jpg, gradient), tools/make_golden.py (golden/: json + render PNGs)
- Golden generation is reproducible (2 runs byte-identical). Delaunay colors exact for blocks/blocks_large, not photo (random ties).

- Added tests: test_tessellations, test_rendering, test_distributions, test_pipeline, tests/README.md, tests/requirements.txt
- Removed --runslow (user): every test always runs.
- pytest gotcha: path options must be given as --opt=value (otherwise pytest treats the path as a test location)

- Docs: tests/docs/{README,HOW_TESTS_WORK,TEST_SCENARIOS}.md (English). Every test has a scenario ID
  (EN, CV, CO, GE, FW, IO, DI, TE, RE, PI; UI reserved) as a '# XX-NN' comment above it and in TEST_SCENARIOS.md.
- Laplace tests tightened (DI-13: count +-5 %, >=85 % overlap; DI-14: all points x >= 47) after measuring
  a different valid triangulation (count within 1 %, overlap 93-100 %).
- Full Python suite: 280 passed (~4 min).

### Test Results
| Test | Expected | Actual | Status |
|------|----------|--------|--------|
| unit tests (enums, convolution, color, geometry) python | pass | 58 passed | ok |
| full logic suite python (no skips, --runslow removed) | pass | 280 passed (4:13) | ok |
| mutation check (4 seeded bugs in scratch copies) | each caught | all caught (rounding needed a targeted test) | ok |

### Errors
| Error | Resolution |
|-------|------------|


## Session: 2026-11-24 (Phase 3)
- tests/ was committed by the user as "Testy" (ee00186); Phase 3 files are new, uncommitted.
- Added tests/ui/driver.tcl, tests/ui/drivers.py, `ui` fixture in tests/conftest.py, tests/test_ui.py (UI-01..UI-23, 42 runs, ~15 s).
- Docs: TEST_SCENARIOS.md GUI section, HOW_TESTS_WORK.md GUI section + file table, README.md running notes.
- Mutation check in scratch copies (--python-root=<copy>): crash in generate, missing Papír item, round() instead of int() in scaling,
  no centring, reset keeps image, truncation 21, invalid file keeps image, RGB save, no grab, changed label -> all caught
  (the round() case needed an extra size 1000x649).
- CAppDriver transport checked with a wish8.6 stand-in server (UTF-8 text, errors, close).
- Found GUI bug (stale distribution/effect after changing tessellation) - see findings.md; asking user before fixing.

| Test | Expected | Actual | Status |
|------|----------|--------|--------|
| tests/test_ui.py python | pass | 42 passed (~15 s) | ok |
| full suite python | pass | 322 passed (4:30) | ok |

| Error | Resolution |
|-------|------------|
| a stray `python3 -` in a shell command waited on stdin (command timed out) | stopped it; run pytest with < /dev/null |
- User approved the fix: gui/controller.py set_tessellation now sets __distribution and __effect to None before rebuilding the menus.
  UI-24 test_changing_tessellation_forgets_choices: 3 failed on the old program (git archive HEAD copy), pass after the fix.
- tests/test_ui.py: 45 passed. Totals now 141 functions / 325 runs. Phase 3 complete.

## Session: 2026-11-24 (Phase 4)
- C repo: CMakeLists.txt (shared lib `stylize`, pkg-config cairo/libpng/libjpeg, Homebrew prefixes added), include/stylize.h (flat API st_*),
  src/: common, rng (xoshiro256**), image_io (JPEG+EXIF, PNG), convolution, color_utils, geometry_utils, polygon_ops (overlay engine:
  crop + split), delaunay (incremental Bowyer-Watson, ghost triangles, __int128 predicates, Hilbert order; Voronoi dual),
  enums, image_drawer, region, visualizer, distributions, tessellations, file_writer, stylize_api.
- Build: `cmake -S . -B build && cmake --build build` (CLion cmake) -> build/libstylize.dylib, no warnings.
- Next: tests/backends/c_backend.py in the Python repo, then run the logic tests with --backend=c.
- c_backend.py written (tests/backends/), logic suite on C: 278 passed, 2 failed (TE-12 blocks tie, RE-10 seed band); 4.8 s.
- Sanitizer build clean; stress on all sample sizes OK (see findings).
- Asked user about TE-12 / RE-10; user asked for more explanation (TE-12) and whether RE-10's check is needed. Waiting.
- Still to do in Phase 4: docs (HOW_TESTS_WORK.md, README.md C-backend parts), C repo .gitignore.
- User decisions: TE-12 accept tied colours; RE-10 option 2. Implemented: TE-12 uses triangle_pixel_counts (ties -> any top colour),
  RE-10 keeps seed + colour checks, new RE-13 test_multiple_shapes_sizes (100x80 region, 40 seeds, corner pixels + covered area).
  Mutation (triangle drawn as rectangle) caught by RE-13 only after adding the corner check.
- Docs: TEST_SCENARIOS.md (TE-12, RE-10, RE-13, totals 142/326), HOW_TESTS_WORK.md (new "The C backend" section), README.md
  (C build, -m "not ui"). C repo .gitignore.
- Final: logic suite C 281 passed in 4.7 s; Python 281 passed in 4:15. Phase 4 complete. Nothing committed.

| Test | Expected | Actual | Status |
|------|----------|--------|--------|
| logic suite C (-m "not ui") | pass | 281 passed (4.7 s) | ok |
| logic suite Python (-m "not ui") | pass | 281 passed (4:15) | ok |
| logic suite C under ASan+UBSan | no reports | clean | ok |

| Error | Resolution |
|-------|------------|
| Laplace not deterministic on C (DI-12) | Delaunay walk used global RNG -> private xorshift |
| ASan "interceptors not working" via bin/python3.11 | use Python.app/Contents/MacOS/Python with DYLD_INSERT_LIBRARIES |

## Session: 2026-12-04 (Phase 5)
- C GUI written in src/gui/ (C repo): main.c, gui_util.[ch], controller.[ch], options_frame.[ch], generating_frame.[ch],
  result_window.[ch], test_driver.[ch], image_scale.[ch] (Pillow-style Lanczos for the result window).
  CMake target stylize_gui -> build/stylize (links libstylize + Homebrew tcl-tk@8 via pkg-config). Builds without warnings.
- Design: widgets made by calling Tk commands from C on word lists (no quoting); callbacks = C Tcl commands ::stylize::*;
  reset rebuilds the window in the same interpreter (Python destroys Tk and makes a new one).
- First runs: -m ui on C 45 passed (11 s). Lanczos scaler bit-exact vs Pillow (5 sizes, random RGBA). Normal mode starts
  cleanly; missing logo.png -> "couldn't open logo.png", exit 1. Mutations (no grab, distribution kept, lround scaling) all caught.
- Full suite Python: 326 passed (4:32). Full suite C: 2 failed (UI-22 back_button, UI-23) by the 300 s reply timeout.
- Cause (sampled the hung process): a request script runs `update`; inside it the stdin handler was called again by a late
  "readable" notification and blocked in Tcl_GetsObj on the blocking stdin -> outer request never replied. Intermittent (~1/40 runs).
- Fix: stdin non-blocking with partial-input buffering + no nested request while one is being evaluated (test_driver.c).
- After the fix: -m ui on C 25 runs x 45 passed; full suite C 326 passed (16 s). Python full suite 326 passed (4:32, before
  the docs edit; no Python code changed in Phase 5).
- Docs (Python repo): tests/docs/README.md (C build incl. Tcl/Tk, build/stylize, timings), HOW_TESTS_WORK.md (new section
  "The C GUI program": structure, --test-driver protocol, non-blocking stdin, differences reset/errors, Lanczos).
- Phase 5 complete. Nothing committed.
- (user) Simplified the "The C GUI program" section of HOW_TESTS_WORK.md to 3 short paragraphs (protocol details left to ui/drivers.py).

## Session: 2026-12-04 (Phase 6)
- State at start: user had committed Phase 5 (C repo f0c1623 "GUI"; Python repo c495d4c docs). Both trees clean.
- User: copy all 14 sample images into the C repo; READMEs in Czech (C README modelled on the Python one).
- Copied tests/ (rsync, no __pycache__), pytest.ini, logo.png, .gitattributes, img_input/ (14), img_output/, points_output/ into the C repo;
  .gitignore extended (pycache, .pytest_cache, outputs). diff -r -x __pycache__ tests: identical.
- Full suite from the C repo with a clean scratch venv (only tests/requirements.txt: pytest 9.2, Pillow 10.4):
  326 passed (15.8 s). Repo clean after the run; build/stylize starts from the C repo root.
- Performance scripts in the session scratchpad perf/: bench_py.py (Python steps as gui/controller.py), bench_c.c (st_* calls
  as src/gui/controller.c, clang -O2 against build/libstylize.dylib, Release). Steps: load, points (per distribution),
  regions (per tessellation+distribution), render + save (per effect); seed 12345 before each step; 86 GUI combinations.
  Inputs: tulen 634x408, kvetiny resized 480x340 / 960x680 (scratch JPEG q95), kvetiny 1920x1361, ...
- C on tulen: all 86 combos 8 s (GRADIENTS render 0.1-0.27 s dominates; points/regions ms).
- C repo README.md written (Czech, modelled on the Python README): build, deps, run, tests, differences, src/ + src/gui/ tables;
  perf table placeholder <!-- PERF_TABLE --> to fill. Python README: new sections "Testy" and "Přepis do jazyka C", tests/ row.
- Python bench on tulen running in background (to estimate Python cost before choosing the full input set).
- Probe tulen (634x408, 86 combos): Python 287 s (Mitchell points 146 s, Delaunay regions 2-5 s each, GRADIENTS render 61 s
  of 81 s render), C 7.8 s. Deterministic counts match (Laplace area 1521, quadtree 787 regions).
- Full measurement started (scratchpad perf/run_all.sh -> perf/results/*.jsonl): C 3 reps (median), Python 1 run, sequential.
  Inputs: tulen, kvetiny 480/960/1920, audrey (grayscale 1557x1960), pizza 4032x3024 (VORONOI+QUADTREE only; full set ~2 h in Python).
  perf/summarize.py builds the tables (only measurements both programs made).
- Measurements finished (results in scratchpad perf/results, tables perf/tables.md, report perf/REPORT.md).
  Whole run Python / C: kvetiny 480 240 s / 5.7 s (42x), tulen 287 / 8.1 (35x), kvetiny 960 563 / 10.9 (52x),
  kvetiny 1920 1796 / 22.4 (80x), audrey 1752 / 26.6 (66x), pizza (26 combos) 1363 / 22.2 (61x).
- C README "Rychlost" section filled (whole-run table + per-step table for kvetiny).
- Final checks: fresh C build from scratch (scratchpad build-fresh, no warnings); full C suite from the C repo with it:
  326 passed (16.8 s); full Python suite: 326 passed (4:34). tests/ and pytest.ini identical; output folders clean.
- Phase 6 complete. Nothing committed.

| Test | Expected | Actual | Status |
|------|----------|--------|--------|
| full suite C (from C repo, fresh build, clean venv) | pass | 326 passed (16.8 s) | ok |
| full suite Python | pass | 326 passed (4:34) | ok |
| diff -r -x __pycache__ tests | identical | identical | ok |
- (user) Added PERFORMANCE.md (performance report, English) to the C repo root; linked from README (Rychlost + structure table).
- (user) Asked to make the Python repo Python-only, then reverted it: C parts stay in the Python repo's tests/; tests/ identical again (diff -r checked).
