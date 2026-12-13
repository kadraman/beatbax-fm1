# Tasks: Classic to sectional conversion is lossless or refused

**Input**: [spec.md](spec.md), [plan.md](plan.md) · Issue [#37](https://github.com/kadraman/beatbax-fm1/issues/37)

## Phase 0: Foundation

- [ ] T001 Inventory what a `bax_seq_item_t` can carry versus a `bax_section_part_t` (raw,
      inst/oct/vol overrides, named effects, repeats) and write the definitive modifier list for
      FR-001 into this file
- [ ] T002 Branch `feat/018-lossless-conversion`; add fixtures for each modifier class under
      `songs/gameboy/` (or build them inline in the test, as the composer tests already do)

**Checkpoint**: the modifier list is closed and every class has a fixture.

## Phase 1: US1 — refuse rather than silently rewrite (P1)

- [ ] T003 `edit.h`: new status (`EDIT_TILE_MODIFIER`) + `edit_status_text()` sentence naming the
      sequence, tile and modifier
- [ ] T004 `edit.c`: `song_make_sectional_blocker()` pre-flight over the bound sequences; allocate
      nothing until it passes
- [ ] T005 `edit.c` `edit_song_make_sectional()`: call the pre-flight first, so a refusal leaves the
      model byte-identical
- [ ] T006 `composer.c`: confirm the `SEL` path shows the refusal through the toast and never the
      success toast
- [ ] T007 `test_composer.c`: one refusal case per modifier, toast text, and written-text equality
      before/after (FR-002)

**Checkpoint**: `SEL` on a song with a modified tile refuses, names it, and changes nothing.

## Phase 2: US2 — one structure in the saved file (P2)

- [ ] T008 `edit.c`: `edit_seq_discard()` (or equivalent) that removes definitions no channel binds
      after conversion, including the shared-sequence case
- [ ] T009 `test_composer.c`: a plain classic song converts, the compiled blob matches the classic
      blob, the written text has no `seq` line, and write → parse → write is idempotent
- [ ] T010 `tools/test-composer.py`: confirm the converted fixtures appear in the produced set so
      `beatbax verify` covers them

**Checkpoint**: a converted song plays the same audio and its `.bax` states one structure.

## Phase 3: Docs and hardware

- [ ] T011 `docs/beatbax-fm-guide.md` / `docs/beatbax-fm1-tutorial.md`: the `SEL` sentence and the
      "everything keeps playing" claim replaced with the real rule (plain tiles convert; a modified
      tile is refused and named)
- [ ] T012 `specs/global/song-model.md` if the refusal reason belongs in the contract; regenerate
      `make controls-matrix`
- [ ] T013 `docs/hardware/checklist-018.md`: refusal message legibility and the lossless conversion on
      a real FM-1
- [ ] T014 `make test`, `make test-engine` (golden), `make docs-pdf`; then move this folder to
      `specs/complete/` and update `specs/STATUS.md`
