# Tasks: Production song-memory budget

**Input**: [spec.md](spec.md), [plan.md](plan.md)

## Phase 0: Foundation (measure then decide — blocks stories)

- [x] T001 Confirm features 001–004, 008, and 009 are `complete` and `docs/engine.md` numbers are current
- [x] T002 Extend `tools/engine-mem.c` to report per-record-type counts and bytes for each fixture (`--breakdown`)
- [x] T003 Record the device-side `sizeof` table for every model/engine record (`sh firmware/app/check_engine.sh`)
- [x] T004 Decision gate: choose the lever(s) — slim model, validate more SRAM, or both — from the
      measurements; record the choice and target pool size in this file and `docs/engine.md`
      → **Decision: both** (extend `RAM` to 432 KB + slim the `gb_ev_t` transient); pool = **224 KiB**
      (recorded in [plan.md](plan.md) "Phase 0 decision").

**Checkpoint**: lever(s) and target budget decided and written down before implementation. ✅

## Phase 1: User Story 1 — Real songs fit (P1)

- [x] T010 [US1] Slim the model records / intern strings as decided (`host/render/gameboy/gb_expand.c`:
      `gb_ev_t` name buffers → resolved `inst_index`/`fx_index`). Deeper model-record interning is
      identified but deferred (crosses the parser/writer/composer stable core).
- [x] T011 [US1] Re-run `make test-engine` and the golden comparison after every slimming step;
      `host/tests/engine/golden.txt` unchanged (38 fixtures × libc/pool/shim).
- [x] T012 [US1] Extend `firmware/app/app.ld` `RAM` to 432 KB and add a write/read stress test
      (`ram_stress_ok` in `engine_selftest.c`).
- [x] T013 [US1] Set production `BAX_POOL_BYTES` = 224 KiB (self-test + composer) and embed
      `grassland_dash` as the composer start song + self-test PASS song.

**Checkpoint**: largest fixture parses/compiles/writes on-device, byte-identical to host. (emulator-validated; hardware pending)

## Phase 2: User Story 2 — Bounded refusal preserved (P1)

- [x] T020 [US2] Oversized-pool refusal test: named reason, zero live blocks (host `test_oom` + self-test
      refusal via the 64 KiB undersized pool).

## Phase 3: User Story 3 — Hardware-validated (P1)

- [x] T030 [US3] Self-test image runs on the FM-1; record high-water and stack for the largest fixture
      (`POOL=196808 OF 229368`, `STACK=21796 OF 24320`, all seven rows green)
- [x] T031 [US3] Audio callback `MAX` re-measured (`1403 µs`, vs 004 1409 / 009 1402) and rescue path intact
- [x] T032 [US3] Fill `docs/hardware/checklist-010.md`; sign off

## Polish

- [x] T900 Update `docs/engine.md`, `firmware/README.md`, and `specs/global/hardware.md` + `memory.md`
      (RAM region changed to 432 KB)
- [x] T901 Move this folder to `specs/complete/010-production-memory-budget/` and update `specs/STATUS.md`
