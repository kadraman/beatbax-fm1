# Tasks: Song owns the form, Sequence owns the tiles

**Input**: [spec.md](spec.md), [plan.md](plan.md) · Issue [#35](https://github.com/kadraman/beatbax-fm1/issues/35)

## Phase 0: Foundation

- [ ] T001 Confirm features 012/013/015 are `complete`/in-flight as expected and that
      `edit_form_move`, `edit_form_remove_at`, `edit_section_remove` behave as the spec assumes
      (host unit checks before any UI wiring)
- [ ] T002 Confirm `GLO` edits tempo (K3) and steps per bar (K4) for every shape, and that the guides
      teach `GLO` for both (`scale_global_knob()` map)
- [ ] T003 Branch `feat/017-song-form-ownership`; `make test-composer` and `make test-engine` green
      before the change

**Checkpoint**: the three edit operations are known-good, nothing wired to them, and `GLO` is verified
as the single home for tempo and steps per bar.

## Phase 1: US1 — reorder a section in the form (P1)

- [ ] T004 `composer.c` `page_enc()`: structured `PG_SONG` + `EDIT` → `edit_form_move()`, clamped,
      cursor follows the moved section; plain `PAGE` keeps moving the role lane
- [ ] T005 `controls.c`: structured Song `EDIT` label reads `MOVE (+PAGE) / REMOVE (+SEL) / RENAME
      (+CURSOR)`; the `PAGE` job line and the help card follow from the one table
- [ ] T006 `test_composer.c`: reorder both ends, clamp, cursor follows, a second form unchanged,
      write → parse → write idempotent

**Checkpoint**: a form can be reordered on the panel and the written `.bax` matches the screen.

## Phase 2: US2 — remove a section (P1)

- [ ] T007 `composer.h`/`composer.c`: `COMPOSER_MODAL_REMOVE_SECTION` card (`REMOVE SECTION?`,
      `SEL` = yes, `HOME` = no); every other control is swallowed while it is up
- [ ] T008 `composer.c` `modal_remove_section()`: `edit_form_remove_at()` then `edit_section_remove()`
      when no other form lists the name; refusal leaves the model unchanged
- [ ] T009 `screens.c`: draw the card (title, section name, the two answers)
- [ ] T010 `test_composer.c`: confirm/cancel/no-other-control, in-use refusal, last-section removal
      empties the form and shows the `+` stop

**Checkpoint**: `NEW SECTION?` and `REMOVE SECTION?` are symmetric; nothing is created or destroyed
without a confirmation.

## Phase 3: US3 — the classic Song screen is a landing page (P1)

- [ ] T011 `controls.c`: classic `PG_SONG` K1-K4 = `CHANNEL`, `INSTRUMENT`, `UNUSED HERE`,
      `UNUSED HERE`; the structured map is untouched
- [ ] T012 `composer.c` `song_knob()`: classic K1 = `select_channel()`, K2 =
      `edit_channel_set_inst()`, K3/K4 through the unused gate (no local toasts)
- [ ] T013 `screens.c` `screens_knob_value()`: classic K1 = `CH n`, K2 = instrument name, K3/K4 blank
- [ ] T014 `test_composer.c`: classic strip labels, blank surplus values, `GLO` tempo/steps still
      editing, a channel with no instrument answers the named toast on K2
- [ ] T015 `test_composer.c`: `SEL` converts in place and the strip switches to the builder map with no
      reload; a refused conversion (feature 018) shows its reason and keeps the classic face

**Checkpoint**: the home screen states the song; no value is editable from two pages.

## Phase 4: US4 — one owner per value (P2)

- [ ] T016 `composer.c` `song_knob()`: retire the structured `EDIT`+K1 tile edit (report the unused
      response) so `sequence_knob()` K1 is the only tile editor
- [ ] T017 `controls.h`/`controls.c`: `EDIT`+K1 job = unused on the structured Song page, with the
      reason text naming the Sequence page
- [ ] T018 `test_composer.c`: `EDIT`+K1 turns → unused toast, tile unchanged; the same turn on Sequence
      still edits; the matrix shows the retired job

**Checkpoint**: no value is editable from two screens.

## Phase 5: Docs, frames, hardware

- [ ] T019 `docs/beatbax-fm-guide.md` / `docs/beatbax-fm1-tutorial.md`: reorder + remove gestures, the
      Sequence page as the only tile editor, and the classic strip with tempo/steps on `GLO`
- [ ] T020 `specs/global/ui.md`: Song builder `EDIT` jobs and the reduced classic map;
      `make controls-matrix`; `make canvas-doc` (`song-classic.png`, `song-structured.png`,
      `dialog-remove-section.png`)
- [ ] T021 `docs/hardware/checklist-017.md`: reorder, remove, refusal, retired gesture, classic strip,
      conversion on a real FM-1
- [ ] T022 `make test`, `make test-engine` (golden), `make docs-pdf`; then move this folder to
      `specs/complete/` and update `specs/STATUS.md`
