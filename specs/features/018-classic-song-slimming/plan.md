# Implementation Plan: Classic Song screen — a landing page

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-13 | **Branch**: `feat/018-classic-song-slimming`

## Summary

A control-table and dispatch change, no model change:

1. `host/composer/controls.c`: `k_knobs[PG_SONG]` becomes the classic routing map
   (`CHANNEL`, `INSTRUMENT`, `UNUSED HERE`, `UNUSED HERE`); `song_edit_label()` keeps its `NULL`
   (classic) branch; `song_select_label()` keeps `MAKE SECTIONAL`. The structured map
   (`k_song_knobs_structured`) is untouched.
2. `host/composer/composer.c` `song_knob()` classic branch: K1 → `select_channel()`, K2 →
   `edit_channel_set_inst()`, K3/K4 fall through to the unused gate (the table owns the response, so
   the knob function must not re-implement it).
3. `host/composer/screens.c` `screens_knob_value()` classic branch: K1 = `CH n`, K2 = instrument,
   K3/K4 blank; the notice keeps `CLASSIC SONG` + `SEL = BUILD` and may show the tempo read-only.
4. `host/tests/composer/test_composer.c`: classic strip labels and blank unused values, `GLO` still
   editing tempo/steps, the classic → structured switch (already covered by
   `test_song_shape_labels`), and the matrix printing both shapes.

## Constitution Check

- [x] No invented `.bax` syntax — UI labels and dispatch only.
- [x] Song model / timing impact — none; tempo and steps keep their existing edit operations, now
  reached from `GLO`.
- [x] Chip voices isolated — untouched.
- [x] Determinism / BeatBax compatibility — writer untouched; oracle round-trip in the gate.
- [x] Audio callback rules — untouched.
- [x] UI graphical, no source editor — unchanged.
- [x] Licensing — host composer code only.
- [x] Tests planned — strip/value/matrix cases; `canvas-doc` frame for `song-classic.png`.

**Exceptions**: none.

## Testing strategy

- Classic Song: K1 moves `channel`, K2 writes the channel instrument, K3/K4 toast `UNUSED HERE`, both
  values blank; the notice still reads `CLASSIC SONG` / `SEL = BUILD`.
- `GLO`: K3 tempo and K4 steps per bar still edit (the single home for both).
- Conversion: `SEL` converts in place and the strip switches to the builder map (013 FR-005).
- Docs: `make controls-matrix`, `make canvas-doc`, `make docs-pdf`.
- Gate: `make test-composer`, `make test-engine` (golden), `make test`.

## Migration and compatibility

No song or blob change. Panel-visible: on a classic song tempo/steps move to `GLO`, K3/K4 say
`UNUSED HERE`, and the screen keeps the channel/instrument routing plus the conversion.

## Open questions

- Read-only tempo in the title bar vs `GLO` only (settle from the regenerated frame).
