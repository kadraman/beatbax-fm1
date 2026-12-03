# Tasks: Drum sequencing and macro envelopes

**Input**: [spec.md](spec.md), [plan.md](plan.md)

## Phase 0: Foundation (blocks stories)

- [ ] T001 Confirm features 005 and 009 are `complete` and the model fields (`inst_override`, `pitch_env`, `vol_env`) round-trip unchanged
- [ ] T002 Golden/round-trip baseline: confirm fixtures with `inst(...)` and `pitch_env`/`vol_env` already round-trip idempotently

**Checkpoint**: baseline green before any edit-op work.

## Phase 1: User Story 1 — Per-tile instrument override (P1)

- [ ] T010 [US1] `edit_seq_set_inst` / `edit_seq_clear_inst` in `host/composer/edit.{h,c}`
- [ ] T011 [US1] Chain page tile instrument selector (UI + controls label)
- [ ] T012 [US1] Canonical write emits `pattern:inst(name)`; clear falls back to channel default
- [ ] T013 [US1] Host tests: set/clear round-trip + verify

**Checkpoint**: channel-4 tile overrides author + verify.

## Phase 2: User Story 2 — Macro-envelope editing (P1)

- [ ] T020 [US2] Macro-envelope edit ops for `pitch_env`/`vol_env` (add/adjust/remove, loop point)
- [ ] T021 [US2] Macro-envelope editor UI (graph) on the instrument page(s)
- [ ] T022 [US2] Preserve `duty_env`/`arp_env` verbatim through any edit
- [ ] T023 [US2] Host tests: envelope ops + round-trip + verify

**Checkpoint**: kick/snare/hat authorable on-device.

## Polish

- [ ] T900 Regenerate `docs/ui/controls-matrix.md`; update `firmware/README.md`
- [ ] T901 Fill `docs/hardware/checklist-012.md`; sign off
- [ ] T902 Move this folder to `specs/complete/012-drum-sequencing/` and update `specs/STATUS.md`
