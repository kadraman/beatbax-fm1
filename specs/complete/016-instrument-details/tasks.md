# Tasks: Instrument details

**Input**: [spec.md](spec.md), [plan.md](plan.md)

- [x] T001 `edit.{h,c}`: 11-wave public-domain bank (names + 32 samples) and `edit_wave_preset_match`
- [x] T002 `edit.{h,c}`: sweep get/set helpers (Pulse 1 only; named refusal elsewhere)
- [x] T010 `screens.c`: header fit + right-aligned voice label
- [x] T011 `screens.c`: envelope preview for pulse/noise on both pages; duty rail / width bar;
      remove the duty-square and LFSR helpers; remove duplicate body rows; values only in the K strip
- [x] T020 `composer.c`: `COMPOSER_MODAL_PICK_WAVE` + `COMPOSER_MODAL_CONFIRM_WAVE`; K3/SEL entry
      points; list scroll, choose, confirm, cancel
- [x] T021 `composer.c`: Pulse 1 sweep is a **live SWEEP view** of ENV (`SEL` toggles
      ENVELOPE/SWEEP, K1 TIME, K2 MODE, K3 SHIFT); notes audition; no modal
- [x] T022 `controls.c`: wave K1 SAMPLE / K2 WAVE VOL / K3 PRESET / K4 LENGTH; ENV `SWEEP` /
      `ENVELOPE` / `DONE` SELECT labels; Instrument `NEW INSTRUMENT (+SELECT)`; four Instrument and
      four ENV matrix variants
- [x] T023 `composer.c`: wave sample editing on the Instrument page (K1 + EDIT+CURSOR, dim cursor)
      while bare CURSOR/PAGE stay the instrument list
- [x] T024 `edit.{h,c}` + `composer.c`: `edit_inst_new` and `NEW INSTRUMENT?` on CURSOR past the last
      or `EDIT`+`SEL`; default Pulse 1 (`INSTn`, duty 50)
- [x] T030 `test_composer.c`: preset bank/match, picker/confirm/cancel/same-preset, SWEEP view,
      wave sample editing, sweep round-trip, new instrument, header fit, rail values
- [x] T031 `test_canvas.c`: envelope/rail frames, wave dim/bright cursor, long-name header,
      picker/confirm/SWEEP/new-instrument frames
- [x] T032 `composer.c` + `controls.c`: NEW INSTRUMENT is a type picker (pulse1/2/wave/noise);
      `EDIT`+`K3` renames, `EDIT`+`K4` asks before deleting an unreferenced instrument
- [x] T033 `edit.c`: `edit_inst_new_type`, `edit_inst_rename`, `edit_inst_in_use`,
      `edit_inst_delete` + `EDIT_INST_IN_USE` status; rename rewrites channel/seq/auto-form/pattern refs
- [x] T034 Instrument page: pulse/noise `LEVEL`/`PERIOD`, noise-only `LENGTH` (K4), wave K4 unused;
      Mix `LEVEL` for pulse/noise edits `env.level`; noise `length` `>= 0` applied (NR41)
- [x] T035 `screens.c`: large graph header (header font), dynamic SWEEP/WAVE page titles, stepped
      sweep ladder, single contextual footer (no repeated knob labels)
- [x] T900 Regenerate matrix/screens/screenshots/guides/PDFs
- [x] T901 Run `make test`, `make test-engine`, `make test-composer`, `make canvas-doc`
- [x] T902 Hardware checklist rows for the new dialogs/graphs (`docs/hardware/checklist-016.md`)
      (2026-12-13: rows 14–16 signed PASS, EMU + FM-1)
- [x] T903 Move this folder to `specs/complete/016-instrument-details/` and update `specs/STATUS.md`.
