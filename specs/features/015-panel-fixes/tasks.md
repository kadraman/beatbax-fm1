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
- [x] T900 Regenerate `docs/ui/controls-matrix.md`, `docs/ui/screens.md` and every
      `docs/ui/screenshots/*.png`.
- [ ] T901 Re-run the EMU/HW rows in `docs/hardware/checklist-013.md` (row 14) and
      `checklist-014.md` (rows 8–10) on the rebuilt image.
- [ ] T902 When the re-test passes, move this folder to `specs/complete/015-panel-fixes/` and update
      `specs/STATUS.md`.
