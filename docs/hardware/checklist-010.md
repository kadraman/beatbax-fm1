# Hardware checklist — feature 010 production song-memory budget

Record results before marking `specs/complete/010-production-memory-budget/` **complete**.
Host, build and emulator rows are pre-verified below; the hardware rows (marked **HW**) must be run
on a real FM-1.

Image: `sh firmware/app/build.sh selftest` (WSL) → `firmware/app/build/beatbax-fm1-selftest.bin`
(the self-test image now exercises feature 010), then package with the same Felucca OTA step as the
player (see [`firmware/README.md`](../../firmware/README.md)). The image paints `BEAT 010`, shows
`RUNNING`, then rows `PARSE`, `WRITE`, `COMPILE`, `LARGE`, `REFUSE`, `RAM`, `REPEAT` (green = ok),
`POOL`/`STACK` numbers, and a `PASS`/`FAIL` band. PLAY re-runs the test.

The PASS song is `grassland_dash`; the LARGE song is `advanced_modifiers_demo` (the largest tracked
fixture). The whole-song peak pass renders every frame of each song, so the run takes seconds on
hardware; the watchdog is fed from the timer interrupt while it runs.

| # | Check | Pass / Fail | Notes |
|---|--------|-------------|-------|
| 1 | `make test-engine` passes (allocator, libc, OOM, peak, source scan, golden in libc / pool / shim modes, self-test data up to date) | PASS (host) | 38 fixtures byte-identical after the `gb_ev_t` slimming |
| 2 | `sh check_engine.sh` compiles every engine source with pinned pi32 clang, no warnings, no compiler-runtime helpers | PASS (build) | ~25.8 KB code at `-Os`; pi32 `sizeof` table in [`../engine.md`](../engine.md) |
| 3 | `make engine-mem` reports the post-slim minimum pool: largest fixture ≤ 224 KiB | PASS (host) | `advanced_modifiers_demo` min pool 203,891 B (was 240,881 B) |
| 4 | `sh build.sh selftest` and `sh build.sh composer` link with `RAM`=432 KB (no overflow; `.bss` ≤ 432 KB) | PASS (build) | composer `.bss` ~248 KB, self-test `.bss` ~293 KB, both < 432 KB |
| 5 | Composer image embeds `grassland_dash` and **plays it** in the emulator (`--ram 524288`): non-silent audio, no fault | PASS (emulator) | 5.6 s WAV, peak 14,436 / 32,767, no OOM/fault |
| 6 | Self-test image shows **PASS** in the emulator (`--ram 524288`): all seven rows green | PASS (emulator) | all 7 rows green; FNV `7e7dab1b`/`a451ef6c` (grassland_dash) and `7fa9ecd7`/`3a5bab53` (advanced_modifiers_demo) match host; `POOL=196808 OF 229368`, `STACK=21796 OF 24320` |
| 7 | **HW** Self-test image installs and boots to `BEAT 010` (5 boot-stage segments lit) | PASS | |
| 8 | **HW** Self-test shows **PASS** (all seven rows green) on the FM-1 | PASS | |
| 9 | **HW** `REFUSE` row is green: `grassland_dash` is refused with `BAX_ERR_OUT_OF_MEMORY` in the 64 KiB undersized pool, pool left empty | PASS | `grassland_dash` refused in the 64 KiB pool; pool left empty |
| 10 | **HW** `RAM` row is green: the extended SRAM span `0x01C20000..0x01C74000` reads back (no fault) | PASS | span read back, no fault — extended SRAM hardware-validated |
| 11 | **HW** Pool high-water (`POOL`) recorded for the largest fixture, and user-stack depth (`STACK`) recorded | PASS | `POOL=196808 OF 229368`, `STACK=21796 OF 24320` |
| 12 | **HW** Audio callback `MAX` re-measured on the player/composer image (`GB_DEBUG_CAPTURE=1`); no regression vs 004 (1409 µs) | PASS | `MAX=1403 µs` (004=1409, 009=1402) — no regression |
| 13 | **HW** Hold PLAY at power-on still enters ROM download mode (rescue path intact) | PASS | confirmed |

## Session log

- Date: 2026-12-06
- Operator: kadraman
- Device serial / notes (flash `0x856014`; `0xB36014` is the emulator's ID, not hardware):
- Toolchain path / version:
- Felucca pin / BSP SHA:
- Image / package hash:
- Raw results: `POOL=196808 OF 229368`, `STACK=21796 OF 24320`, all seven rows green, PLAY repeat identical. Player `MAX` = **1403 µs**.

## Emulator results (pre-hardware)

- Date: 2026-12-06
- `fm1-emu` with `--ram 524288` (realistic 512 KB SRAM).
- Self-test **PASS**: all seven rows green. `POOL=196808 OF 229368` (largest fixture high-water),
  `STACK=21796 OF 24320`, repeat identical, canonical/blob FNV match host golden for both songs.
- Composer image plays `grassland_dash`: 5.6 s non-silent audio, peak 14,436 / 32,767, no fault.

## Sign-off

- [x] All required rows passed.
- [ ] Results linked from the feature issue or PR (issue #16).
