# Hardware checklist — feature 013 song navigation

Results of the release gate for [`specs/complete/013-song-navigation/`](../../specs/complete/013-song-navigation/)
([spec.md](../../specs/complete/013-song-navigation/spec.md), issue
[#30](https://github.com/kadraman/beatbax-fm1/issues/30)). Do not tick a row without running it.

What 013 changes: on a **structured** song the Song builder's grid is moved by the two encoders the
panel prints for movement — **SELECT** (`CURSOR`, horizontal = section) and **ALGORITHM** (`PAGE`,
vertical = role lane) — so K1–K4 edit values (pattern tile, role instrument, tempo, steps/bar).
Classic songs keep the feature-005 map. The section strip's trailing `+` is a real cursor stop that
`SEL` confirms, so turning a knob never creates a section. The control labels are now resolved from
one table (`host/composer/controls.c`) with the song shape as context, so the drawn strip, the help
card and `docs/ui/controls-matrix.md` cannot drift apart.

Image: `make build` (WSL) → `firmware/app/build/beatbax-fm1.bin`, then `make package`
(identity `FM-1_1001`); see [`firmware/README.md`](../../firmware/README.md).

| # | Check | Pass / Fail | Notes |
|---|--------|-------------|-------|
| 1 | `make test-composer` passes (navigation, both maps, tables, screens) | PASS (host) | 5,381 checks; `tools/test-composer.py` oracle: 46 songs, no warnings |
| 2 | `make test` unchanged (verify-bax, coverage, renderer, engine, compare) | PASS (host) | engine: 38 fixtures × 3 modes match `golden.txt`; 8 compare fixtures ≥ 0.95 correlation |
| 3 | Structured Song: `PAGE` walks MEL → HARM → BASS → PERC, clamps, and never answers "unused" | PASS (host) | `test_controller` (feature 013 block) |
| 4 | Structured Song: `CURSOR` walks the form's sections; past the last one appends and selects a new section | PASS (host) | `test_controller`; append path also in `test_builder_edges` |
| 5 | Structured Song: K1 moves only the tile cursor (never edits) and `EDIT`+K1 changes/appends the tile's pattern | PASS (host) | `test_builder_edges`: one-tile lane and three-tile lane |
| 6 | Structured Song: K2 sets the role instrument, K3 the tempo, K4 the steps/bar (×5 with `FINE`) | PASS (host) | `test_controller` |
| 7 | Classic Song unchanged: K1 tempo, K2 steps/bar, K3 channel, K4 instrument, `CURSOR` channel, `PAGE` unused | PASS (host) | `test_controller` |
| 8 | Drawn strip, help card and control table agree on both shapes, including right after the classic → structured conversion | PASS (host) | `test_song_shape_labels`, `test_screens`, `test_controls` |
| 9 | `docs/ui/controls-matrix.md` + `docs/ui/screens.md` regenerate; the Song page is printed for both shapes | PASS (host) | `make controls-matrix` |
| 10 | Canvas frames regenerate and their invariants still pass | PASS (host) | `make canvas-doc`: `song-structured.png` re-rendered with the new strip |
| 11 | Structured Song: turning `CURSOR` onto the trailing `+` tile does not change the song; turning past it is a no-op | PASS (host) | `test_controller`: form still has 2 sections after both turns |
| 12 | Structured Song: `SEL` on `+` adds exactly one section and selects it, and the Song page stays open; K1 there answers `SELECT: ADD SECTION` | PASS (host) | `test_controller` (3 sections after `SEL`); every `section_names[]` lookup guarded |
| 13 | **EMU** Both knobs move the grid on the packaged image; no `PAGE: UNUSED HERE` toast on a structured song | PASS (EMU) | user pass 2026-12-11: CURSOR/PAGE both move the grid |
| 14 | **HW** Knob feel and label legibility at arm's length on the real panel (SELECT = section, ALGORITHM = role) | PASS (HW) | 2026-12-13 re-test on the 015 image: knob feel unchanged and the **K1–K4 values are readable at arm's length** in the normal font. (Was FAIL on 2026-12-11 — values drawn in the small font; fixed in 015.) |
| 15 | **HW** Audio callback `MAX` unchanged vs 012 (no audio-path change is expected) | PASS (HW) | user pass 2026-12-11 |

## Session log (host rows)

- Date: 2026-12-11
- Operator: kadraman
- Host: Windows 11, `gcc (GCC) 15.2.0`, Python 3.14, GNU make (msys)
- Commands: `make test-composer`, `make test`, `make controls-matrix`, `make canvas-doc`,
  `make docs-pdf`
- Results: `make test` exit 0 (all suites); `make test-composer` 5,381 checks PASS;
  `make canvas-doc` PASS (17 frames); PDFs regenerated from the updated Markdown.

## Field results (2026-12-11, real FM-1 + `fm1-emu`)

- Row 13 PASS: CURSOR and PAGE both move the builder grid on the emulator image.
- Row 14 initially **FAIL on legibility**: the knob detents felt fine, but the K1–K4 **values** on the
  right of the screen were very hard to read. Fixed in feature 015 (values now use the normal font)
  and re-tested **PASS** on the 015 image on 2026-12-13.
- Row 15 PASS: audio callback unchanged.
- Also reported in the same session and filed as [#32](https://github.com/kadraman/beatbax-fm1/issues/32):
  the Instrument/Envelope page showed the same (stub) waveform for every instrument — the canvas
  renderer never drew the wave/envelope data. Fixed in feature 015.

### Re-test list on the next build (feature 015)

**All items signed:** 1, 4, 5, 7 on 2026-12-13; 2, 3, 6, 8, 9 and the 16-sample `wavekick` clamp on
2026-12-18 (operator re-test pass on the 015 image). Feature 015 is `complete` —
[`specs/complete/015-panel-fixes/`](../../specs/complete/015-panel-fixes/).

1. K1–K4 values readable at arm's length (normal font now). **Signed 2026-12-13.**
2. Song builder: `SEL` on the `+` tile asks `NEW SECTION?` (SEL = yes, HOME = no); K4 switches forms.
   **Signed 2026-12-18 (operator).**
3. Sequence: `SEL` asks `ADD WHICH PATTERN?` (existing patterns + `NEW PATTERN`); PAGE walks lanes;
   K4 says `UNUSED HERE`. On a **structured** song the strip reads `PATTERN` / `UNUSED HERE` /
   `UNUSED HERE` / `UNUSED HERE` (it used to print the classic `OCTAVE` / `BIND SEQ` and refuse
   them); on a classic song `OCTAVE` and `BIND SEQ` still edit. **Signed 2026-12-18 (operator).**
4. Wave instrument page (Instrument): the whole wave is drawn with a **dim sample cursor**; K1
   edits the sample, `EDIT`+CURSOR moves the cursor, K2 is the wave volume, K3 the preset picker,
   K4 `UNUSED HERE`. Press `ENV` for the editor with a bright cursor: K1 sample, K2 wave vol, K3
   preset, CURSOR walks samples, PAGE walks 16 and the header names the block (e.g.
   `WAVE 32 (16-31)`). The 16-sample `wavekick` clamp is **signed 2026-12-18 (operator)**.
5. Pulse/noise instrument page: the **envelope preview** with a duty rail (12.5/25/50/75) or a
   width rail (7/15) is shown; K1 changes the rail marker, K2 is the envelope LEVEL and K3 the
   PERIOD (these are the real hardware volume on a Game Boy — a separate `vol=` is not rendered),
   and on noise K4 is the NR41 `LENGTH`. On Pulse 1 `ENV` + `SEL` opens the live `SWEEP` view
   (title reads `SWEEP`) for the hardware sweep. The header shows the page block (`P<n>/<m>`)
   when the song has more than eight instruments. On every voice CURSOR/PAGE move the instrument
   list.
6. Song builder: `EDIT` + the SELECT knob renames the current section (`RENAME SECTION`); every
   form that lists it follows the new name. **Signed 2026-12-18 (operator).**
7. Wave editor: all 16 **or** 32 samples are drawn (whatever the instrument holds); the header names
   the current block (`WAVE 16 (0-15)` / `WAVE 32 (16-31)`) and PAGE walks 16.
8. Mix: `K1` changes the level on **every** channel, including the wave channel (bass).
   **Signed 2026-12-18 (operator).**
9. The help card and `docs/ui/controls-matrix.md` show the wave map (`SAMPLE` / `PAGE OF 16
   SAMPLES`) on a wave instrument and `WAVE INSTRUMENT ONLY` for `PAGE` on a pulse envelope page.
   **Signed 2026-12-18 (operator).**
