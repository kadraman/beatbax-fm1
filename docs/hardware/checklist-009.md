# Hardware checklist — feature 009 on-device song engine

Record results before marking `specs/complete/009-device-song-engine/` **complete**.
All rows run and passing (host, build, and on a real FM-1).

Image: `make build-selftest` (WSL) -> `firmware/app/build/beatbax-fm1-009-selftest.bin`, then
package with the same Felucca OTA step as the player (see [`firmware/README.md`](../../firmware/README.md)).
The image paints `BEAT 009`, shows `RUNNING`, then rows `PARSE`, `WRITE`, `COMPILE`, `REFUSE`,
`REPEAT` (green = ok), `POOL`/`STACK` numbers, the canonical and blob fingerprints, and a
`PASS`/`FAIL` band. PLAY re-runs the test. The whole-song peak pass renders every frame of the
song, so it takes seconds; the watchdog is fed from the timer interrupt while it runs.

| # | Check | Pass / Fail | Notes |
|---|--------|-------------|-------|
| 1 | `make test-engine` passes (allocator, libc, OOM, peak, source scan, golden in libc / pool / shim modes, self-test data up to date) | PASS (host) | 38 fixtures byte-identical to the pre-009 engine |
| 2 | `make check-engine` compiles every engine source with pinned pi32 clang, no warnings, no compiler-runtime helpers | PASS (build) | ~25.8 KB code at `-Os`; pi32 `sizeof` table in [`../engine.md`](../engine.md) |
| 3 | `make build-selftest` links (no "relocation truncated"; `.ram_text` <= 24 KB, `.bss` <= 96 KB) | PASS (build) | `.text` 286 KB, `.ram_text` 12.9 KB, `.bss` 69 KB |
| 4 | Player image (`build.sh`) still links with the refactored renderer | PASS (build) | `.ram_text` 13.0 KB |
| 5 | Self-test image installs and boots to `BEAT 009` (5 boot-stage segments lit) | PASS | |
| 6 | Self-test shows **PASS** (all five rows green) | PASS | `CANON` = `D6C50628`, `BLOB` = `A22A5BDF` — both equal `engine_selftest_data.h`. All five rows green. |
| 7 | **REFUSE** row is green: the oversize song is refused with out-of-memory, pool left empty | PASS | `grassland_dash` refused with `BAX_ERR_OUT_OF_MEMORY`; pool left empty. |
| 8 | **Callback budget re-measured** on the player image after the `gb_stream_mix` refactor (`GB_DEBUG_CAPTURE=1 sh build.sh`, `MAX` readout); feature 004 baseline 1409 us of 2901 us | PASS | `MAX` = 1402 µs of 2901 µs (48.3%) — no regression from the mixer refactor. |
| 9 | Pool high-water (`POOL`) recorded: 34,992 B of 65,528 B | PASS | Matches the host estimate for `gb_sweep_demo` (35,902 B; device records are slightly smaller per `docs/engine.md`). |
| 10 | User-stack depth (`STACK`) recorded: 21,764 B of 24,320 B | PASS | No overflow (no red screen). Higher than the 17.9 KB host estimate — 89.5% of budget used; thin headroom for later features. |
| 11 | PLAY re-runs the test with identical results; no watchdog reset during the run | PASS | PLAY reproduced the same POOL/STACK/CANON/BLOB values. |
| 12 | Hold PLAY at power-on still enters ROM download mode (rescue path intact); reinstall of the 004 player or stock firmware succeeds | PASS | Hold-PLAY → UBOOT confirmed; 004 player / stock reinstalled successfully. |

## Open question for sign-off

The self-test pool is 64 KiB. Real songs need 93-241 KB on the host (`grassland_dash` 164 KB), more
than the linker's 96 KB RAM region can give. Rows 9 and 10 give the device-side numbers;
choosing the production pool (slimmer model, more validated RAM, or both) is a separate decision
recorded in [`../engine.md`](../engine.md).

## Session log

- Date: 2026-12-02
- Operator: kadraman
- Device serial / notes (flash `0x856014` or `0xB36014`):
- Toolchain path / version:
- Felucca pin / BSP SHA: `a4f007c9211ea5b37298c01ff6d73430fe2cb96a` → BSP `5942e68b89ab9ccd23f2c541d712ca38fe635f11`
- Image / package hash:
- Raw results: `POOL=34992 OF 65528`, `STACK=21764 OF 24320`, `CANON=D6C50628`, `BLOB=A22A5BDF`, PLAY repeat identical; player `MAX` = 1402 µs.

## Sign-off

- [x] All required rows passed.
- [x] Results linked from the feature issue or PR (issue #15).
