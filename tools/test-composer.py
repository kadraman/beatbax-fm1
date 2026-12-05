#!/usr/bin/env python3
# Copyright 2026 BeatBax FM-1 Contributors
# SPDX-License-Identifier: Apache-2.0
"""Feature 005 composer-core test runner.

1. Runs host/tests/composer/test_composer on every fixture under songs/. The
   binary checks step math, navigation, the control table, every edit operation
   (including write -> parse -> write idempotence), the controller driven by raw
   input events, compilation after edits, memory pressure, and edits applied to
   each fixture.
2. Verifies every song the edit operations produced (the binary's --out
   directory) with the BeatBax CLI oracle (`beatbax verify`). A warning counts as
   a failure: the composer must never write syntax the oracle does not know
   (decision D5: `:vol(n)` on a sequence item is not a supported transform, so
   the composer does not write it).

Run from the repository root (make test-composer builds the binary first).
"""
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))


def run(cmd, **kw):
    use_shell = os.name == "nt" and isinstance(cmd, str)
    return subprocess.run(cmd, cwd=ROOT, shell=use_shell, capture_output=True,
                          text=True, encoding="utf-8", errors="replace", **kw)


def fixtures():
    paths = glob.glob(os.path.join(ROOT, "songs", "*", "*.bax")) + \
        glob.glob(os.path.join(ROOT, "songs", "*", "*", "*.bax"))
    return sorted(p for p in paths if ".canon" not in os.path.basename(p))


def main() -> int:
    exe = os.path.join(ROOT, "host", "tests", "composer",
                       "test_composer.exe" if os.name == "nt" else "test_composer")
    if not os.path.exists(exe):
        print("FAIL: test_composer is not built (run make test-composer)")
        return 1

    # Output goes under the repo (ignored by git), not the system temp dir:
    # a C program cannot always open files in %TEMP% when launched from a
    # sandboxed (Store) Python.
    out = os.path.join(ROOT, ".shim-tmp", "composer-out")
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    try:
        res = run([exe, "--out", out] + fixtures())
        sys.stdout.write(res.stdout)
        if res.stderr:
            sys.stderr.write(res.stderr)
        if res.returncode != 0:
            print(f"FAIL: test_composer exited with {res.returncode}")
            return 1

        produced = sorted(glob.glob(os.path.join(out, "*.bax")))
        if len(produced) < 20:
            print(f"FAIL: expected the test to produce oracle songs, got {len(produced)}")
            return 1

        failed = 0
        for path in produced:
            r = run(f'beatbax verify "{path}"' if os.name == "nt" else ["beatbax", "verify", path])
            text = (r.stdout or "") + (r.stderr or "")
            warned = "Warnings" in text or "warning" in text.lower()
            if r.returncode != 0 or warned:
                failed += 1
                print(f"FAIL: oracle rejected {os.path.basename(path)}"
                      f"{' (warnings)' if warned and r.returncode == 0 else ''}")
                print(text.strip())
        if failed:
            print(f"FAIL: {failed} of {len(produced)} composer-written songs failed beatbax verify")
            return 1
        print(f"PASS: composer-written songs verified by the BeatBax oracle ({len(produced)} songs, no warnings)")
    finally:
        shutil.rmtree(out, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
