# Tasks: Production song-memory budget

**Input**: [spec.md](spec.md), [plan.md](plan.md)

## Phase 0: Foundation (measure then decide — blocks stories)

- [ ] T001 Confirm features 001–004, 008, and 009 are `complete` and `docs/engine.md` numbers are current
- [ ] T002 Extend `tools/engine-mem.c` to report per-record-type counts and bytes for each fixture
- [ ] T003 Record the device-side `sizeof` table for every model/engine record (`sh firmware/app/check_engine.sh`)
- [ ] T004 Decision gate: choose the lever(s) — slim model, validate more SRAM, or both — from the
      measurements; record the choice and target pool size in this file and `docs/engine.md`

**Checkpoint**: lever(s) and target budget decided and written down before implementation.

## Phase 1: User Story 1 — Real songs fit (P1)

- [ ] T010 [US1] Slim the model records / intern strings as decided (`host/song`, `host/render/gameboy`)
- [ ] T011 [US1] Re-run `make test-engine` and the golden comparison after every slimming step;
      `host/tests/engine/golden.txt` unchanged
- [ ] T012 [US1] If validating RAM: extend `firmware/app/app.ld` `RAM` and add a write/read stress test
- [ ] T013 [US1] Set production `BAX_POOL_BYTES` from the measured device high-water (with headroom)

**Checkpoint**: largest fixture parses/compiles/writes on-device, byte-identical to host.

## Phase 2: User Story 2 — Bounded refusal preserved (P1)

- [ ] T020 [US2] Oversized-pool refusal test: named reason, zero live blocks (host + self-test)

## Phase 3: User Story 3 — Hardware-validated (P1)

- [ ] T030 [US3] Self-test image runs on the FM-1; record high-water and stack for the largest fixture
- [ ] T031 [US3] Audio callback `MAX` re-measured (unchanged) and rescue path intact
- [ ] T032 [US3] Fill `docs/hardware/checklist-010.md`; sign off

## Polish

- [ ] T900 Update `docs/engine.md`, `firmware/README.md`, and `specs/global/hardware.md` (if the RAM region changed)
- [ ] T901 Move this folder to `specs/complete/010-production-memory-budget/` and update `specs/STATUS.md`
