# Tasks: Song builder — arrange the form

**Input**: [spec.md](spec.md), [plan.md](plan.md) · Issue [#35](https://github.com/kadraman/beatbax-fm1/issues/35)

## Phase 0: Foundation

- [ ] T001 Confirm features 012/013/015 are `complete`/in-flight as expected and that
      `edit_form_move`, `edit_form_remove_at`, `edit_section_remove` behave as the spec assumes
      (host unit checks before any UI wiring)
- [ ] T002 Branch `feat/017-song-form-arrangement`; confirm `make test-composer` and `make test-engine`
      are green before the change

**Checkpoint**: the three edit operations are known-good and nothing is wired to them yet.

## Phase 1: US1 — reorder a section in the form (P1)

- [ ] T003 `composer.c` `page_enc()`: structured `PG_SONG` + `EDIT` → `edit_form_move()`, clamped,
      cursor follows the moved section; plain `PAGE` keeps moving the role lane
- [ ] T004 `controls.c`: structured Song `EDIT` label reads `MOVE (+PAGE) / REMOVE (+SEL) / RENAME
      (+CURSOR)`; `PAGE` job line and the help card follow from the one table
- [ ] T005 `test_composer.c`: reorder both ends, clamp, cursor follows, a second form unchanged,
      write → parse → write idempotent

**Checkpoint**: a form can be reordered on the panel and the written `.bax` matches the screen.

## Phase 2: US2 — remove a section (P1)

- [ ] T006 `composer.h`/`composer.c`: `COMPOSER_MODAL_REMOVE_SECTION` card (`REMOVE SECTION?`,
      `SEL` = yes, `HOME` = no); every other control is swallowed while it is up
- [ ] T007 `composer.c` `modal_remove_section()`: `edit_form_remove_at()` then `edit_section_remove()`
      when no other form lists the name; refusal leaves the model unchanged
- [ ] T008 `screens.c`: draw the card (title, section name, the two answers)
- [ ] T009 `test_composer.c`: confirm/cancel/no-other-control, in-use refusal, last-section removal
      empties the form and shows the `+` stop

**Checkpoint**: `NEW SECTION?` and `REMOVE SECTION?` are symmetric; nothing is created or destroyed
without a confirmation.

## Phase 3: US3 — one owner per value (P2)

- [ ] T010 `composer.c` `song_knob()`: retire the structured `EDIT`+K1 tile edit (report the unused
      response) so `sequence_knob()` K1 is the only tile editor
- [ ] T011 `controls.h`/`controls.c`: `EDIT`+K1 job = unused on the structured Song page, with the
      reason text naming the Sequence page
- [ ] T012 `test_composer.c`: `EDIT`+K1 turns → unused toast, tile unchanged; the same turn on
      Sequence still edits; matrix shows the retired job

**Checkpoint**: no value is editable from two pages.

## Phase 4: Docs, frames, hardware

- [ ] T013 `docs/beatbax-fm-guide.md` / `docs/beatbax-fm1-tutorial.md`: reorder + remove gestures, and
      the Sequence page as the only tile editor
- [ ] T014 `specs/global/ui.md`: Song builder `EDIT` jobs; `make controls-matrix`; `make canvas-doc`
- [ ] T015 `docs/hardware/checklist-017.md`: reorder, remove, refusal, retired gesture on a real FM-1
- [ ] T016 `make test`, `make test-engine` (golden), `make docs-pdf`; then move this folder to
      `specs/complete/` and update `specs/STATUS.md`
