"""
Summarises Valgrind logs: did Valgrind find a memory problem in the project's own code?

run.sh writes one log per process: lib.*.log for the logic tests, app.*.log for each GUI start. Most of their
reports come from Python, Tcl/Tk and system libraries, not from the project.

The script keeps the leaks and memory errors and splits them into two groups:
  - the project's: the stack reaches the project's sources (/src/src/...) before any Tcl/Tk code
    (see is_ours), printed in full,
  - everything else, only counted.

"Reports involving the project's code: 0" means no leaks or memory errors were found in the program.

usage: python3 summarize.py <log dir>     (run.sh saves the output as build-valgrind/summary.txt)
"""

import glob
import os
import re
import sys

PROJECT = "/src/src/"
HEADS = ("Invalid read", "Invalid write", "Invalid free", "Mismatched free", "Conditional jump",
         "Use of uninitialised", "Syscall param", "Source and destination overlap", "Argument 'size'")


def blocks(path):
    """Yields the reports of one log as lists of lines without the ==pid== prefix."""
    block = []
    with open(path, errors="replace") as f:
        for line in f:
            text = re.sub(r"^==\d+== ?", "", line.rstrip("\n"))
            if text.strip():
                block.append(text)
            elif block:
                yield block
                block = []
    if block:
        yield block


def is_ours(block):
    """True when, walking down from the allocation or faulting access, the project's code is reached
    before Tcl/Tk: memory that Tk allocates for itself while running a script the GUI gave it
    (fonts, Tcl's memory pool) is not the project's."""
    for line in block[1:]:
        if PROJECT in line:
            return not re.search(r": main \(/src/src/gui/main\.c", line)
        if re.search(r"\(in [^)]*/lib(tcl|tk)8\.6\.so\)", line):
            return False
    return False


def kind(block):
    head = block[0]
    if " are definitely lost" in head:
        return "definitely lost"
    if " are indirectly lost" in head:
        return "indirectly lost"
    if " are possibly lost" in head:
        return "possibly lost"
    if head.startswith(HEADS):
        return "error: " + head.split(" at ")[0].split(" (")[0]
    return None


def main(out):
    logs = sorted(glob.glob(os.path.join(out, "lib.*.log")) + glob.glob(os.path.join(out, "app.*.log")))
    ours, foreign = {}, {}
    for path in logs:
        for block in blocks(path):
            k = kind(block)
            if k is None:
                continue
            target = ours if is_ours(block) else foreign
            key = (k, "\n".join(l for l in block[1:] if PROJECT in l))
            target.setdefault(key, []).append((os.path.basename(path), block))

    print(f"Valgrind logs: {len(logs)} processes "
          f"({sum('lib.' in p for p in logs)} test interpreter, {sum('app.' in p for p in logs)} GUI program)")
    print(f"Reports involving the project's code: {sum(len(v) for v in ours.values())} "
          f"({len(ours)} distinct)")
    for (k, _), hits in sorted(ours.items()):
        name, block = hits[0]
        print(f"\n--- {k} x{len(hits)} (first in {name})")
        print("\n".join(block))

    print("\nOther reports (Python, Tcl/Tk, system libraries), not attributed to the project:")
    counts = {}
    for (k, _), hits in foreign.items():
        counts[k] = counts.get(k, 0) + len(hits)
    for k, n in sorted(counts.items()):
        print(f"  {k}: {n}")
    if not counts:
        print("  none")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "/out")
