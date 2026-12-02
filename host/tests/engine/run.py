#!/usr/bin/env python3
# Copyright 2026 BeatBax FM-1 Contributors
# SPDX-License-Identifier: Apache-2.0
"""Feature 009 golden comparison.

Runs an `engine_dump` binary over every fixture listed in golden.txt and checks
that its output is byte-identical to the fingerprints captured from the
pre-feature-009 engine.

Usage: run.py <engine_dump-binary> [extra engine_dump args, e.g. --pool 262144]

Run from the repository root.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GOLDEN = os.path.join(HERE, "golden.txt")


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    exe = sys.argv[1]
    extra = sys.argv[2:]

    with open(GOLDEN, "r", encoding="utf-8", newline="") as fh:
        expected = [ln.rstrip("\r\n") for ln in fh if ln.strip()]
    paths = [ln.split(" ", 2)[1] for ln in expected]

    proc = subprocess.run([exe, *extra, *paths], capture_output=True, text=True)
    got = [ln.rstrip("\r") for ln in proc.stdout.splitlines() if ln.strip()]

    label = " ".join([os.path.basename(exe), *extra])
    bad = 0
    for i, want in enumerate(expected):
        have = got[i] if i < len(got) else "<missing>"
        if have != want:
            bad += 1
            print(f"MISMATCH {paths[i]}")
            print(f"  want: {want}")
            print(f"  have: {have}")
    if len(got) != len(expected):
        bad += 1
        print(f"line count: want {len(expected)}, have {len(got)}")
    if proc.returncode not in (0, 1):
        # 1 = a fixture failed to read/write; refusals are returned as lines, rc 0.
        print(f"engine_dump exited with {proc.returncode}")
        if proc.stderr:
            print(proc.stderr.strip())
        bad += 1

    if bad:
        print(f"FAIL [{label}]: {bad} problem(s) over {len(expected)} fixtures")
        return 1
    print(f"PASS [{label}]: {len(expected)} fixtures match golden")
    return 0


if __name__ == "__main__":
    sys.exit(main())
