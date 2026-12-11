# BeatBax FM-1 firmware

GPL-3.0-or-later application firmware for the M-VAVE FM-1. The device HAL is the **felucca-bsp** tree pinned from a Felucca commit (see [`FELUCCA_PIN`](FELUCCA_PIN)). Host song code must not link this tree — see [`../LICENSING.md`](../LICENSING.md).

## Feature 001 — platform bring-up

Diagnostic image under [`app/`](app/):

| Surface | Behaviour |
|---------|-----------|
| LCD | One diagnostic screen: `BEAT 001` title, colour bars, control grid |
| Controls | All 14 buttons, 27 note keys, 7 encoders, MASTER pot reflected on screen / LEDs |
| Tone | **PLAY** (matrix button id 12) toggles a fixed-point ~440 Hz square in the audio callback |
| USB | **MIDI only**. Product string `BeatBax FM-1`, manufacturer `BeatBax`. Package id `FM-1_1001` |
| Recovery | Two failed boots → UBOOT; hold **PLAY** at power-on → UBOOT (implemented); see [`../docs/hardware/recovery.md`](../docs/hardware/recovery.md) |

No CDC serial in this phase. No song model.

## Feature 004 — device player

`app/player.c` streams the embedded `grassland_dash.bax` fixture through the shared
fixed-point Game Boy renderer ([`host/render/gameboy/`](../host/render/gameboy/)) in the
audio callback. `app/gb_song_embed.h` is the **compiled song blob** (instruments, effects,
events, baked peak scale) produced at build time and committed to the tree.

The device has no `.bax` parser, no heap allocator, and no float in the render path; it
consumes the blob directly. PLAY toggles transport (stops at end); MASTER sets level.

> **Shipped (feature 004 complete).** `beatbax-fm1-004.bin` links the renderer call graph
> in `.ram_text` (SRAM, ~12.7 KB of the 24 KB budget) with a local `__udivdi3` in
> `app/div64.c` (the pi32 toolchain has no 64-bit division helper). On-device callback
> budget is 1409 µs (48.6% of the 2901 µs deadline). The hardware checklist is signed off
> in [`../docs/hardware/checklist-004.md`](../docs/hardware/checklist-004.md).

## Feature 009 — on-device song engine

The same C sources that parse, compile and write songs on the host
([`host/song/`](../host/song/), [`host/render/gameboy/`](../host/render/gameboy/)) build
for the device with `-DBAX_FREESTANDING`: the pi32 toolchain has no C library, so the
engine uses its own allocator (`bax_rt`, a fixed pool) and libc subset (`bax_libc`), and
[`app/compat/`](app/compat/) turns any stray `<stdio.h>`/`<stdlib.h>`/`<ctype.h>` include
into an error. Engine code runs from flash (XIP); it reaches the SRAM renderer through
`GB_FAR(...)` far calls and avoids 64-bit `/` and `%` (use `bax_udivmod64`).

```bash
sh check_engine.sh     # compile every engine source with pi32 clang; prints size and sizeof()s
sh build.sh selftest   # -> app/build/beatbax-fm1-selftest.bin
```

`app/engine_selftest.c` is a separate image (no audio) that parses an embedded song,
writes canonical text, compiles the blob, refuses a song that cannot fit its 64 KB pool,
repeats the run, and shows PASS/FAIL plus pool high-water and user-stack depth. PLAY
re-runs it. Expected values are generated on the host by `tools/gen-selftest-data.py`
into `app/engine_selftest_data.h`. See [`../docs/engine.md`](../docs/engine.md) and
[`../docs/hardware/checklist-009.md`](../docs/hardware/checklist-009.md) — **shipped
(feature 009 complete)**: self-test PASS on the FM-1.

## Feature 010 — production memory budget

