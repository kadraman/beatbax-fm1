# Hardware checklist — feature 014 PAGE knob coverage

Results of the release gate for [`specs/features/014-page-knob-coverage/`](../../specs/features/014-page-knob-coverage/)
([spec.md](../../specs/features/014-page-knob-coverage/spec.md), issue
[#31](https://github.com/kadraman/beatbax-fm1/issues/31)). Do not tick a row without running it.
Host rows are verified; **EMU** and **HW** rows are unrun.

What 014 changes: the **ALGORITHM** (`PAGE`) knob now has a job on the two remaining pages whose data
is longer than the screen — the **instrument list** (jump 8, clamped) and the **wave editor**
(jump one 16-sample window, 0–15 ↔ 16–31). A pulse/noise envelope page has no wave to page and says
so. Labels come from `host/composer/controls.c` like every other page, so the strip, help card and
`docs/ui/controls-matrix.md` stay in sync.

Image: `make build` (WSL) → `firmware/app/build/beatbax-fm1.bin`, then `make package`
(identity `FM-1_1001`); see [`firmware/README.md`](../../firmware/README.md).

| # | Check | Pass / Fail | Notes |
|---|--------|-------------|-------|
| 1 | `make test-composer` passes with the PAGE tests | PASS (host) | 5,408 checks; oracle 46 songs, no warnings |
| 2 | `make test` unchanged | PASS (host) | engine: 38 fixtures × 3 modes match `golden.txt`; 8 compare fixtures ≥ 0.95 |
| 3 | Instrument page: `PAGE` +1 on a 10-instrument song selects index 8, +1 clamps at 9, -1 returns to 1 | PASS (host) | `test_page_knob` |
| 4 | Instrument page on a 4-instrument song: `PAGE` clamps at 0/3 and does **not** say "unused" | PASS (host) | `test_page_knob` |
| 5 | Wave editor: `PAGE` +1 → cursor 16 / window 16; +1 at 31 clamps; -1 → cursor 15 / window 0 | PASS (host) | `test_page_knob` |
| 6 | Pulse envelope page: `PAGE` answers `PAGE: WAVE INSTRUMENT ONLY` and moves nothing | PASS (host) | `test_page_knob` |
| 7 | `docs/ui/controls-matrix.md` regenerates: `PAGE OF 8 INSTRUMENTS` (Instrument) and `PAGE OF 16 SAMPLES` (Envelope) | PASS (host) | `make controls-matrix` |
| 8 | **EMU** Both pages page on the packaged image; the wave window visibly scrolls | FAIL (EMU) | user pass 2026-12-11: "page still changes instrument". See the 015 analysis: the instrument page jumps 8 (a clamps on a short song looks like a single step), and the wave window cannot be judged until the wave graphic exists — it was a stub on the canvas renderer. Re-test on the 015 image |
| 9 | **HW** PAGE detents feel right on the panel (8 instruments, 16 samples) and the wave header `WAVE 32 (16-31)` follows | FAIL (HW) | same observation as row 8; blocked on the 015 wave graphic |
| 10 | **HW** No audio glitch when paging the wave editor while a note sounds | FAIL (HW) | same observation as row 8 (could not exercise) |

## Session log (host rows)

- Date: 2026-12-11
- Operator: kadraman
- Host: Windows 11, `gcc (GCC) 15.2.0`, Python 3.14, GNU make (msys)
- Commands: `make test-composer`, `make test`, `make controls-matrix`, `make docs-pdf`
- Results: `make test` exit 0; `make test-composer` 5,408 checks PASS; matrix regenerated.

## Field results (2026-12-11, real FM-1 + `fm1-emu`)

Rows 8–10 were run and failed on the same observation: "page still changes instrument". Analysis
(feature 015): the instrument page's jump is invisible on a short instrument list, and the wave
editor had **no graphic at all** on the canvas renderer until 015, so the window could not be seen
scrolling. Both are fixed in 015; these rows need a re-run on that image.

Re-test notes: use a song with **more than 8 instruments** so the page jump is visible, and on a
wave instrument check `WAVE 32 (0-15)` ↔ `WAVE 32 (16-31)` as ALGORITHM turns.
