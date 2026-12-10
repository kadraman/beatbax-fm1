# Song engine on the device (feature 009)

The song engine is the C code that turns `.bax` text into a structured model, expands it into
a timed event schedule, compiles the playable song blob, and writes canonical `.bax` back.
It lives in [`host/song/`](../host/song/) and [`host/render/gameboy/`](../host/render/gameboy/)
and is compiled **unchanged** for the host tools and for the FM-1 firmware. Spec:
[`specs/complete/009-device-song-engine/`](../specs/complete/009-device-song-engine/).

Status: **complete**. Host, build, golden and hardware checks all pass
([checklist-009](hardware/checklist-009.md), all rows ticked; self-test PASS on the FM-1).

## What the engine may use

| Need | Engine API | Notes |
|------|------------|-------|
| Allocation | `bax_malloc` / `bax_calloc` / `bax_realloc` / `bax_free` / `bax_strdup` ([`bax_rt.h`](../host/song/bax_rt.h)) | The only allocator. Every result is checked. |
| String/number helpers | `bax_strlen`, `bax_strcmp`, `bax_strtol`, `bax_snprintf`, `bax_isalpha`, ... ([`bax_libc.h`](../host/song/bax_libc.h)) | With `-DBAX_FREESTANDING` the standard names are macros onto these. |
| Decimals | `bax_decimal_scaled(s, mul, round_half_up)` | Exact integer parse of `[+-]digits[.digits]` (no exponent, at most 9 fraction digits). Replaces `atof`. |
| 64-bit divide | `bax_udivmod64` | The pi32 toolchain emits `__divdi3`/`__udivdi3` calls it cannot link from flash. |
| Sorting | `bax_stable_sort` | Stable merge sort, replaces `qsort` (tie order was unspecified). |
| Memory ops | `memset` / `memcpy` / `memcmp` | Provided by the BSP (`libc.c`) on the device. |
| File I/O | [`song_io.h`](../host/song/song_io.h) | Host only; the engine core does not include `<stdio.h>`. |

No `float`/`double`, no `<stdio.h>`, `<stdlib.h>`, `<ctype.h>`, `<math.h>`, no raw `malloc`/`free`
in engine core. `host/tests/engine/scan.py` enforces this (and has a self-test of the scanner).

## Allocator modes

`bax_rt` has two backends, chosen at run time.

- **libc** (default on the host): wraps `malloc`/`free`.
- **pool** (the device, and the host tests that mimic it): first-fit allocator over one
  caller-supplied, 8-byte-aligned buffer. Blocks carry an 8-byte `{size, state}` header on every
  platform, so layout and exhaustion points are identical on host and device. Allocation order is
  address order, so the same input always yields the same layout. Exhaustion returns `NULL`; the
  engine refuses with `BAX_ERR_OUT_OF_MEMORY` / `"song exceeds device memory"` and frees what it
  had built (`bax_mem_live_blocks() == 0` afterwards — tested).

Counters (`bax_mem_in_use`, `bax_mem_high_water`, `bax_mem_live_blocks`, `bax_mem_failed`) are
how the budgets below were measured.

## Equivalence with the old host engine

`host/tests/engine/golden.txt` holds one fingerprint line per fixture (canonical-text length
and FNV-1a, compiled blob event count, frame count, peak scale and FNV-1a) captured from the
engine **before** feature 009. `make test-engine` requires the refactored engine to reproduce all
38 lines byte for byte in three builds:

1. libc allocator,
2. pool allocator (4 MiB),
3. freestanding shim (`-DBAX_FREESTANDING -Ifirmware/app/compat`, no libc in the engine).

Fingerprints come from [`gb_fingerprint.c`](../host/render/gameboy/gb_fingerprint.c), which the
on-device self-test also uses. Other 009 tests: allocator unit tests (`test_rt`), libc subset vs
the C library (`test_libc`), undersized-pool sweeps (`test_oom`), streaming peak scale vs the
offline `gb_song_peak_scale_q15` (`test_peak`). The existing suites (`make test`) also pass.

Behavior notes that follow from removing floating point:

- Duty is stored as `duty_x1000` and parsed as decimal rounded half up. Bend/vibrato timing is
  lowered with integer round-half-up. The goldens show no fixture changed.
- The song blob peak scale is computed by a streaming pass (`gb_stream_peak_abs`), O(1) memory,
  equal to the offline scale for every fixture and for synthetic loud songs.
- `gb_blob_build` refuses more than 255 instruments or effects (indices are one byte).

## Memory budgets (measured)

`tools/engine-mem` (run `make engine-mem`) runs parse -> write -> compile on every fixture under a
pool and binary-searches the smallest pool that succeeds. **These are x86-64 numbers.** The
engine's large structures are almost the same size on the 32-bit device (pi32v2 `sizeof`, from
`sh check_engine.sh`, vs host):

| Type | Device | Host |
|------|-------:|-----:|
| `bax_song_t` | 3420 | 3592 |
| `bax_instrument_t` | 556 | 600 |
| `bax_pat_token_t` | 152 | 152 |
| `bax_seq_item_t` | 456 | 456 |
| `bax_effect_t` | 360 | 360 |
| `gb_song_inst_t` | 844 | 844 |
| `gb_stream_t` | 9012 | 9080 |