The linker `RAM` region is extended from 96 KB to **432 KB** (`app/app.ld`, up to the user-stack
guard at `0x01C74000`), and the production engine pool is **224 KiB** (`BAX_POOL_BYTES`). This lets
the composer and the engine self-test load, compile and play real songs — including `grassland_dash`
(the composer's start song) and the largest tracked fixture `advanced_modifiers_demo` — within RAM.
The expansion transient `gb_ev_t` was slimmed (two 64-byte name buffers → resolved indices), cutting
the compile high-water ~37% with golden fingerprints byte-identical. The added SRAM span is
validated by [`../docs/hardware/checklist-010.md`](../docs/hardware/checklist-010.md).

## Feature 005 — graphical composer

`app/composer_app.c` is the hardware shell around the portable composer core in [`../host/composer/`](../host/composer/): it feeds buttons, encoders, note keys and the MASTER pot in as events, draws the screens through [`app/ui/gfx.c`](app/ui/gfx.c) (a dirty-run flush of a 24 x 20 character grid; no frame buffer), and compiles and streams the song with the feature 009 engine.

```bash
make build            # -> app/build/beatbax-fm1.bin
BAX_POOL_BYTES=229376 sh app/build.sh app   # change the engine pool (default 224 KiB, feature 010)
```

The audio callback is the only writer of the stream and of the audition note; the main loop raises `rt_busy` (callback outputs silence) before it recompiles or frees the blob. A new song starts empty; loading and saving is feature 006. See [`../docs/hardware/checklist-005.md`](../docs/hardware/checklist-005.md) — **the hardware rows are unrun** and most buttons are unidentified.

## Prerequisites

1. **Pinned HAL**
   ```bash
    git submodule update --init firmware/third_party/felucca-bsp
    git -C firmware/third_party/felucca-bsp checkout $(grep FELUCCA_BSP_COMMIT firmware/FELUCCA_PIN | cut -d= -f2)
   ```

    If the checkout SHA disagrees with [`FELUCCA_PIN`](FELUCCA_PIN), stop and reconcile before flashing.
2. **JieLi pi32 toolchain** (`JIELI_TOOLCHAIN`)

   Same family Felucca / felucca-bsp use: clang targeting `pi32v2`, plus `ld` and `objcopy`.
   - **Linux x86-64 / WSL2 / Docker:** follow [Felucca](https://github.com/hugelton/Felucca/blob/main/BUILDING.md) `BUILDING.md` (`tools/get_toolchain.sh` → `~/.jieli/toolchain`).
   - **Windows native:** set `JIELI_TOOLCHAIN` to the root that contains `pi32v2/bin/clang.exe` (or `clang`) and `common/bin/objcopy`. Git Bash or WSL is the supported way to run `app/build.sh` on Windows hosts.

    If `JIELI_TOOLCHAIN` is unset, the build script exits with an error (no silent fallback).

   **WSL tip:** building from `/mnt/c/...` with Git `core.autocrlf=true` rewrites `*.sh` to CRLF and dash fails with `set: Illegal option -`. Prefer a clone under the Linux filesystem (`~/repos/...`), or strip CRs once: `sed -i 's/\r$//' firmware/**/*.sh firmware/third_party/felucca-bsp/tools/*.sh`.
3. **Packaging / install (optional for compile-only)**
   - JieLi AC79 SDK via the BSP fetcher (preferred). The GitHub
     `Jieli-Tech/fw-AC79_AIoT_SDK` remote 404s; use **Gitee** (same pin
     `AC79NN_SDK_V1.2.1_2023-12-13` / `d179b448…`):

     ```bash
     rm -rf ~/.jieli/ac79-sdk   # if a failed fetch left an empty tree
     SDK_URL=https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git \
       sh firmware/third_party/felucca-bsp/tools/get_sdk.sh
     export AC79_SDK="$HOME/.jieli/ac79-sdk"
     ```

     Do **not** point `AC79_SDK` at an empty directory — `fm1pkg` needs
     `cpu/wl82/tools/uboot.boot` from that checkout.
   - Python 3 with `mido` and `python-rtmidi` for `fm1_install.py`
   - Update loader from `firmware/app/build_loader.sh` → `build/ota.bin`

## Build

```bash
export JIELI_TOOLCHAIN=~/.jieli/toolchain   # or your Windows/WSL path
cd firmware/app
sh build.sh                # product image (`app`, the graphical composer)
# -> firmware/app/build/beatbax-fm1.bin
sh build.sh player         # 004 device player    -> beatbax-fm1-player.bin
sh build.sh selftest       # 009 engine self-test -> beatbax-fm1-selftest.bin
sh build_loader.sh
# -> firmware/app/build/ota.bin
```

`composer` is accepted as an alias for `app`, so older notes and checklists still run.

### Callback-budget debug build (checklist row 11)

To read the on-device audio-callback cost directly on the panel, build with
`GB_DEBUG_CAPTURE=1`:

```bash
cd firmware/app
GB_DEBUG_CAPTURE=1 sh build.sh player
```

The player screen then shows a `MAX … US` line: the worst-case `player_fill` time
across the whole song, in microseconds (24 ticks/µs). The budget is **2901 µs**
(half a 256-frame block). Record the steady-state `MAX` value after a full pass.
The normal build (`sh build.sh player`) omits this readout.

## Package and install

`make package` (`-player` / `-selftest` for the diagnostic images) builds the update loader from the felucca-bsp
source and packages with it — the reproducible path the emulator CI uses. For flashing real
hardware, prefer Felucca 1.7.0’s known-good `ota.bin` (validated; our wrapped loader has
not been validated on hardware yet):

```bash
export AC79_SDK="$HOME/.jieli/ac79-sdk"
# ota lives at app/known-good/felucca-ota.bin (from felucca-1.7.0.fwsc)
python3 pack_with_felucca_ota.py \
  build/beatbax-fm1.bin build/beatbax-fm1.fwsc --product FM-1_1001
```

Upload `build/beatbax-fm1.fwsc` with **M-Flasher**. On a first install from
stock, let M-Flasher install the bootloader (m-bootloader) too; it adds recovery
by holding **REC** on reboot. See [`../docs/hardware/recovery.md`](../docs/hardware/recovery.md).
Expect USB product `BeatBax FM-1`. The two diagnostic images package the same way —
`make package-player` (engine-free player; the emulator audio baseline) and
`make package-selftest` (engine PASS/FAIL with pool, stack and RAM measurements).

Optional (unvalidated): build our loader with `sh build_loader.sh` and package
with `fm1pkg.py` + `build/ota.bin` as in felucca-bsp’s README.

**Back up** projects from any other firmware before switching. Formats do not migrate. See [`../docs/hardware/recovery.md`](../docs/hardware/recovery.md).

### USB identity (host)

After install, the device enumerates as USB MIDI:

| Field | Value |
|-------|-------|
| Manufacturer | `BeatBax` |
| Product | `BeatBax FM-1` |
| Package / OTA id | `FM-1_1001` |

Verify from the host with `tools/check-usb-midi.py`: it lists
the MIDI ports via `mido` when available, else falls back to Windows Plug-and-Play,
and exits non-zero if `BeatBax FM-1` is absent.

## Tone and audio rules

- The audio callback (`fm1_alnk0_irq` → `player_fill`) renders one half of a 128-frame
  stereo block from the compiled song blob, then applies the MASTER Q15 gain.
- The callback does **not** erase flash, draw the LCD, or wait on USB (T021).
- Measure callback cost on hardware before calling the phase complete (checklist row 11).
- For an on-device callback-budget readout, build with `GB_DEBUG_CAPTURE=1` and read the
  `MAX … US` line on the player screen (see below).

## Emulator testing

Boot the packaged `.fwsc` in [fm1-emu](https://github.com/joakimeriksson/fm1-emu) before flashing — see [`../docs/emulator.md`](../docs/emulator.md). The pre-flash gate does not replace the hardware checklist.

## License

- `app/` — GPL-3.0-or-later (this project)
- `third_party/felucca-bsp/` — MPL-2.0 (upstream); see its `LICENSING.md`
- Combined flashed image that includes the BSP is a GPL work; distribute corresponding source with releases
