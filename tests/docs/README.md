# Test suite

One set of tests for both implementations of the program: the original Python one and the C rewrite.

* [HOW_TESTS_WORK.md](HOW_TESTS_WORK.md) – how the tests work (backends, reference results)
* [TEST_SCENARIOS.md](TEST_SCENARIOS.md) – every test scenario and how its result is checked

## Running

```
pip install -r tests/requirements.txt          # plus requirements.txt (project root) for the Python program
pytest                                         # Python program (default, ~4 min)
pytest --backend=c --c-lib=build/libstylize.dylib --c-app=build/stylize     # C program (~16 s)
```

The C program is built in its own project (CMake; needs cairo, libpng, libjpeg-turbo and Tcl/Tk 8.6 found by
pkg-config):

```
cmake -S . -B build && cmake --build build      # in the C project: build/libstylize.dylib and build/stylize
```

`--c-lib` is the path to the library (logic tests), `--c-app` the path to the GUI program (GUI tests); give
them as absolute paths when pytest runs in another folder. Without `--c-app`, run only the logic tests:
`pytest --backend=c --c-lib=<path> -m "not ui"`.

Give options with a path as `--option=value`: in the form `--option value` pytest takes the path for a
test location. The options can also be set as environment variables `STYLIZE_BACKEND`,
`STYLIZE_PYTHON_ROOT`, `STYLIZE_C_LIB` and `STYLIZE_C_APP`.

The GUI tests (`test_ui.py`, marker `ui`) open the application's windows for a moment, so they need a desktop
session; `pytest -m ui` runs only them (~15 s Python, ~11 s C). For the C program they need `--c-app`.

Tests never modify the program; they only seed its random generators and, in the GUI tests, replace the
Tk file dialogs and message boxes.

## Regenerating test data

```
python tests/tools/make_test_images.py     # input pictures in tests/data/
python tests/tools/make_golden.py          # reference results in tests/golden/ (from the Python program, ~5 min)
```

Only needed when the inputs or the Python program's intended behaviour change.
