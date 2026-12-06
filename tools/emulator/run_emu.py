#!/usr/bin/env python3
"""Drive the fm1-emu M-VAVE FM-1 emulator for pre-hardware testing.

Resolves the binaries via FM1_EMU_DIR (a directory containing fm1-emu / fm1-live,
with or without .exe) or PATH. See docs/emulator.md.

Subcommands:
  run       open a firmware in the interactive window (fm1-live).
  test      boot a firmware headless, run scripted keys, capture WAV/LCD, assert.
  correlate capture the device's audio and correlate it against the host renderer.
  version   print the resolved binaries and their versions.
"""
import argparse
import os
import shutil
import subprocess
import sys
import wave


def _candidates(name):
    # Prefer the platform-native name, but also try the other (e.g. Windows
    # .exe binaries mounted under WSL).
    if os.name == "nt":
        return [name + ".exe", name]
    return [name, name + ".exe"]


def resolve(name):
    """Return the full path to a binary, or None."""
    emu_dir = os.environ.get("FM1_EMU_DIR")
    if emu_dir:
        for cand in _candidates(name):
            path = os.path.join(emu_dir, cand)
            if os.path.isfile(path):
                return path
    for cand in _candidates(name):
        found = shutil.which(cand)
        if found:
            return found
    return None


def require(name):
    path = resolve(name)
    if not path:
        sys.exit(
            "error: {!r} not found — set FM1_EMU_DIR to the fm1-emu directory "
            "(see docs/emulator.md)".format(name)
        )
    return path


def _run(cmd, **kw):
    print("+ " + " ".join(cmd))
    return subprocess.run(cmd, **kw)


def _remove_if_exists(path):
    try:
        os.remove(path)
    except OSError:
        pass


def cmd_run(args):
    live = require("fm1-live")
    _run([live, "--fwsc", args.fwsc] + args.extra)


def cmd_test(args):
    if args.expect_sound and not args.wav:
        sys.exit("error: --expect-sound requires --wav (audio must be captured to assert on it)")
    emu = require("fm1-emu")
    cmd = [emu, "--fwsc", args.fwsc]
    if args.steps:
        cmd += ["--steps", str(args.steps)]
    elif args.ms:
        cmd += ["--ms", str(args.ms)]
    else:
        # --steps is an instruction count (~21 ms at the default 5M); use emulated
        # milliseconds so scripted key times actually fall within the run.
        cmd += ["--ms", "2000"]
    if args.keys:
        cmd += ["--keys", args.keys]
    for snap in args.snap or []:
        cmd += ["--snap", snap]
    if args.wav:
        cmd += ["--wav", args.wav]
    env = dict(os.environ)
    if args.strict:
        env["FM1_STRICT"] = "1"
    res = _run(cmd, env=env)
    if res.returncode != 0:
        sys.exit(res.returncode)
    # Assertions
    if args.expect_sound and args.wav:
        _assert_non_silent(args.wav)
    if args.wav and not os.path.isfile(args.wav):
        sys.exit("error: expected WAV output {!r} was not written".format(args.wav))
    print("emu-test: ok")


def _assert_non_silent(wav):
    """Fail if every audio sample is zero (or the file is empty/missing)."""
    if not os.path.isfile(wav) or os.path.getsize(wav) == 0:
        sys.exit("error: {!r} missing or empty (no audio captured)".format(wav))
    with wave.open(wav, "rb") as w:
        frames = w.readframes(w.getnframes())
        n, ch, width = w.getnframes(), w.getnchannels(), w.getsampwidth()
    if not any(b != 0 for b in frames):
        sys.exit("error: {!r} is silent".format(wav))
    print("  audio: non-silent ({:,} frames, {} ch, {} bit)".format(n, ch, width * 8))


def cmd_correlate(args):
    # Capture device audio by starting transport (PLAY) and dumping a WAV.
    emu = require("fm1-emu")
    wav = args.wav or (args.fwsc + ".emu.wav")
    cmd = [emu, "--fwsc", args.fwsc, "--keys", args.keys or "500:PLAY"]
    if args.steps:
        cmd += ["--steps", str(args.steps)]
    else:
        cmd += ["--ms", str(args.ms or 3000)]
    cmd += ["--wav", wav]
    _remove_if_exists(wav)  # a stale WAV from a prior run must not pass
    res = _run(cmd)
    if res.returncode != 0:
        sys.exit("error: emulator failed (exit {})".format(res.returncode))
    _assert_non_silent(wav)

    if not args.song:
        print("emu-correlate: captured {!r} (pass --song to correlate)".format(wav))
        return

    # Host reference WAV via the fixed-point renderer.
    render = os.path.join(os.path.dirname(__file__), "..", "render-bax")
    if os.name == "nt":
        render += ".exe"
    if not os.path.isfile(render):
        sys.exit("error: {!r} not found — run `make render-bax` first".format(render))
    host = wav + ".host.wav"
    _remove_if_exists(host)
    res = _run([render, args.song, host, str(args.rate)])
    if res.returncode != 0:
        sys.exit("error: host render failed (exit {})".format(res.returncode))
    if not os.path.isfile(host):
        sys.exit("error: host render did not produce {!r}".format(host))

    # Correlation (pure-python Pearson over the non-silent region).
    compare = os.path.join(os.path.dirname(__file__), "..", "compare_render.py")
    res = _run([sys.executable, compare, wav, host])
    if res.returncode != 0:
        sys.exit("error: correlation failed")


def cmd_version(_args):
    for name in ("fm1-emu", "fm1-live"):
        path = resolve(name)
        print("{:<9} {}".format(name, path or "(not found)"))
        if path:
            _run([path, "--version"])


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="command", required=True)

    r = sub.add_parser("run", help="interactive window")
    r.add_argument("--fwsc", required=True)
    r.add_argument("extra", nargs=argparse.REMAINDER, help="extra args for fm1-live")
    r.set_defaults(func=cmd_run)

    t = sub.add_parser("test", help="headless boot + scripted input + assertions")
    t.add_argument("--fwsc", required=True)
    t.add_argument("--keys", metavar="SCRIPT",
                   help="scripted input, e.g. '500:PLAY' (times in ms; see fm1-emu --help)")
    t.add_argument("--wav", help="capture audio to this path")
    t.add_argument("--snap", action="append", metavar="MS,MS",
                   help="LCD snapshot times (repeatable)")
    t.add_argument("--steps", type=int, help="stop after N instructions")
    t.add_argument("--ms", type=int, help="stop after N emulated ms")
    t.add_argument("--strict", action="store_true", help="FM1_STRICT=1")
    t.add_argument("--expect-sound", action="store_true", help="fail if the WAV is silent")
    t.set_defaults(func=cmd_test)

    c = sub.add_parser("correlate", help="device audio vs host renderer")
    c.add_argument("--fwsc", required=True)
    c.add_argument("--song", help=".bax fixture for the host reference")
    c.add_argument("--keys", help="override the default '500:PLAY'")
    c.add_argument("--wav", help="device WAV output path")
    c.add_argument("--steps", type=int, help="stop after N instructions")
    c.add_argument("--ms", type=int, help="stop after N emulated ms (default 3000)")
    c.add_argument("--rate", type=int, default=44100,
                   help="host render rate (the emulator WAV header is 44100 Hz)")
    c.set_defaults(func=cmd_correlate)

    v = sub.add_parser("version", help="show resolved binaries")
    v.set_defaults(func=cmd_version)

    args = p.parse_args(argv)
    args.func(args)


if __name__ == "__main__":
    main()
