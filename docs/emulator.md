# FM-1 emulator testing

We use [fm1-emu](https://github.com/joakimeriksson/fm1-emu) (MIT) to run our firmware **unchanged**
on a host, before flashing a real FM-1. It emulates the JieLi AC791N (pi32v2) CPU, the 240×240 LCD,
the button/key/encoder panel, the audio codec, and the MIDI UART, and loads the same `.fwsc` update
package we install on hardware.

> **This is a pre-hardware gate, not a replacement for the hardware checklist.** Constitution VII
> still requires a real FM-1 checklist before a flashing release. Emulator numbers are *relative*:
> the feature 004 callback measured **672 µs in the emulator vs 1409 µs on hardware** (real flash XIP
> latency is ~2×). Use it to catch regressions and to iterate on UI/audio quickly; do not sign off on
> audio-budget or memory claims from it alone.

## Required version: `master`, not the 0.5.1 release

The 0.5.1 release does **not** boot our firmware. Our pinned Felucca BSP's `delay_ms_fed`
busy-waits on a 24 MHz counter at MMIO `0x10804`, which 0.5.1 leaves at zero — so the first
LCD-init delay never completes and the image hangs before `main`. `master` models this counter
(verified via the browser build at https://joakimeriksson.github.io/fm1-emu/).

Use a `master` build. Quickest check: open your `.fwsc` in the browser emulator. To build the
batch runner locally:

```bash
git clone https://github.com/joakimeriksson/fm1-emu
cd fm1-emu && git checkout badaa012777a7d395c7af4a254abedffe622556c
cargo build --release -p fm1-emu   # -> target/release/fm1-emu
```

The CI pins commit `badaa012…`; bump it when fm1-emu's timer model changes.

## Tool location (flexible)

The driver (`tools/emulator/run_emu.py`) finds the binaries via, in order:

1. `FM1_EMU_DIR` — a directory containing `fm1-emu` and `fm1-live` (with or without `.exe`).
2. `PATH` — `shutil.which`.

```bash
# Windows (native):   FM1_EMU_DIR=C:\Tools\fm1-emu
# WSL/Linux:          FM1_EMU_DIR=/mnt/c/Tools/fm1-emu   (Windows binaries)
#                     FM1_EMU_DIR=~/.local/bin           (Linux build)
export FM1_EMU_DIR=/path/to/fm1-emu
```

fm1-emu is **not** Windows-only: releases exist for macOS (Apple silicon + Intel), Linux
(ARM64 + x86-64), and Windows (x86-64). Only our *build* (the JieLi pi32 toolchain) is
Windows/WSL-only. (`--remote`, the live JSON-RPC control, is on `master`.)

## Prerequisites

A packaged firmware image (the emulator loads `.fwsc`, not the raw `.bin`):

```bash
make build               # -> firmware/app/build/beatbax-fm1-composer.bin
python3 firmware/app/pack_with_felucca_ota.py \
  firmware/app/build/beatbax-fm1-composer.bin \
  firmware/app/build/beatbax-fm1-composer.fwsc --product FM-1_1001
```

## Workflows

```bash
make emu-run          # interactive: open the firmware in a window (fm1-live)
make emu-test         # headless: boot and capture WAV/LCD (driver: keys + assertions)
make emu-correlate    # capture device audio and correlate it against the host renderer
```

The driver subcommands:

```bash
python3 tools/emulator/run_emu.py run --fwsc <pkg.fwsc>            # interactive window
python3 tools/emulator/run_emu.py test --fwsc <pkg.fwsc> \
    --keys '500:PLAY' --wav out.wav --snap 500,1500 --expect-sound  # batch + assertions
python3 tools/emulator/run_emu.py correlate --fwsc <pkg.fwsc> \
    --song songs/gameboy/grassland_dash.bax                        # audio vs host renderer
```

## The batch runner (`fm1-emu`)

`fm1-emu` runs the firmware to a step/ms limit and writes outputs, which is what our tests assert on:

- `--fwsc FIRMWARE.fwsc | --bin APP.bin` — what to run.
- `--keys '500:PLAY,800:enc0:+3'` — scripted input; each item is `TIME:ACTION` where TIME is
  milliseconds and ACTION is a button name (`PLAY`, `GLO`, …), a note key, `encN:+clicks`,
  `pot:VALUE`, or `midi:HEXBYTES` (see `fm1-emu --help` for the full token list).
- `--wav OUT.wav` — captured audio (s16le, device rate).
- `--snap MS,MS` — LCD snapshots (BMP) at the given times (`work/lcd_MS.bmp`).
- `--dump ADDR N` — memory dump at the end.
- `--steps N` / `--ms MS` — when to stop. `--steps` counts instructions (≈21 ms at the default 5M),
  so for time-based key scripts use `--ms` (emulated milliseconds); the driver defaults to `--ms`.
- `--flaky-core1 RATE` — simulate a flaky second core (test single-core fallback).
- `FM1_STRICT=1` — realistic timing (misaligned-access faults, measured per-instruction cycles).

`fm1-live` adds `--shot MS`, `--record DIR`, `--bench MS` with `FM1_BENCH_KEYS`/`FM1_BENCH_WAV`,
and (newer builds) `--remote PORT --headless` for live JSON-RPC control.

## Caveats

- **Use the pinned `master`, not the 0.5.1 release, for anything with transport.** The 2026-11-14
  0.5.1 release boots the composer and draws every screen, but once `PLAY` starts the run never
  terminates and no snapshot is written after the transport. The pinned master runs it: feature 012's
  LCD captures, including pattern solo, come from `badaa0127`.
- **Emulation is slow.** On this class of host the composer image emulates at roughly 1/20 real time,
  and ~1/45 once the transport streams (6 s emulated ≈ 129 s; 8 s with audio ≈ 174 s). Budget minutes
  per run, keep `--keys` scripts short, and do not diagnose a hang from a 30 s wait.
- **Building master on Windows without Visual Studio.** rustup's `x86_64-pc-windows-gnu` host works,
  but a mingw gcc on `PATH` (w64devkit here) fails to link Rust build scripts — `cannot find
  -lgcc_eh`. Link with rust's own lld and its self-contained mingw libs instead:

  ```powershell
  rustup-init -y --profile minimal --default-host x86_64-pc-windows-gnu --default-toolchain stable
  $env:RUSTFLAGS = '-C linker=rust-lld -C link-self-contained=yes'
  cargo build --release -p fm1-emu      # ~20 s -> target\release\fm1-emu.exe
  ```
- **Button id/name mismatch.** The emulator labels raw id 3 as `SCL` in its docs; our verified
  hardware map (checklist-005) is id 3 = **SELECT**. Address controls by id where possible, and
  re-check names against your emulator version before scripting.
- **RAM size.** `fm1-emu --ram` defaults to 1 MiB; the real part has ~512 KB. For memory-budget
  tests set `--ram 524288`.
- **Audio rate.** `fm1-emu --wav` writes a **44100 Hz** stereo WAV header (not the device's 44118 Hz);
  confirm and resample to a common rate before correlating (see `tools/run-compare.py`).
- **Do not bind `--remote` to 0.0.0.0** — it has no authentication.

## Reference

- [fm1-emu](https://github.com/joakimeriksson/fm1-emu) — full CLI and JSON-RPC reference.
