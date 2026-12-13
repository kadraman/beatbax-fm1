# Tasks: Classic Song screen — a landing page

**Input**: [spec.md](spec.md), [plan.md](plan.md) · Issue [#36](https://github.com/kadraman/beatbax-fm1/issues/36)

## Phase 0: Foundation

- [ ] T001 Confirm `GLO` edits tempo (K3) and steps per bar (K4) for every song shape, and that the
      tutorial/guide teach `GLO` for both (`scale_global_knob()` map)
- [ ] T002 Branch `feat/018-classic-song-slimming`; `make test-composer` green before the change

**Checkpoint**: `GLO` is verified as the single home for tempo and steps per bar.

## Phase 1: US1 — the home screen states the song (P1)

- [ ] T003 `controls.c`: classic `PG_SONG` K1-K4 = `CHANNEL`, `INSTRUMENT`, `UNUSED HERE`,
      `UNUSED HERE`; keep the structured map untouched
- [ ] T004 `composer.c` `song_knob()`: classic K1 = `select_channel()`, K2 =
      `edit_channel_set_inst()`, K3/K4 through the unused gate (no local toasts)
- [ ] T005 `screens.c` `screens_knob_value()`: classic K1 = `CH n`, K2 = instrument name, K3/K4 blank
- [ ] T006 `test_composer.c`: strip labels, blank unused values, `GLO` tempo/steps still editing, and
      a classic song whose channel has no instrument answers the named toast on K2

**Checkpoint**: no value is editable from two pages, and the strip matches the table.

## Phase 2: US2 — conversion stays one press (P1)

- [ ] T007 `test_composer.c`: `SEL` converts in place and the strip switches to the builder map with no
      reload; `HOME` from another screen lands on the builder
- [ ] T008 `composer.c`: on a refused conversion (lossless-conversion FR-001) show the named reason and
      keep the classic face

**Checkpoint**: the only unique job on the screen still works in one press.

## Phase 3: Docs, frames, hardware

- [ ] T009 `docs/beatbax-fm-guide.md` / `docs/beatbax-fm1-tutorial.md`: classic strip section, the
      "five screens" table row, and the `GLO` tempo/steps sentence
- [ ] T010 `specs/global/ui.md`: classic Song map; `make controls-matrix`; `make canvas-doc`
      (`song-classic.png`)
- [ ] T011 `docs/hardware/checklist-018.md`: strip, unused responses, conversion on a real FM-1
- [ ] T012 `make test`, `make test-engine` (golden), `make docs-pdf`; then move this folder to
      `specs/complete/` and update `specs/STATUS.md`
