#!/bin/sh
# Stands in for the stylize executable in the GUI tests: runs it under Valgrind, one log per process.
# No exec on purpose: if the tests kill this wrapper after their 10 s close timeout, Valgrind itself
# keeps running and still writes the leak report.
valgrind --leak-check=full --show-leak-kinds=definite,indirect,possible --errors-for-leak-kinds=definite \
    --track-origins=yes --num-callers=40 --fullpath-after= \
    --log-file=/out/app.%p.log /build/stylize "$@"
