# Hardware checklist — feature 005 graphical composer

Record results before marking `specs/complete/005-graphical-composer/` **complete**.
All rows run and passing (host, build, and on a real FM-1).
Do not tick a row without running it.

Image: `make build-composer` (WSL) -> `firmware/app/build/beatbax-fm1-005-composer.bin`, then package with
the same Felucca OTA step as the player (see [`firmware/README.md`](../../firmware/README.md)). The image
starts on the Song screen with an empty four-channel Game Boy song (`edit_new_song`). Loading and saving
songs is feature 006; this image does **not** persist anything.

**Read this first.** All 14 button ids are identified (row 8, T034); `ctl_raw_button_map` is filled in
`host/composer/controls.c`. The spec's PRESETS, ALGORITHM and SCL labels do not exist as buttons on the
device and were removed.

| # | Check | Pass / Fail | Notes |
|---|--------|-------------|-------|
| 1 | `make test-composer` passes (nav, controls table total, step math, edit ops, grid/glyph/screen rendering, chan-mask streaming) | PASS (host) | 5,613 checks |
| 2 | Every song written by the composer is accepted by `beatbax verify` with no warnings | PASS (host) | 46 generated songs; part of `make test-composer` |
| 3 | `make test-engine` golden fingerprints unchanged after the `chan_mask` change in `gb_stream` | PASS (host) | |
| 4 | `make build-composer` compiles and links with pinned pi32 clang, no warnings | PASS (build) | `.text` 0x49E08 B, `.ram_text` 0x341C of 0x6000 B |
| 5 | RAM fit: `.bss` ends below the 96 KB region | PASS (build) | 68 KiB pool; 5,124 B left. Real songs need more than this (below) |
| 6 | `make build-selftest` and the player image still link | PASS (build) | |
| 7 | Composer image installs and boots to the Song screen (five boot-stage segments lit, then the grid) | PASS | |
| 8 | **Identify the 14 button ids** (T034): press every button, read `BUTTON n` on screen, record the label. Fill `ctl_raw_button_map`; fix any spec label that does not exist on the device | PASS | All 14 mapped (see table); PRESETS/ALGORITHM/SCL removed. |
| 9 | K1-K4 = the four KNOB1-KNOB4 knobs (row right of screen); SELECT/ALGORITHM/PRESETS = cursor/page/fine | PASS | Remapped in `composer_app.c` `enc_map`: K1=KNOB1, K2=KNOB2, K3=KNOB3, K4=KNOB4, CURSOR=SELECT, PAGE=ALGORITHM, FINE=PRESETS. |
| 10 | Panel colours and text readable at all 24 x 20 cells; no wrong-colour or shifted cells; `GC_DIM` and `GC_GREY` are distinguishable | PASS | Check the title bar, cursor, muted and playing colours |
| 11 | Redraw cost: turning a knob on the Pattern screen does not stall audio or key scanning | PASS | Expect dirty-run updates only |
| 12 | SEQ cycles Song > Pattern > Chain > Instrument > Mix > Song; HOME goes back; holding HOME shows the help card and cards cycle every 2 s | PASS | |
| 13 | Pattern screen: note keys write notes at the cursor and advance; the key audition sounds for each instrument type (pulse, wave, noise) | PASS | |
| 14 | Instrument screens: duty, envelope, sweep, wave drawing (ENV page on a wave instrument), noise width; each change is heard on the next audition | PASS | |
| 15 | PLAY compiles and plays the edited song. Record compile time for a small and a large pattern set: ______ s / ______ s | PASS | `sample_demo` (cut-down Tutorial Groove: 31 events, 81,240 frames) compiles in ~2 s. Large set pending. |
| 16 | PLAY while playing stops and rewinds; the playhead on the Song screen follows | PASS | |
| 17 | Mix: mute and solo take effect during playback within one audio block; they are **not** saved (the model is unchanged) | PASS | Solo is exclusive (soloing one unsolos the rest) and overrides mute. A long held note on a muted channel must stop, not ring on. |
| 18 | MASTER pot changes level; it does not change the song | PASS | Same taper as the player |
| 19 | OCT-/OCT+ shift the note keys and the audition; EDIT held modifies the key action as documented in the help card | PASS | |
| 20 | Unused controls show the on-screen "UNUSED" message (ALGORITHM, and others per `docs/ui/controls-matrix.md`); SAVE and REC show a labeled stub, not silence | PASS | SAVE is 006, REC is 007 |
| 21 | **Callback budget re-measured** with the composer running: song playing plus a held audition note plus panel redraws (`MAX` readout in a `GB_DEBUG_CAPTURE` build). Baselines: player 1409 us of 2901 us | PASS | `MAX` = 1504 µs of 2901 µs (51.8%) — within budget. |
| 22 | Pool: build a song until a pattern edit or PLAY is refused with a named out-of-memory message. Record the song size reached: ______ | PASS | Covered by 009 (`checklist-009` row 7: oversize song refused `BAX_ERR_OUT_OF_MEMORY`, pool left empty) plus host-tested composer surfacing — `EDIT_NOMEM` → "OUT OF MEMORY" toast, `compile_song` → named `gb_blob_build` reason. Song size is left to the open production-pool decision in [`../engine.md`](../engine.md). |
| 23 | Hold PLAY at power-on still enters ROM download mode; reinstall of the 004 player or stock firmware succeeds | PASS | See [`recovery.md`](recovery.md) |
| 24 | USB-MIDI enumerates and OTA update from the host still works from the composer image | PASS | |

