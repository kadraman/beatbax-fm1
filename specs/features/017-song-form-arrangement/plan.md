# Implementation Plan: Song builder — arrange the form

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-13 | **Branch**: `feat/017-song-form-arrangement`

## Summary

The edit operations already exist; this feature is dispatch, labels and confirmation, plus the test
gate that keeps the two screens apart:

1. `host/composer/composer.c` (`song_knob`, `cursor_enc`, `select_button`, `modal_*`):
   `EDIT`+`PAGE` → `edit_form_move()`; `EDIT`+`SEL` → `COMPOSER_MODAL_REMOVE_SECTION` card →
   `edit_form_remove_at()` then `edit_section_remove()` when no other form lists the name; retire the
   structured `EDIT`+K1 branch so it falls through to the unused response.
2. `host/composer/controls.c`: structured Song `EDIT` label loses `PATTERN (+K1)`, gains
   `MOVE (+PAGE) / REMOVE (+SEL)`; `ctl_job()` returns unused for `EDIT`+K1 on that shape (the table
   still reports `K1 = PATTERN` for the plain turn, which only moves the tile cursor).
3. `host/composer/screens.c`: the confirm card, and the strip/hint text; no new drawing primitives.
4. `host/tests/composer/test_composer.c`: reorder (both ends clamped), remove (confirm, cancel,
   in-use refusal, last section), retired `EDIT`+K1, matrix and strip for both shapes.

## Constitution Check

- [x] No invented `.bax` syntax — `form <name> = a, b, c` already expresses any order.
- [x] Song model / timing impact — reference order only; golden unchanged (`make test-engine`).
- [x] Chip voices isolated — untouched.
- [x] Determinism / BeatBax compatibility — writer untouched; `beatbax verify` in the gate.
- [x] Audio callback rules — untouched (no drawing or flash in the callback).
- [x] UI graphical, no source editor — the card is drawn, not typed.
- [x] Licensing — host composer code (Apache-2.0), no Felucca link.
- [x] Tests planned — `test_composer` cases per story; `canvas-doc` frame.

**Exceptions**: none.

## Testing strategy

- Reorder: `form f1 = a, b, c`, cursor on `b`, `EDIT`+`PAGE` +1 → `a, c, b`, cursor on `b`; −1 on the
  first section is a no-op; a second form that lists the same names is unchanged.
- Remove: confirm card blocks every other control; `HOME` cancels; a form still listing the section
  refuses with the named reason; removing the last reference drops the definition.
- Retired gesture: `EDIT`+K1 turns and the toast reads `EDIT+K1: UNUSED HERE`; the tile's pattern is
  unchanged; the same turn on Sequence still edits.
- Docs: `make controls-matrix` prints the amended Song rows for both shapes; `make canvas-doc`
  regenerates `song-structured.png` and `dialog-remove-section.png`.
- Gate: `make test-composer` (oracle), `make test-engine` (golden), `make test`.

## Migration and compatibility

No song or blob change. Panel-visible: `EDIT`+`PAGE` reorders, `EDIT`+`SEL` asks before removing, and
the tile edit moves to the Sequence page (which already supports add/move/remove/change).

## Open questions

- The removal refusal text for an in-use section (must name the section and the form).
