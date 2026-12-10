#!/usr/bin/env python3
"""tools/test-bax-coverage.py

Machine-checked feature coverage. Each granular fixture in
tools/bax-coverage.json has an expected outcome:

  * "ok"      — parse → write → parse is idempotent AND beatbax verify passes.
  * "refuse"  — the parser fails with a named reason containing `reason`.

This turns "we think we support X" into an assertion CI can run. Exit 0 only
if every fixture matches its expected outcome.
"""
import json
import os
import shlex
import subprocess
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
MATRIX = os.path.join(REPO, "tools", "bax-coverage.json")
BIN = os.path.join(REPO, "host", "tests", "test_roundtrip.exe" if os.name == "nt" else "test_roundtrip")


def run(cmd, cwd=REPO, timeout=30):
    # Use the shell on every platform so the Windows `beatbax` shim (a #!/bin/sh
    # script that execs the Windows node when run under WSL) is interpreted
    # correctly, and PATH resolution is as forgiving as an interactive shell.
    if isinstance(cmd, list):
        args = subprocess.list2cmdline(cmd) if os.name == "nt" else shlex.join(cmd)
    else:
        args = cmd
    try:
        r = subprocess.run(args, cwd=cwd, capture_output=True, text=True, timeout=timeout,
                           shell=True, encoding="utf-8", errors="replace")
        return r.returncode, (r.stdout or "") + (r.stderr or "")
    except subprocess.TimeoutExpired:
        return -1, "TIMEOUT"
    except FileNotFoundError as e:
        return 127, "command not found: %s" % e


def main():
    # Compile the round-trip harness first (self-contained, like verify-bax.py).
    compile_cmd = [
        "gcc", "-std=c99", "-Wall", "-Wextra", "-Ihost/song",
        "host/song/bax_rt.c", "host/song/bax_libc.c",
        "host/song/song_model.c", "host/song/song_parse.c", "host/song/song_write.c",
        "host/song/song_io.c",
        "host/tests/test_roundtrip.c", "-o", BIN,
    ]
    code, out = run(compile_cmd)
    if code != 0:
        print("compile failed:\n" + out)
        sys.exit(1)

    with open(MATRIX, "r", encoding="utf-8") as f:
        matrix = json.load(f)

    failures = 0
    ok_count = refuse_count = 0
    # The round-trip harness writes fixed names in the repo root; clear them
    # before each fixture so a leftover from an earlier/aborted or concurrent run
    # can never be verified in its place.
    canon_files = [os.path.join(REPO, "custom.canon.bax"), os.path.join(REPO, "custom.canon2.bax")]
    for path, spec in matrix.items():
        for canon in canon_files:
            try:
                os.remove(canon)
            except OSError:
                pass
        full = os.path.join(REPO, path)
        code, out = run([BIN, full])
        expected = spec.get("expect")
        if expected == "ok":
            if code != 0:
                print(f"FAIL (ok expected, parse refused): {path}\n  {out.strip().splitlines()[-1] if out.strip() else ''}")
                failures += 1
                continue
            vcode, vout = run(["beatbax", "verify", "custom.canon.bax"])
            if vcode != 0:
                print(f"FAIL (verify): {path}")
                if vout.strip():
                    print(f"  {vout.strip().splitlines()[-1] if vout.strip() else ''}")
                failures += 1
                continue
            ok_count += 1
            print(f"  ok     {path}")
        else:
            reason = spec.get("reason", "")
            if code == 0:
                print(f"FAIL (refuse expected, round-tripped): {path}")
                failures += 1
                continue
            if reason and reason not in out:
                print(f"FAIL (wrong reason for {path}): expected '{reason}' in output")
                failures += 1
                continue
            refuse_count += 1
            print(f"  refuse {path}")

    print(f"\n{ok_count} supported, {refuse_count} refused, {failures} mismatches")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
