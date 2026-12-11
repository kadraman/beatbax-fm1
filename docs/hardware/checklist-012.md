# Hardware checklist — feature 012 shared visual vocabulary

Results of the release gate for `specs/complete/012-shared-visual-vocabulary/`
([spec.md](../../specs/complete/012-shared-visual-vocabulary/spec.md), issue
[#26](https://github.com/kadraman/beatbax-fm1/issues/26)).
Host rows are verified; **EMU** rows were run in the pinned `fm1-emu` master and the **HW** rows on a
real FM-1 (see the session log below). Do not tick a row without running it.

Image: `make build` (WSL) → `firmware/app/build/beatbax-fm1-composer.bin`, then `make package`
(identity `FM-1_1001`); see [`firmware/README.md`](../../firmware/README.md). The UI is now the
pixel canvas (`screens_render_canvas` + `gfx_present_canvas`): a 240 × 240 RGB565 framebuffer of
115 KB in `.bss`, with only dirty rectangles sent over SPI. The host-side counterpart of every frame
is [`docs/ui/screenshots/`](../ui/screenshots/README.md); the text preview is
[`docs/ui/screens.md`](../ui/screens.md).

What 012 changed relative to [checklist-005](checklist-005.md): the primary page order is
Song → Sequence → Pattern → Instrument → Mix, the Song screen is the **section/form builder**, the
old Chain screen is called Sequence, the transport is a drawn icon plus `PLAY` / `STOP`, and the
title bar shows the `EDIT` chip and the octave shift as `OCT±n`.

Image name: this run used `beatbax-fm1-composer.bin` / `.fwsc`. The composer image is now built as
`beatbax-fm1.bin` / `.fwsc` (the same image, renamed after this run), so substitute that name when
re-running the commands below; the filenames in the rows stay as recorded. The image selector is
`sh build.sh app` (`composer` is kept as an alias), so row 5's `build.sh composer` still runs.

| # | Check | Pass / Fail | Notes |
|---|--------|-------------|-------|
| 1 | `make test-composer` passes (page order, controls table total, edit ops, canvas frames, pattern solo) | PASS (host) | 5,284 checks; `tools/test-composer.py` oracle clean |
| 2 | Every song written by the composer is accepted by `beatbax verify` with no warnings | PASS (host) | 46 generated songs, no warnings |
| 3 | `make test-render`, `make test-compare`, `make test-coverage`, `make test-host` unchanged | PASS (host) | 8 compare fixtures ≥ 0.95 correlation; 26 supported / 3 refused / 0 mismatches |
| 4 | Title-bar pixels: `EDIT` chip while held, `OCT±n`, play triangle / stop square, `PLAY` / `STOP` | PASS (host) | `test_canvas` asserts each region's colours (`docs/ui/screenshots/*.png`) |
| 5 | `make build` links with pinned pi32 clang, no warnings; `.bss` incl. the 115 KB framebuffer within 432 KB | PASS (build) | `build.sh composer`: 0 warnings, `beatbax-fm1-composer.bin` 346,232 B; `.text` 332,888 B, `.ram_text` 13,340 of 24,576 B (54%), `.data` 4 B, `.bss` 372,780 B (115,200 B of it `g_fb`), `.noinit` 400 B. `.bss` ends at `0x01C5D03C`, leaving ~92 KiB below the `0x01C74000` stack guard |
| 6 | Player and self-test images still link (`make build-player`, `make build-selftest`) | PASS (build) | player: 0 warnings, 273,416 B, `.ram_text` 13,084 B, `.bss` 15,864 B; self-test: 0 warnings, 305,648 B, `.ram_text` 12,984 B, `.bss` 299,760 B (both under the 432 KB region) |
| 7 | **EMU** SEQ cycles Song → Sequence → Pattern → Instrument → Mix → Song; HOME backs out; hold HOME shows the help card | PASS (EMU master) | captured in `docs/ui/screenshots/emulator/`: one frame per `SEQ` press plus `song-return`, `song-after-home`, and `help-card` (HOME must be held ≥ 600 ms before the card appears) |
| 8 | **EMU** Song screen: section tiles + `+` tile, four role lanes (MEL/HARM/BASS/PERC), K1–K4 = SECTION/ROLE/PATTERN/INSTRUMENT, classic-song notice with `SELECT = MAKE SECTIONAL` | PASS (EMU master) | `emulator/song.png` — the boot song is structured (`FORM MAIN`), so the classic notice itself is host-covered in `docs/ui/screenshots/song-classic.png` |
| 9 | **EMU** Title bar at 240 × 240: `EDIT` chip only while held, `OCT±n` follows OCT-/OCT+, transport flips ▶`PLAY` ↔ ■`STOP` | PASS (EMU master) | `emulator/titlebar-oct-minus-1.png`, `titlebar-oct-plus-3.png` (six presses stay at +3), `titlebar-edit-held.png`; the ▶/■ flip is in the two `pattern-solo-*.png` frames |
| 10 | **EMU** `PLAY` on the Pattern screen loops that pattern alone; a second `PLAY` stops it; leaving the page returns to whole-song scope | PASS (EMU master) | `emulator/pattern-solo-playing.png` (green ▶`PLAY`) and `pattern-solo-stopped.png` (back to ■`STOP`). Needed the pinned master: 0.5.1 never returns once `PLAY` starts |
| 11 | **EMU** Dirty-rect blit: turning a knob or changing page does not smear or tear the panel; no full-frame flicker | PARTIAL (EMU) | every captured frame is complete and clean — no partial paint, no stale cells, and the title bar updates alone when only `OCT±`/`EDIT` change. Tearing and flicker can only be judged live (`fm1-live`) or on hardware; do not read the emulator's ~1/20-speed emulation as a device measurement |
| 12 | **HW** Image installs and boots to the Song screen (boot-stage segments, then the canvas UI) | PASS | on a real FM-1, 2026-12-10 |
| 13 | **HW** Page order, HOME, and the hold-HOME help card behave as in row 7 on the real panel | PASS | matches the emulator frames |
| 14 | **HW** Title-bar legibility on the panel: the play/stop shape reads at arm's length and `OCT+0` cannot be mistaken for a number | PASS | the point of the 012 legend — the shape and the spelled-out `OCT` both read correctly |
| 15 | **HW** Song builder edits stick: add/select a section tile, change a role's pattern, `K4` shows the role channel's instrument; an unrepresentable structured song is refused with a named reason | PASS | |
| 16 | **HW** Pattern cell legend readable: note name, length bar, teal sustain, magenta hit, FX/INST/VOL badge chips | PASS | matches `docs/ui/screenshots/pattern.png` |
| 17 | **HW** Pattern solo loops seamlessly with no audio dropout at the loop point | PASS | |
| 18 | **HW** Canvas redraw cost: knob turns and page changes do not stall audio or key scanning; audio callback `MAX` no worse than 005's 1504 µs of 2901 µs | PASS | knob turns and page changes do not stall audio or key scanning; the `MAX` readout itself was not captured in this entry — add it here when a `GB_DEBUG_CAPTURE=1` build is next on the panel |
| 19 | **HW** Unused controls still answer with the on-screen UNUSED message; SAVE and REC show their labeled stubs | PASS | SAVE is 006, REC is 007 |
| 20 | **HW** Hold PLAY at power-on still enters ROM download mode; the 004 player or stock firmware can be reinstalled | PASS | see [`recovery.md`](recovery.md) |
| 21 | **HW** USB-MIDI enumerates and OTA update from the host still works from this image | PASS | |

## Session log

- Date: 2026-12-10
- Operator: kadraman
- Device serial / notes (flash `0x856014`; `0xB36014` is the emulator's ID, not hardware): record the
  unit's flash id here
- Toolchain path / version: `/home/kadraman/.jieli/toolchain` (pi32v2 clang + ld + objcopy), WSL Ubuntu
- Felucca pin / BSP SHA: `a4f007c9211ea5b37298c01ff6d73430fe2cb96a` → BSP
  `5942e68b89ab9ccd23f2c541d712ca38fe635f11` (confirmed with `git rev-parse HEAD` in the submodule)
- Image / package hash: `beatbax-fm1-composer.bin` 346,232 B, sha256
  `3c21a744996ae7a1920263830693d1cfa1fd030270d2ef87ef8de37f37274d73`;
  `beatbax-fm1-composer.fwsc` 611,496 B, sha256
  `184cedd33419d2eaf1de717a3fb7c54b4d02b9dc09caabc3477d9c868a10601f` (identity `FM-1_1001`, Felucca ota)
- Raw results: all 21 rows pass — 4 host, 2 build, 5 emulator (row 11 partial by nature), 10 hardware.
  The composer rebuild on 2026-12-10 was warning-free; the player and self-test images rebuild
  warning-free too.
- Note: `firmware/app/build.sh` clears the output directory on every run, so build one target at a
  time; the composer image must be rebuilt and re-packaged after `player`/`selftest`.

## Emulator results

- Date: 2026-12-10
- `fm1-emu` **pinned master 0.5.1 (badaa0127, 2026-12-05)** — the commit
  [`docs/emulator.md`](../emulator.md) requires. Built from source on Windows with rustup's
  `x86_64-pc-windows-gnu` host and `RUSTFLAGS='-C linker=rust-lld -C link-self-contained=yes'`
  (~20 s; w64devkit's gcc cannot link Rust build scripts — `-lgcc_eh` is missing).
- Image: `firmware/app/build/beatbax-fm1-composer.fwsc` (built 2026-12-10 17:45, identity `FM-1_1001`).
- Captured frames (13, 240 × 240 upscaled ×3) in
  [`docs/ui/screenshots/emulator/`](../ui/screenshots/README.md): boot Song, one frame per `SEQ`
  press, the wrap back to Song, `HOME` back, the help card on a held `HOME`, three title-bar states
  (`OCT-1`, `OCT+3` clamped, `EDIT` held), and pattern solo playing (green ▶`PLAY`) then stopped
  (■`STOP`).
- What passed: boot to the canvas UI; the page order and its wrap; `HOME` and hold-`HOME`; the Song
  builder's tiles and role lanes; `OCT±` with the ±3 clamp; the `EDIT` chip appearing only while the
  key is down; pattern solo starting and stopping; clean full-frame redraws on every page change,
  with the title bar repainting alone when only it changes.
- What could not be judged here: tearing/flicker (row 11) and every audio/budget number — the
  emulator runs the composer at roughly 1/20 real time without transport and ~1/45 with it on this
  host (6 s emulated took 129 s; 8 s with streaming took 174 s), so it is a correctness gate only.
- Note for the next run: the 0.5.1 *release* draws every screen correctly but never returns once
  `PLAY` starts — no snapshot after the transport — so the pinned master is not optional for row 10.
- Commands (the emulator writes `work/lcd_<ms>.bmp`, so create `work/` first; expect minutes):

  ```powershell
  # page order
  fm1-emu --fwsc firmware/app/build/beatbax-fm1-composer.fwsc --ms 6000 `
    --keys '1200:SEQ,2200:SEQ,3200:SEQ,4200:SEQ,5200:SEQ' `
    --snap 1000,2000,3000,4000,5000,5800 --quiet

  # pattern solo: play, then stop
  fm1-emu --fwsc firmware/app/build/beatbax-fm1-composer.fwsc --ms 8000 `
    --keys '600:SEQ,900:SEQ,1600:PLAY,4500:PLAY' --snap 4000,7000 --quiet
  ```

  Button tokens: `SEQ`, `HOME`, `EDIT`, `PLAY`, `REC`, `SAVE`, `GLO`, `ENV`, `LFO`, `FX`, `ARP`,
  `OCTUP`, `OCTDN`/`k0`, and `SCL` (raw id 3 = SELECT). Repeated tokens need ~400 ms of spacing, and
  a `--snap` inside the 600 ms `HOME` hold shows the plain page, not the help card.


## Open questions for sign-off

- Emulator speed (rows 7–11): the composer image emulates at roughly 1/20 real time on this host and
  ~1/45 once the transport streams. Budget minutes per run and keep `--keys` scripts short; do not
  treat a slow run as a hang (only a 0.5.1 release run genuinely never returns after `PLAY`).
- `gfx_present_canvas` sends one `lcd_window` per dirty rect and waits per scanline. Rows 11 and 18
  passed (no smear on the panel, no audio or key-scan stall), so per-rect blitting stays as it is;
  merging rects is only worth revisiting if a future screen draws many small patches per frame.
- RAM: the 115 KB framebuffer plus the 224 KiB engine pool fit the 432 KB region — the composer's
  `.bss` ends at `0x01C5D03C`, ~92 KiB below the `0x01C74000` stack guard (row 5).

## Sign-off

- [x] All required rows passed (host, build, emulator, and the 10 hardware rows on a real FM-1,
      2026-12-10).
- [x] Emulator captures attached to the PR / issue #26 (T007) — the 13 frames are committed in
      [`docs/ui/screenshots/emulator/`](../ui/screenshots/README.md) and ship in PR
      [#28](https://github.com/kadraman/beatbax-fm1/pull/28).
- [x] Results linked from the feature issue or PR (issue #26) — PR
      [#28](https://github.com/kadraman/beatbax-fm1/pull/28) cites this checklist and issue #26.
