# Tasks: Panel fixes from the 013/014 hardware pass

**Input**: [spec.md](spec.md), [plan.md](plan.md) · Issue [#32](https://github.com/kadraman/beatbax-fm1/issues/32)

- [x] T001 `host/composer/screens.c`: `cv_inst_graph()` — wave window (16 bars, cursor outline) and
      envelope ramp; `cv_instrument()` calls it instead of the hard-coded polyline.
- [x] T002 `host/composer/screens.c`: K1–K4 values in the normal font, right-aligned (was the 4 px
      small font); value strip stays clear of the 124 px label area.
- [x] T003 `host/composer/composer.c` + `controls.c`: Song builder K4 = `FORM` (cycle
      `form_cursor`, clamped, no creation); Steps/bar stays on GLO.
- [x] T004 `host/composer/composer.c` + `controls.c`: Sequence `PAGE` = channel lane, K4 = unused;
      `ctl_job()` maps a `UNUSED HERE` knob label to the unused response.
- [x] T005 `host/composer/screens.c`: `screens_knob_value()` leaves the value blank for an unused
      knob.
- [x] T006 `host/tests/composer/test_composer.c`: wave/K1 cursor-frame test, two-form K4 test,
      Sequence PAGE/K4 test, and the relaxed "every knob has a label (or says unused)" check.
- [x] T007 Wave instrument page is an editor: K1 = SAMPLE (value under the cursor), CURSOR = SAMPLE,
      PAGE = 16-sample window, K2 = WAVE VOL, K3 = INSTRUMENT (`host/composer/composer.c`
      `instrument_knob`/`cursor_enc`/`page_enc`, `controls.c` labels, `screens.c` value/graph);
      `ENV` keeps PRESET on K3.
- [x] T008 Pulse graph draws the duty square so K1 changes the picture.
- [x] T009 `NEW SECTION?` confirm card (`COMPOSER_MODAL_NEW_SECTION`) before a section is added:
      `select_button` opens it, `modal_new_section` creates on `SEL`, `HOME` cancels.
- [x] T010 `ADD WHICH PATTERN?` picker (`COMPOSER_MODAL_PICK_PATTERN`) for sequence inserts:
      existing patterns + `NEW PATTERN`, CURSOR/PAGE pick, `SEL` inserts after the cursor, `HOME`
      cancels.
- [x] T011 Section rename: `edit_section_rename()` (renames the section and rebuilds every form
      reference all-or-nothing, reusing the pattern-name rules), `EDIT`+CURSOR on the Song builder,
      `RENAME SECTION` card, `SECTION RENAMED` toast.
- [x] T012 Wave editor draws the model's whole wave (16 or 32 samples, `bax_gb_wave_t.count`);
      PAGE walks 16 samples, `wave_scroll` retired.
- [x] T013 Mix `K1` edits `IP_WAVE_VOL` on a wave channel (level could not be changed before).
- [x] T014 `host/composer/screens.c`: shared `instrument_header()` — the page block
      (`<pos>/<total> P<page>/<pages> <name>`, e.g. `9/10 P2/2`) is drawn by both the grid preview
      and the device canvas, so a jump of 8 is visible even on a short list (FR-014).
- [x] T015 `host/composer/screens.c`: the wave graph header names the current 16-sample block
      (`WAVE <count> (<start>-<end>)`) on both renderers; the grid preview follows the cursor's
      block and no longer reads `wave_scroll` (FR-016).
- [x] T016 `host/composer/controls.c` + `test_composer --matrix`: `CURSOR`/`PAGE` jobs on
      `PG_ENV` are voice-aware (`SAMPLE` / `PAGE OF 16 SAMPLES` vs `WAVE INSTRUMENT ONLY`), and the
      matrix prints both voice maps for INSTRUMENT and ENVELOPE (FR-015).
- [x] T017 `host/composer/composer.c`: `clamp_state()` clamps `wave_cursor` to the selected
      instrument's `wave.count`, so switching to a 16-sample wave cannot leave the cursor at 31.
- [x] T018 `host/tests/composer/test_composer.c`: PAGE on a wave instrument's page keeps `inst` and
      walks the samples; a 16-sample wave clamps at 15; the page block and wave block appear in the
      header; voice-aware movement labels.
- [x] T019 `host/composer/composer.c` (revision 2026-12-12): the Instrument page is the same
      inspector for every voice — `cursor_enc`/`page_enc` always move the instrument list; K1
      duty/width/wave-vol, K2 volume/preset, K3 length, K4 unused; the wave sample editor stays on
      `ENV`; a shared `wave_preset_adjust()` serves K2 and ENV K3.
- [x] T020 `host/composer/controls.c`: K3 no longer selects instrument; K2 = `VOLUME`/`PRESET`,
      K3 = `LENGTH`, K4 = `UNUSED HERE`; no voice patch on the Instrument page's CURSOR/PAGE.
- [x] T021 `host/composer/screens.c`: Instrument page draws the voice signature (one filled duty
      period + the four stops with unset = 50 %, an LFSR pattern driven by width, or a cursor-less
      wave preview); the `ENV` page keeps the envelope ramp and the wave cursor/editor.
- [x] T022 tests: uniform-map CURSOR/PAGE assertions for a wave voice, K1/K2/K3/K4 map, duty
      default and duty/noise pixel checks, wave preview vs ENV cursor, matrix voice maps.
- [x] T023 docs/specs: guide, tutorial, screenshots, `controls-matrix`, `specs/global/ui.md`,
      checklist-013/014 and the 014 re-test script updated to the uniform map.
- [x] T024 *(2026-12-13)* Sequence page has a shape-aware K1–K4 map, from the one control table:
      `controls.c` adds `k_seq_knobs_structured` (`PATTERN`, `UNUSED HERE`, `UNUSED HERE`,
      `UNUSED HERE`) and selects it when `ctx.structured`; the panel used to print the classic
      `OCTAVE` / `BIND SEQ` on a section role part, which `sequence_knob()` refuses.
      `screens.c` drops the section name the old `BIND SEQ` strip printed under that label (and the
      retired `K4 = CH n` value). `test_composer.c` checks both shapes of the page in the
      "every control has a job" gate, in the matrix, and on the rendered strip (`render` +
      `screens_knob_value`), so a classic-only map can no longer pass.
- [x] T900 Regenerate `docs/ui/controls-matrix.md`, `docs/ui/screens.md` and every
      `docs/ui/screenshots/*.png` (including the new wave/noise frames), then the guides/PDFs.
- [X] T901 Re-run the EMU/HW rows in `docs/hardware/checklist-013.md` (row 14 and the re-test list)
      and `checklist-014.md` (rows 5 and 8–10) on the rebuilt image.
      Signed 2026-12-13: checklist-013 row 14 and re-test items 1, 4, 5, 7; checklist-014 rows 8–10;
      checklist-016 rows 14–16. Signed 2026-12-18 (operator re-test pass): re-test items 2
      (`NEW SECTION?` card + K4 form switch), 3 (Sequence `ADD WHICH PATTERN?` / `PAGE` lanes / K4
      `UNUSED HERE`), 6 (`EDIT`+`SELECT` `RENAME SECTION`), 8 (Mix `K1` on the wave channel) and 9
      (on-device help card / matrix), checklist-014 row 5 on hardware, and the 16-sample `wavekick`
      clamp in re-test item 4.
- [X] T902 Move this folder to `specs/complete/015-panel-fixes/` (done 2026-12-18) and update
      `specs/STATUS.md` and `README.md`.
