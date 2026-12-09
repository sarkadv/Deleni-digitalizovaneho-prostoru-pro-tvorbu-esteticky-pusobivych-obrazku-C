#!/bin/sh
# PostToolUse hook: after Claude edits a C source or header in src/ or include/,
# rebuild the library and run the logic tests (no GUI windows).
# On failure the output goes to stderr with exit code 2, so Claude sees it and fixes the problem.

cd "${CLAUDE_PROJECT_DIR:-.}" || exit 0

file=$(jq -r '.tool_input.file_path // .tool_response.filePath // empty')
case "$file" in
    "$PWD"/src/*.c | "$PWD"/src/*.h | "$PWD"/include/*.h | src/*.[ch] | include/*.h) ;;
    *) exit 0 ;;
esac

if command -v cmake >/dev/null 2>&1; then
    CMAKE=cmake
else
    CMAKE=/Applications/CLion.app/Contents/bin/cmake/mac/aarch64/bin/cmake
fi

log=$(mktemp)
trap 'rm -f "$log"' EXIT

if ! { [ -f build/CMakeCache.txt ] || "$CMAKE" -S . -B build; } >"$log" 2>&1 \
    || ! "$CMAKE" --build build >>"$log" 2>&1; then
    { echo "Build failed after editing $file:"; tail -n 40 "$log"; } >&2
    exit 2
fi

if [ ! -x .venv/bin/pytest ]; then
    echo "Build OK. Tests skipped: .venv is missing (see CLAUDE.md)." >&2
    exit 0
fi

if ! .venv/bin/pytest -q --backend=c --c-lib="$PWD/build/libstylize.dylib" -m "not ui" >"$log" 2>&1; then
    { echo "Logic tests failed after editing $file:"; tail -n 60 "$log"; } >&2
    exit 2
fi
exit 0
