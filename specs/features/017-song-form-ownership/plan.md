# Implementation Plan: Song owns the form, Sequence owns the tiles

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-13 | **Branch**: `feat/017-song-form-ownership`

## Summary

The edit operations already exist; this feature is dispatch, labels, one confirm card, and the test
gate that keeps the two screens apart. Both song shapes are one change, because they share the table:

1. `host/composer/composer.c` (`song_knob`, `page_enc`, `select_button`, `modal_*`):
   - structured: `EDIT`+`PAGE` → `edit_form_move()`; `EDIT`+`SEL` → `COMPOSER_MODAL_REMOVE_SECTION` →
     `edit_form_remove_at()` then `edit_section_remove()` when no other form lists the name;
   - structured: retire the `EDIT`+K1 tile edit so it reaches the unused response;
   - classic: K1 → `select_channel()`, K2 → `edit_channel_set_inst()`, K3/K4 through the unused gate
     (no local toasts — the table owns the response).
2. `host/composer/controls.c`: structured Song `EDIT` label reads `MOVE (+PAGE) / REMOVE (+SEL) /
   RENAME (+CURSOR)`; `EDIT`+K1 job = unused with the reason naming the Sequence page;
   classic `k_knobs[PG_SONG]` = `CHANNEL`, `INSTRUMENT`, `UNUSED HERE`, `UNUSED HERE`.
3. `host/composer/screens.c`: the `REMOVE SECTION?` card; classic `screens_knob_value()` = `CH n`,
   instrument name, blank, blank; the notice keeps `CLASSIC SONG` + `SEL = BUILD` (tempo read-only is
   an open question).
4. `host/tests/composer/test_composer.c`: reorder (both ends clamped, second form untouched), remove
   (confirm / cancel / in-use refusal / last section), retired `EDIT`+K1, classic strip and blank
   values, `GLO` still editing tempo/steps, conversion switching the strip in place.

## Constitution Check

- [x] No invented `.bax` syntax — `form <name> = a, b, c` already expresses any order; the reduced
      classic map removes jobs, it does not add directives.
- [x] Song model / timing impact — reference order and UI dispatch only; tempo/steps keep their
      existing edit operations (reached from `GLO`); golden unchanged (`make test-engine`).
- [x] Chip voices isolated — untouched.
- [x] Determinism / BeatBax compatibility — writer untouched; `beatbax verify` in the gate.
- [x] Audio callback rules — untouched (no drawing or flash in the callback).
- [x] UI graphical, no source editor — the card is drawn, not typed.
- [x] Licensing — host composer code (Apache-2.0), no Felucca link.
- [x] Tests planned — `test_composer` cases per story; `canvas-doc` frames for both Song shapes and
      the card.

**Exceptions**: none.

## Testing strategy

- Reorder: `form f1 = a, b, c`, cursor on `b`, `EDIT`+`PAGE` +1 → `a, c, b`, cursor on `b`; −1 on the
  first section is a no-op; a second form listing the same names is unchanged.
- Remove: the card blocks every other control; `HOME` cancels; a form still listing the section
  refuses with the named reason; removing the last reference drops the definition; an emptied form
  shows the `+` stop again.
- Retired gesture: `EDIT`+K1 turns and the toast reads `EDIT+K1: UNUSED HERE`, the tile unchanged; the
  same turn on Sequence still edits.
- Classic strip: `CHANNEL`, `INSTRUMENT`, `UNUSED HERE`, `UNUSED HERE` with the surplus values blank;
  `GLO` K3/K4 still edit tempo/steps; `SEL` converts and the strip switches without a reload.
- Docs: `make controls-matrix` prints both Song and Sequence rows for both shapes; `make canvas-doc`
  regenerates `song-classic.png`, `song-structured.png` and `dialog-remove-section.png`.
- Gate: `make test-composer` (oracle), `make test-engine` (golden), `make test`, `make docs-pdf`.

## Migration and compatibility

No song or blob change. Panel-visible: `EDIT`+`PAGE` reorders, `EDIT`+`SEL` asks before removing, the
tile edit lives on Sequence only, and a classic Song screen keeps channel/instrument routing plus the
conversion instead of a second copy of tempo/steps.

## Open questions

- The refusal text for an in-use section (must name the section and the form).
- Read-only tempo in the classic title bar vs `GLO` only (settle from the regenerated frame).
