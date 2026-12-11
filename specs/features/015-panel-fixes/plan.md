# Implementation Plan: Panel fixes from the 013/014 hardware pass

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-11 | **Branch**: `fix/015-panel-fixes`

## Summary

All four fixes are in the shared composer core, so the host frames and the device stay identical:

1. `screens.c`: new `cv_inst_graph()` draws the wave window (16 bars + cursor outline) or the
   envelope ramp; `cv_instrument()` calls it instead of the fixed polyline; `screens_knob_value()`
   blanks the value for a knob the table labels `UNUSED HERE`.
2. `screens.c` `cv_knobs()`: values in the normal font (8 px pitch), right-aligned.
3. `composer.c` `song_knob()` structured K4: cycle `form_cursor` (clamped, no creation);
   `controls.c` structured Song K4 label = `FORM`.
4. `composer.c` `page_enc()` `PG_SEQUENCE`: `select_channel()`; `controls.c` Sequence K4 =
   `UNUSED HERE`, PAGE = `CHANNEL`; `ctl_job()` treats a `UNUSED HERE` knob label as unused so the
   gate (not the knob function) owns the response.

## Constitution Check

- [x] No invented `.bax` syntax — UI only.
- [x] Song model / timing impact — N/A (golden unchanged; `make test-engine` in the gate).
- [x] Chip voices isolated — the graph reads the model, renders nothing.
- [x] Determinism / BeatBax compatibility — writer untouched.
- [x] Audio callback rules — N/A.
- [x] UI graphical, no source editor — unchanged.
- [x] Licensing — host files + the already-GPL firmware app.
- [x] Tests planned — `test_composer` cases for all four; `canvas-doc` frames.

**Exceptions**: none.

## Testing strategy

- Wave: `PAGE`/`CURSOR` move the cursor, K1 changes the sample value, and the window header follows
  (`test_page_knob` + a canvas frame).
- Song: two-form song — K4 switches, clamps; single-form song is a no-op.
- Sequence: PAGE moves `channel`; K4 toasts `K4: UNUSED HERE`.
- Frames: `make canvas-doc` regenerates `instrument.png`/`envelope.png`; visual check of the value
  font.
- `make test`, `make test-engine` (golden), `make docs-pdf`.

## Migration and compatibility

No song or blob change. Panel-visible changes: Song K4 edits the form, Sequence PAGE moves lanes and
K4 is unused, instrument graphs show real data, knob values are larger.

## Open questions

- Mix PAGE volume (the user's suggestion) — deferred: it would duplicate K1.
