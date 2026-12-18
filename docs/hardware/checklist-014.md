# Hardware checklist — feature 014 PAGE knob coverage

Results of the release gate for [`specs/complete/014-page-knob-coverage/`](../../specs/complete/014-page-knob-coverage/)
([spec.md](../../specs/complete/014-page-knob-coverage/spec.md), issue
[#31](https://github.com/kadraman/beatbax-fm1/issues/31)). Do not tick a row without running it.
Host rows are verified. The **EMU** and **HW** rows (8–10) failed on the pre-015 image and were
re-tested **PASS** on the 015 image on 2026-12-13.

What 014 changes: the **ALGORITHM** (`PAGE`) knob now has a job on the two remaining pages whose data
is longer than the screen — the **instrument list** (jump 8, clamped) and the **wave editor**
(walk 16 samples at a time, 0–15 ↔ 16–31). A pulse/noise envelope page has no wave to page and says
so. Labels come from `host/composer/controls.c` like every other page, so the strip, help card and
`docs/ui/controls-matrix.md` stay in sync. Since 015 the wave graph draws the whole wave and the
header names the current 16-sample block (`WAVE 32 (16-31)`); the instrument header shows the page
block (`9/9 P2/2`) and the movement labels are resolved per voice.

Image: `make build` (WSL) → `firmware/app/build/beatbax-fm1.bin`, then `make package`
(identity `FM-1_1001`); see [`firmware/README.md`](../../firmware/README.md).

| # | Check | Pass / Fail | Notes |
|---|--------|-------------|-------|
| 1 | `make test-composer` passes with the PAGE tests | PASS (host) | 5,475 checks at the 015 re-run (5,408 at the 014 pass); oracle 46 songs, no warnings |
| 2 | `make test` unchanged | PASS (host) | engine: 38 fixtures × 3 modes match `golden.txt`; 8 compare fixtures ≥ 0.95 |
| 3 | Instrument page: `PAGE` +1 on a 10-instrument song selects index 8, +1 clamps at 9, -1 returns to 1 | PASS (host) | `test_page_knob` |
| 4 | Instrument page on a 4-instrument song: `PAGE` clamps at 0/3 and does **not** say "unused" | PASS (host) | `test_page_knob` |
| 5 | Wave editor: `PAGE` +1 → cursor 16 (the whole wave is drawn; `wave_scroll` stays 0); +1 at 31 clamps; -1 → cursor 15 | PASS (host) | `test_page_knob`; 015 FR-012 retired the hidden window. HW re-test signed 2026-12-18 (operator) |
| 6 | Pulse envelope page: `PAGE` answers `PAGE: WAVE INSTRUMENT ONLY` and moves nothing | PASS (host) | `test_page_knob` |
| 7 | `docs/ui/controls-matrix.md` regenerates with four Instrument maps (Pulse 1 `SWEEP`, Pulse 2/noise/wave `UNUSED`), `WAVE LIST` on the wave ENV page, and both envelope maps | PASS (host) | `make controls-matrix` (016) |
| 8 | **EMU** Both pages page on the packaged image: the Instrument page's `PAGE` pages the list by 8 for **every** voice — on a song with more than 8 instruments the header jumps to the last page block (`P`*n*`/`*m*, e.g. `9/9 P2/2`) and a wave instrument is no exception; on the **ENV** page of a wave instrument `PAGE` walks the sample cursor 16 (`WAVE 32 (16-31)` ↔ `(0-15)`) | PASS (EMU) | 2026-12-13 re-test on the 015 image: the list jump and the wave `PAGE` walk both behave as specified. (Was FAIL on the pre-015 image, 2026-12-11: "page still changes instrument" — the wave instrument page ran the list job and the canvas graph was a stub.) |
| 9 | **HW** PAGE detents feel right on the panel (8 instruments on the Instrument page for every voice, 16 samples on the ENV wave editor) and the ENV header `WAVE 32 (16-31)` follows | PASS (HW) | 2026-12-13 re-test on the 015 image: detents right for the 8-instrument jump and the 16-sample walk; the `WAVE 32 (16-31)` header follows. Was FAIL on the pre-015 image |
| 10 | **HW** No audio glitch when paging the wave editor while a note sounds | PASS (HW) | 2026-12-13 re-test on the 015 image: no click, dropout or pitch jump while paging across 0 ↔ 16 with a note held. Was unexercised before the wave graphic existed |

## Session log (host rows)

- Date: 2026-12-11
- Operator: kadraman
- Host: Windows 11, `gcc (GCC) 15.2.0`, Python 3.14, GNU make (msys)
- Commands: `make test-composer`, `make test`, `make controls-matrix`, `make docs-pdf`
- Results: `make test` exit 0; `make test-composer` 5,408 checks PASS; matrix regenerated.

- Date: 2026-12-12 (feature 015 implementation)
- Host: Windows 11, `gcc (GCC) 15.2.0`, Python 3.14
- Commands: `make test-composer`, `test_composer.exe --matrix`, `test_canvas.exe` (+ PPM→PNG)
- Results: `make test-composer` 5,475 checks PASS; oracle 46 songs, no warnings; matrix and
  screenshots regenerated with the 015 headers and both voice maps. `make test` was not re-run in
  this session (engine goldens untouched by these UI-only changes).

## Field results (2026-12-11, real FM-1 + `fm1-emu`, pre-015 image)

Rows 8–10 were run and failed on the same observation: "page still changes instrument". Analysis
(feature 015): on the pre-015 image the **wave instrument page still ran the instrument-list job**
(`page_enc()` had no wave branch on `PG_INSTRUMENT`), and the canvas renderer drew a **stub
polyline**, so even the `ENV` page's cursor walk was invisible. The list jump also had no page
block in the header, so a jump of 8 on a short list looked like one step.

Since 015: the wave instrument page is an editor (`PAGE` walks 16 samples, `K3` selects the
instrument), `cv_inst_graph()` draws the whole wave with the cursor bar, the wave header names the
current block, and the instrument header shows `P<n>/<m>`. Rows 8–10 were re-run on the 015 image
on 2026-12-13 and signed **PASS** (list jump, wave `PAGE` walk, no audio glitch).

## Re-test script (015 image + uniform-map revision)

The packaged composer image parses `grassland_dash.bax` at boot: **9 instruments**, with
`bass1`/`bass2` as 32-sample waves and `wavekick` as a 16-sample wave.

1. `make build` (WSL) → `make package`; confirm the image identity, then boot it in `fm1-emu`
   (`make emu-run`) — row 8 — and on the FM-1 for rows 9–10 (flashing needs the usual
   authorisation).
2. Instrument page starts at `1/9 P1/2`. On `melody` (pulse, 1/9) turn `ALGORITHM` +1: the header
   must jump to **`9/9 P2/2`** (`wavekick`), and +1 again must stay there. This is the visible
   jump of 8.
3. `SELECT` (CURSOR) to `4/9` (`bass1`, wave). On this page `CURSOR`/`ALGORITHM` still move the
   **instrument list** (`EDIT`+CURSOR moves the dim sample cursor instead). K1 edits the sample,
   K2 the wave volume, K3 opens **PICK WAVE** — choosing a different shape asks `REPLACE WAVE?`
   (`SEL` = replace, `HOME` = keep) — and K4 is `UNUSED HERE`; the waveform preview has a **dim cursor**.
4. Press `ENV` for the wave editor: `CURSOR` ±1 sample, `ALGORITHM` +1 → sample 16 and header
   `WAVE 32 (16-31)`, +1 → 31 (clamped), −1 → 15 and `WAVE 32 (0-15)`, −1 → 0. On `wavekick`
   (16-sample wave) `ALGORITHM` +1 from 0 must clamp at **15**.
5. On `melody` (pulse) `ENV`: the envelope ramp with K1 LEVEL / K2 DIRECTION / K3 PERIOD;
   `ALGORITHM` must answer `PAGE: WAVE INSTRUMENT ONLY` and move nothing.
6. Row 10: hold a note on `bass1` and turn `ALGORITHM` on the **ENV** editor across 0 ↔ 16
   several times — no click, dropout or pitch jump; with `GB_DEBUG_CAPTURE=1` the audio callback
   `MAX` must stay at the 004/013 baseline (~1403 µs).
7. Record the per-row results and the date/operator here, then tick rows 8–10.