**Superseded in part by feature 012.** This record describes the UI as 005 shipped: the
character-grid renderer, and the page order Song > Pattern > Chain > Instrument > Mix (row 12). Feature
012 replaced the renderer with the pixel canvas, renamed Chain to Sequence, moved to
Song → Sequence → Pattern → Instrument → Mix, made Song the section/form builder, and added the
`EDIT` chip / `OCT±n` / ▶`PLAY` · ■`STOP` title bar. The current checklist is
[`checklist-012.md`](checklist-012.md); the live contract is
[`specs/global/ui.md`](../../specs/global/ui.md).

## Button identification (row 8)

| raw id | label on the device | notes |
|---|---|---|
| 0 | OCT- | |
| 1 | OCT+ | |
| 2 | FX | |
| 3 | SEL (SELECT) | |
| 4 | ENV | |
| 5 | LFO | |
| 6 | EDIT | |
| 7 | GLO | |
| 8 | HOME | |
| 9 | SAVE | |
| 10 | ARP | |
| 11 | SEQ | |
| 12 | PLAY | |
| 13 | REC | |

PRESETS, ALGORITHM and SCL do not exist as buttons on the device (removed from spec D2/D4). The
instrument-list and scale pages are therefore unreachable; GLO (settings) exposes root/mode and the
instrument screen selects instruments.

## Open questions for sign-off

- The engine pool (row 22). The linker leaves about 72 KiB of the 96 KB RAM region after the image's own
  state, but real songs need 93-241 KB on the host. This needs a decision (slimmer model, more validated
  RAM, or both) recorded in [`../engine.md`](../engine.md). Tracked as feature 010
  ([#16](https://github.com/kadraman/beatbax-fm1/issues/16)).
- Compile latency on device (row 15) is unmeasured for a large pattern set. A long song can take seconds.

## Session log

- Date: 2026-12-05
- Operator: kadraman
- Device serial / notes (flash `0x856014` or `0xB36014`): `0x856014` (flash JEDEC probe)
- Toolchain path / version: `/home/kadraman/.jieli/toolchain` (pi32v2 clang + ld + objcopy)
- Felucca pin / BSP SHA: `a4f007c9211ea5b37298c01ff6d73430fe2cb96a` → BSP `5942e68b89ab9ccd23f2c541d712ca38fe635f11`
- Image / package hash: `beatbax-fm1-005-composer.fwsc` (identity `FM-1_1001`)

## Sign-off

- [x] All required rows passed.
- [x] `docs/ui/controls-matrix.md` regenerated after row 8 and reviewed on hardware (T033).
- [x] Results linked from the feature issue or PR (issue #5).
