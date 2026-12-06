# Tasks: Slim the song-model name/raw buffers

**Input**: [spec.md](spec.md), [plan.md](plan.md)

## Phase 0: Foundation (measure then decide — blocks stories)

- [ ] T001 Confirm features 001–010 are `complete`/in-flight as expected and `docs/engine.md`
      numbers are current
- [ ] T002 Extend `tools/engine-mem.c` (`--breakdown`) to report per-record string bytes for each
      fixture (name/raw buffers vs payload)
- [ ] T003 Decision gate: choose pointerize-only vs full interning, and the record list, from the
      measurements; record the choice in this file and `docs/engine.md`

**Checkpoint**: pointerize-vs-intern and the target record list decided before implementation.

## Phase 1: User Story 1 — Slim records, byte-identical output (P1)

- [ ] T010 [US1] Pointerize (or intern) the fixed-size buffers in `host/song/song_model.h` +
      `song_model.c` (`bax_song_t`, `bax_instrument_t`, `bax_effect_t`, `bax_pat_token_t`,
      `bax_seq_item_t`, `bax_subpat_step_t`, sections/parts/forms/channels)
- [ ] T011 [US1] Update `host/song/song_parse.c` + `song_write.c` and `host/render/gameboy/gb_expand.c`
      to allocate/read the new shapes
- [ ] T012 [US1] Update `host/composer/` field readers in lockstep (`make test-composer` green)
- [ ] T013 [US1] Re-run `make test-engine` + golden comparison after every step;
      `host/tests/engine/golden.txt` unchanged

**Checkpoint**: largest fixture parses/compiles/writes byte-identical with a smaller model.

## Phase 2: User Story 2 — Clean free / determinism (P1)

- [ ] T020 [US2] Free/leak/determinism tests for interned/shrunk strings (zero live blocks,
      stable high-water, no double-free)
- [ ] T021 [US2] Re-measure with `make engine-mem`; record the reduced largest-fixture model
      high-water in `docs/engine.md`

## Phase 3: Hardware-validated (P1)

- [ ] T030 [US3] Self-test image runs on the FM-1; record reduced high-water and stack depth
- [ ] T031 [US3] Audio callback `MAX` re-measured (unchanged); rescue path intact
- [ ] T032 [US3] Fill `docs/hardware/checklist-011.md`; sign off

## Polish

- [ ] T900 Update `docs/engine.md` (and `firmware/README.md` if the pool constant changes)
- [ ] T901 Move this folder to `specs/complete/011-model-record-slimming/` and update
      `specs/STATUS.md`
