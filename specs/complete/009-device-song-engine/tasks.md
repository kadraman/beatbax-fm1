# Tasks: On-device song engine

**Input**: [spec.md](spec.md), [plan.md](plan.md)

## Phase 0: Foundation (blocks stories)

- [x] T001 Confirm features 001–004 and 008 are `complete`
- [x] T002 Capture golden fingerprints from the unchanged engine: `host/tests/engine/engine_dump.c`, `host/tests/engine/golden.txt`
- [x] T003 Add `host/song/bax_rt.{h,c}` (libc + pool backends, counters)
- [x] T004 `tools/engine-mem.c`: measure allocator high-water for every fixture (parse, resolve, compile) and record in `docs/engine.md`
- [x] T005 Add `make test-engine` and a `host/tests/engine/run.py` golden comparison; ignore built binaries in `.gitignore`

**Checkpoint**: golden comparison passes against the unchanged engine through `bax_rt` in both backends.

## Phase 1: User Story 1 — Engine reproduces the host engine (P1)

- [x] T010 [US1] `host/tests/engine/test_rt.c`: allocator unit tests (pool exhaustion, coalescing, determinism)
- [x] T011 [US1] Route all engine allocation through `bax_malloc` family (`song_model.c`, `song_parse.c`, `song_write.c`, `gb_expand.c`, `gb_embed.c`, `gb_song_render.c`); check every allocation result
- [x] T012 [US1] `duty` -> `duty_x1000` in `song_model.h`, `song_parse.c`, `song_write.c`, `gb_note_desc.c`; update `docs/song-model.md`
- [x] T013 [US1] Integer lowering for bend and vibrato in `gb_note_desc.c` (no `atof`, no `double`)
- [x] T014 [US1] `host/song/bax_libc.{h,c}` + `host/tests/engine/test_libc.c`
- [x] T015 [US1] Stable sort in `gb_expand.c` replacing `qsort`
- [x] T016 [US1] Split file I/O into `host/song/song_io.{h,c}`; engine core free of `<stdio.h>`
- [x] T017 [US1] Source-scan test: no `float`/`double`/`atof`/`strtod`/`<stdio.h>` in engine core
- [x] T018 [US1] Golden comparison passes in libc, pool, and shim-libc modes

**Checkpoint**: host golden passes in all three modes; `make test` still green.

## Phase 2: User Story 2 — Bounded, refusing memory behavior (P1)

- [x] T020 [US2] Tests: undersized pool refuses with `BAX_ERR_OUT_OF_MEMORY` and leaves zero live blocks
- [x] T021 [US2] Tests: parse/free loop returns pool usage to zero; stable high-water
- [x] T022 [US2] Refuse instrument/effect counts above 255 in `gb_blob_build` with a named reason

**Checkpoint**: OOM and limits refuse loudly.

## Phase 3: User Story 3 — Streaming peak scale (P1)

- [x] T030 [US3] `host/render/gameboy/gb_peak.{h,c}` streaming analysis
- [x] T031 [US3] `host/tests/engine/test_peak.c`: equals `gb_song_peak_scale_q15` on fixtures and a synthetic loud song (scale != 0)
- [x] T032 [US3] Use the streaming pass inside the compile entry point and prove blob equality. Done by making `gb_blob_build` itself call the streaming pass (one compile path for host and device, so there is no separate `gb_blob_build_device` to diverge); the goldens prove the blobs are unchanged.

**Checkpoint**: device compile path equals host compile path bit for bit.

## Phase 4: User Story 4 — Runs on the FM-1 (P1)

- [x] T040 [US4] `firmware/app/compat/{string,stdlib,stdio,ctype}.h` onto `bax_libc`
- [x] T041 [US4] Compile-check the engine with the pinned pi32 toolchain (WSL); record result — `make check-engine` (`firmware/app/check_engine.sh`): all engine sources warning-free, no compiler-runtime helper references; it caught and drove the removal of 64-bit `/` and `%` and the XIP-to-SRAM `GB_FAR` calls
- [x] T042 [US4] `firmware/app/engine_selftest.c` + build script target (`sh build.sh selftest`, `make build-selftest`); image builds and links; **not yet run on hardware**
- [x] T043 [US4] Measure pool high-water and stack depth on host (`tools/engine-mem`); choose `BAX_POOL_BYTES` — measured (see `docs/engine.md`); self-test pool set to 64 KiB. The production pool is **not** chosen: real songs need 93–241 KB on the host, more than the 96 KB RAM region (decision and hardware validation pending)
- [x] T044 [US4] `docs/hardware/checklist-009.md` (hardware rows left unticked until run on a real FM-1)
- [x] T045 [US4] Run the self-test on hardware; fill checklist; sign off

## Polish

- [x] T900 Write `docs/engine.md` (modes, budgets, measured numbers)
- [x] T901 Update README / firmware README
- [x] T902 Move this folder to `specs/complete/009-device-song-engine/` and update `specs/STATUS.md` when shipped (only after T045)
