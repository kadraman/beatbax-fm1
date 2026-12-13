# Implementation Plan: Instrument details

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-12 | **Branch**: `feat/016-instrument-details`

## Summary

1. `screens.c`: `cv_instrument()` fits the header and right-aligns the voice; `cv_inst_graph()`
   draws the envelope for pulse/noise on both pages and a duty/width rail; values are shown only in
   the K strip; the graph header uses the large header font and the page title turns SWEEP/WAVE
   where appropriate; the sweep view is a stepped SWEEP ladder with a contextual footer; wave
   samples show a dim cursor on Instrument and a bright one on ENV.
2. `composer.c`: Pulse 1 sweep is a **live SWEEP view** of ENV (`SEL` toggles ENVELOPE/SWEEP);
   `COMPOSER_MODAL_PICK_WAVE` + `COMPOSER_MODAL_CONFIRM_WAVE`; `COMPOSER_MODAL_NEW_INSTRUMENT`
   is a **type picker**; `COMPOSER_MODAL_DELETE_INSTRUMENT` opens from `EDIT`+`K4`
   (`EDIT`+`K3` renames). `composer_t.rename_inst` added.
3. `edit.{h,c}`: sweep get/set helpers; 11-wave public-domain bank; preset match/apply;
   `edit_inst_new_type`; `edit_inst_rename` / `edit_inst_in_use` / `edit_inst_delete`.
4. `controls.c`: pulse/noise `LEVEL / PERIOD` (+ noise `LENGTH`), wave `SAMPLE / WAVE VOL / PRESET`;
   ENV `SWEEP` / `ENVELOPE` / `DONE`; Instrument `NEW (+SEL) RENAME (+K3) DELETE (+K4)`.
5. `composer.c` + `screens.c`: Mix `LEVEL` for pulse/noise edits `env.level` (BeatBax does not
   render `vol=` there); the Instrument page edits envelope start/period and only noise shows the
   NR41 `LENGTH`. Noise `length` `>= 0` is applied.
6. Tests: header fit, rail frames, SWEEP view + sweep round-trip, wave editing on both pages,
   picker/confirm flow, preset bank, type picker, rename/delete (with in-use refusal), matrix.
7. Specs/docs/checklists/screenshots/PDFs.

## Constitution Check

- [x] No invented `.bax` syntax — sweep/wave already exist in the format; UI only.
- [x] Song model / timing — no audio-path change; golden fingerprints untouched.
- [x] Chip voices isolated — wave bank is UI data, not chip semantics; sweep is Pulse 1 only.
- [x] Determinism — canonical writer untouched; round-trip tests added.
- [x] Audio callback rules — N/A.
- [x] UI graphical, no source editor — the SWEEP view is a normal page; the cards are canvas dialogs.
- [x] Licensing — hUGETracker's default wave bank is public domain; attribution comment added.
- [x] Tests planned — see below.

## Testing strategy

- `test_composer`: 11 preset names/shapes, `edit_wave_preset_match`, picker move/confirm/apply,
  cancel leaves the wave, same preset does not ask, SWEEP view edits + sweep round-trip, wave
  sample editing on both pages, new-instrument prompt, canonical round-trip.
- `test_canvas`: envelope + rail frames, wave dim/bright cursor, long-name header, picker/confirm,
  SWEEP view, new-instrument card.
- `make test`, `make test-engine` golden, `make controls-matrix`, `make canvas-doc`, `make docs-pdf`.

## Migration

No `.bax` change. Existing hand-drawn waves show `CUSTOM`; applying a preset writes 32 samples.
Sweep values previously written by hand become editable.
