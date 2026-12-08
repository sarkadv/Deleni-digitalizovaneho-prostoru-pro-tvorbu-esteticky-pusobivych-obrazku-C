#!/bin/sh
# Runs inside the container: builds the project, runs the whole C test suite under Valgrind
# and summarises the reports. Project is mounted at /src, logs go to /out.
set -u
rm -rf /out/*.log /out/summary.txt
cmake -S /src -B /build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_FLAGS="-fno-omit-frame-pointer" >/out/cmake.txt \
    && cmake --build /build -j"$(nproc)" >>/out/cmake.txt 2>&1 || { cat /out/cmake.txt; exit 2; }

cd /src
# logic tests: Python loads libstylize.so through ctypes, Valgrind watches the whole interpreter
PYTHONMALLOC=malloc valgrind --leak-check=full --show-leak-kinds=definite,indirect,possible \
    --track-origins=yes --num-callers=40 --fullpath-after= --log-file=/out/lib.%p.log \
    /venv/bin/python -m pytest -p no:cacheprovider --backend=c --c-lib=/build/libstylize.so -m "not ui" -q \
    2>&1 | tee /out/pytest-lib.txt

# GUI tests: the program itself runs under Valgrind (app-wrapper.sh), on a virtual X display
xvfb-run -a -s "-screen 0 1920x1080x24" \
    /venv/bin/python -m pytest -p no:cacheprovider --backend=c --c-lib=/build/libstylize.so \
    --c-app=/src/valgrind/app-wrapper.sh -m ui -q 2>&1 | tee /out/pytest-ui.txt

# wait for Valgrind processes that outlived a killed wrapper
while pgrep memcheck >/dev/null; do sleep 1; done
python3 /src/valgrind/summarize.py /out | tee /out/summary.txt