so the host minimum pool is a close (slightly high) estimate for the device. It is still an
estimate until the self-test reports real numbers.

Over the 28 fixtures in `songs/` (largest values):

| Quantity | Largest | Fixture |
|----------|--------:|---------|
| Parse high-water | 181,368 B | `advanced_modifiers_demo` |
| Compile high-water | 198,520 B | `advanced_modifiers_demo` |
| Minimum pool (incl. 8 B headers) | 203,891 B | `advanced_modifiers_demo` |
| Main-thread stack depth | 17,876 B | `gb_dcm_demo` |

Feature 010 slimmed the expansion transient: `gb_ev_t` (the raw per-event record built while
expanding a song) held two 64-byte name buffers — 128 of its 148 bytes. Replacing them with the
resolved `inst_index`/`fx_index` ints (28 B/event) cut the compile high-water from 236,920 B to
198,520 B and the minimum pool from 240,881 B to 203,891 B, with all 38 golden fingerprints
byte-identical.

Representative minimum pools (post-slim): `gb_uge_note_demo` 23 KB, `gb_sweep_demo` 36 KB,
`tutorial_groove` 64 KB, `grassland_dash` 103 KB, `advanced_modifiers_demo` 204 KB. The pool is
still dominated by the parsed model, not the source text: a 1.2 KB `.bax` needs about 24 KB of
model because instruments, pattern tokens and sequence items are fixed-size records (hundreds of
bytes each, mostly name/raw-text buffers). Interning those model name/raw buffers is identified
as a further optimization but deferred (it crosses the parser/writer/composer stable core).

### What this means for the device

- **Feature 010 chose the production budget.** The linker `RAM` region is extended from 96 KB to
  **432 KB** (`firmware/app/app.ld`, up to the user-stack guard at `0x01C74000`), and the
  production pool is **224 KiB** (`BAX_POOL_BYTES` in `engine_selftest.c` and `composer_app.c`).
  That fits `grassland_dash` (103 KB) and the largest fixture (204 KB) with headroom. The extended
  span `0x01C20000..0x01C74000` is hardware-validated by
  [`checklist-010`](hardware/checklist-010.md) (the self-test `RAM` row walks it and reads it back).
  Device-side high-water measured in the emulator (32-bit records, `--ram 524288`):
  `grassland_dash` **99,240 B**, largest fixture **196,808 B** of 229,368 B — so the 224 KiB pool
  leaves ~32 KB headroom at the top.
- **The engine refuses cleanly.** A song larger than the pool is refused with
  `BAX_ERR_OUT_OF_MEMORY` / `"song exceeds device memory"`; the self-test proves this by re-running
  the PASS song in a 64 KiB undersized pool.
- **User stack is 24,320 B** (`_ustack_lo`..`_ustack_top`). The host deepest run is 17.9 KB, of
  which the 9 KB `gb_stream_t` in the peak pass is the largest frame, so headroom is thin. The
  self-test paints the stack and measures the real depth on hardware (009 measured 21,764 B,
  89.5% of budget).

## Build facts (pi32, from `sh check_engine.sh` / `sh build.sh selftest`)

- All nine engine core sources compile warning-free with pinned pi32 clang at `-Os`, total
  about 25.8 KB of code, with no references to compiler runtime helpers.
- Self-test image: `.text` 286 KB of 581 KB XIP, `.ram_text` 12.9 KB of 24 KB, `.bss` 69 KB of 96 KB.
- Player image (feature 004) still builds; `.ram_text` is 13.0 KB.

## Placement rules (XIP vs SRAM)

The pi32 `call` instruction cannot span the XIP <-> SRAM gap. The renderer stays in `.ram_text`
(`GB_RAMFN`); engine code runs from flash and reaches it with `GB_FAR(fn)(...)` (a volatile
function-pointer call, like the BSP's `FL_FAR`; active when built with `-DGB_FAR_CALLS`). Calls
the engine makes into the renderer: `gb_noise_note_poly`, `gb_note_begin_desc`, `gb_note_step`,
`gb_stream_init`, and the shared mixer used by the peak pass. The link fails with
"relocation truncated" if a direct call slips in, so `sh build.sh selftest` is the check.

The audio callback is unchanged in behavior, but the shared mixer is now one SRAM function called
from `gb_stream_render_block` instead of being inlined. Re-measured on hardware: **1402 us of
2901 us** (48.3%), no regression from feature 004 (1409 us) — checklist-009 row 8.

## Commands

```
make test-engine      allocator, libc, OOM, peak, source scan, golden (libc, pool, shim),
                      self-test data up to date
make engine-mem       memory table for all fixtures
sh firmware/app/check_engine.sh    pi32 compile check (WSL; JIELI_TOOLCHAIN)
sh firmware/app/build.sh selftest  self-test image (WSL)
python tools/gen-selftest-data.py   regenerate firmware/app/engine_selftest_data.h
```
