# Hardware checklist — feature 016 instrument details

Results of the release gate for [`specs/complete/016-instrument-details/`](../../specs/complete/016-instrument-details/)
([spec.md](../../specs/complete/016-instrument-details/spec.md), issue
[#34](https://github.com/kadraman/beatbax-fm1/issues/34)). Do not tick a row without running it.
Host rows are verified; the **EMU** and **HW** rows (14–16) are signed PASS (2026-12-13).

What 016 changes: the Instrument page previews the **envelope** (pulse/noise) with a duty or width
rail and shows values only in the K strip, the header fits long names and right-aligns the voice,
Pulse 1 gains a live **SWEEP** (sweep) view on ENV (a stepped SWEEP ladder, with the title bar
reading `SWEEP`), wave samples are editable on the Instrument page (K1 + EDIT+CURSOR), wave
instruments get the **11 hUGETracker default waves** through a picker with a standard `REPLACE
WAVE?` confirmation, and **new instruments pick a type** (PULSE1/2/WAVE/NOISE). Because BeatBax
only renders the hardware envelope start as the pulse/noise level and only applies `length` to
noise, the Instrument page shows `LEVEL`/`PERIOD` (and noise-only `LENGTH`) instead of the dead
`VOLUME`/`LENGTH` knobs. `EDIT`+`K3` renames, `EDIT`+`K4` asks before deleting an unreferenced
instrument.

Image: `make build` (WSL) → `make package` (identity `FM-1_1001`).

| # | Check | Pass / Fail | Notes |
|---|--------|-------------|-------|
| 1 | `make test-composer` passes | PASS (host) | 5,832 checks at the 2026-12-13 re-run (5,844 at the 016 pass); oracle 46 songs, no warnings |
| 2 | Header fits a long name and keeps the voice label right-aligned | PASS (host) | `instrument-long-name.png`: `MELODY_HOLD_VERY..` + `PULSE1`, no overlap |
| 3 | Pulse/noise preview the envelope with a duty/width rail; K2 LEVEL + K3 PERIOD edit the envelope; values only in the K strip | PASS (host) | `instrument.png`, `instrument-noise.png`; region-hash checks |
| 4 | Wave Instrument page: K1 sample, EDIT+CURSOR moves the dim cursor, K2 wave vol, K3 picker, K4 unused | PASS (host) | `instrument-wave.png`; `test_page_knob` |
| 5 | No dead controls: pulse/wave K4, pulse/wave `length`, and pulse/noise `vol` are not offered (Mix level = envelope start) | PASS (host) | `LEVEL`/`PERIOD` labels; Noise K4 `LENGTH` (NR41) |
| 6 | Pulse 1 ENV `SEL` toggles ENVELOPE ↔ SWEEP; title becomes `SWEEP`; K1 TIME, K2 MODE, K3 SHIFT; edits live and notes audition | PASS (host) | `sweep-view.png`; sweep round-trip |
| 7 | Pulse 2/noise ENV: `SEL = DONE (BACK)`, CURSOR/PAGE `UNUSED HERE` | PASS (host) | `test_page_knob` |
| 8 | Wave bank has the 11 hUGETracker defaults; PICK WAVE lists them with a preview | PASS (host) | `dialog-pick-wave.png` |
| 9 | Choosing a different wave asks `REPLACE WAVE?`; same preset asks nothing; HOME keeps | PASS (host) | `test_page_knob` + `dialog-confirm-wave.png` |
| 10 | `NEW INSTRUMENT?` is a type picker (PULSE1/2/WAVE/NOISE) on CURSOR past the last or EDIT+SEL; PAGE clamps | PASS (host) | `dialog-new-instrument.png`; `test_composer` |
| 11 | `EDIT`+`K3` renames an instrument and its references; `EDIT`+`K4` asks before deleting; in-use is refused | PASS (host) | in-use refusal; `dialog-delete-instrument.png` |
| 12 | `docs/ui/controls-matrix.md` regenerates four Instrument and four ENV maps | PASS (host) | `make controls-matrix` |
| 13 | `make test` (host/render/coverage/compare), `make test-engine`, `make canvas-doc` pass | PASS (host) | engine golden untouched; 8/8 compare ≥ 0.95 |
| 14 | **EMU** Envelope/rail, SWEEP view, wave dim cursor, picker/type/delete cards are legible and scroll | PASS (EMU) | 2026-12-13: envelope + duty/width rail, `SWEEP` ladder, wave dim cursor and the picker/type/delete cards all legible and scrolling |
| 15 | **HW** Knob feel for SWEEP, the 11-item picker and the type picker; notes audition sweep edits; rename/delete; long-name header | PASS (HW) | 2026-12-13: knob feel right on the panel; sweep edits audition while notes sound; rename/delete and the long-name header confirmed |
| 16 | **HW** Audio callback `MAX` unchanged vs 013 (~1403 µs) while opening dialogs and paging waves | PASS (HW) | 2026-12-13: no `MAX` regression while opening dialogs and paging waves |

## Session log

- Date: 2026-12-12
- Host: Windows 11, `gcc (GCC) 15.2.0`, Python 3.14
- Commands: `make test-composer`, `make test-host`, `make test-render`, `make test-coverage`,
  `make test-compare`, engine units/golden, `make canvas-doc`, `make controls-matrix`, `make docs-pdf`
- Results: all host rows pass; EMU/HW rows not run in this session (signed 2026-12-13).

- Date: 2026-12-13
- Host: Windows 11, `gcc (GCC) 15.2.0`, Python 3.14
- Commands: `make test-composer`
- Results: 5,832 checks PASS; oracle 46 songs, no warnings. EMU/HW rows 14–16 signed PASS on the
  015/016 image (emulator + FM-1).
