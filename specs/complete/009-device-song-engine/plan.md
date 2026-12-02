# Implementation Plan: On-device song engine

**Spec**: [spec.md](spec.md) | **Date**: 2026-11-29 | **Branch**: `feat/009-device-song-engine`

## Summary

Port the existing host engine to the device without forking it. The work is (1) a tiny runtime (`bax_rt`: allocator + libc-free helpers), (2) removing float and stdio from engine core, (3) a streaming peak-scale pass, (4) a deterministic stable sort, and (5) proof by golden fingerprints on the host and a self-test image on hardware.

Strategy: capture goldens from the **unchanged** engine first (done: `host/tests/engine/golden.txt`), then change the engine in small steps, re-running the golden comparison after each step.

## Technical context

- **Packages / surfaces**: `host/song/`, `host/render/gameboy/`, `host/tests/engine/`, `tools/`, `firmware/app/` (self-test image, compat headers), `docs/`.
- **Languages**: C99.
- **Testing**: host golden fingerprints in three modes; host unit tests for allocator, libc shim, streaming peak; pi32 compile check under WSL; hardware checklist 009.
- **Client profile**: both (host sources, firmware self-test).
- **Performance / constraints**: engine runs on the main loop only; pool size and stack depth are measured; audio callback untouched.

## Constitution Check

- [x] No invented `.bax` syntax or undocumented BeatBax behavior: parser surface unchanged; refusals preserved verbatim.
- [x] Song model / expansion / timing impact identified: model field `duty` (float) becomes `duty_x1000` (integer); semantics unchanged. Expansion ordering made explicitly stable (ties were previously unspecified). Both are covered by golden fingerprints for all fixtures. Impact on downstream: `gb_note_desc.c` (reads duty), `song_write.c`, `song_parse.c`, docs/song-model.md.
- [x] Chip voices remain isolated: no chip semantics added to the song model.
- [x] Determinism and BeatBax compatibility preserved: golden hashes of canonical text and blobs must be unchanged.
- [x] Audio callback rules respected: no engine call, no allocation, in the callback; the streaming peak pass runs on the main loop and uses the same renderer code.
- [x] UI remains graphical: N/A (no UI).
- [x] Licensing boundary respected: engine sources stay Apache-2.0 and do not link Felucca. The firmware self-test links Felucca (GPL).
- [x] Tests planned for new behavior.

**Exceptions**: none.

## Project structure

```
host/song/bax_rt.{h,c}                 # allocator (libc + pool backends), counters
host/song/bax_libc.{h,c}               # libc-free string/number/printf subset (device + test)
host/song/song_io.{h,c}                # host-only file I/O (parse_file, write_file) split out of core
host/song/song_model.{h,c}             # duty_x1000; bax_malloc family
host/song/song_parse.c                 # no float, no stdio, OOM-checked allocations
host/song/song_write.c                 # no float, no stdio
host/render/gameboy/gb_expand.c        # bax_malloc family; stable sort
host/render/gameboy/gb_note_desc.c     # integer bend/vibrato lowering
host/render/gameboy/gb_embed.c         # bax_malloc family; index-range refusal
host/render/gameboy/gb_peak.{h,c}      # streaming peak-scale analysis
host/tests/engine/                     # engine_dump, golden.txt, test_rt, test_libc, test_peak, run script
tools/engine-mem.c                     # measure pool high-water + stack for fixtures
firmware/app/compat/{string,stdlib,stdio,ctype}.h   # pi32 shims onto bax_libc
firmware/app/engine_selftest.c         # on-device self-test image
docs/engine.md                         # budgets, modes, measured results
docs/hardware/checklist-009.md
```

## Implementation

### Host / song model

1. `bax_rt`: allocator with two backends, counters, `bax_strdup`.
2. Replace `malloc/calloc/realloc/free/strdup` in `song_model.c`, `song_parse.c`, `song_write.c`, `gb_expand.c`, `gb_embed.c`, `gb_song_render.c` with the `bax_` family. Check every allocation result (the parser currently dereferences `bax_song_add_*` results unchecked).
3. `duty` -> `duty_x1000`; parse with an integer decimal parser; write `%d` when whole, otherwise one decimal as before.
4. Integer lowering in `gb_note_desc.c`: bend semitones (Q16), bend delay/time (ms), vibrato rows to ms. Same results for all fixtures (golden).
5. `bax_libc`: `strlen strcmp strncmp strchr strstr strncpy strtol atoi vsnprintf snprintf isalnum isalpha isdigit toupper` plus a stable merge sort used by `gb_expand.c` in place of `qsort`.
6. Split file I/O into `song_io.c` so engine core has no `<stdio.h>`.

### Firmware / platform

- `firmware/app/compat/*.h` map the standard names to `bax_libc` on the pi32 build. The BSP already supplies `memset/memcpy/memcmp`.
- `engine_selftest.c`: pool in `.bss`, embedded `.bax`, parse + write + compile, compare hashes to host-computed constants, show PASS/FAIL graphically, report pool high-water and stack depth.

### Audio / renderer

- `gb_peak.c`: run the shared streaming renderer over the schedule with an unclamped mix accumulator and track `max(|sample|)`, producing the same Q15 scale as `gb_song_peak_scale_q15`. Uses the renderer's existing per-channel note machinery; no buffer proportional to song length.

### Documentation updates

- `docs/song-model.md`: `duty` storage change; limits and refusal reasons for device (memory, index range).
- `docs/engine.md`: modes, budgets, measured numbers.
- `specs/global/hardware.md` memory table updated if the pool region changes.

## Testing strategy

### Unit tests

- `test_rt`: pool alloc/free/realloc, coalescing, exhaustion returns NULL, determinism (same sequence -> same addresses), counters.
- `test_libc`: each function against the system libc on edge inputs (including `snprintf` truncation return values).
- `test_peak`: streaming vs offline scale on fixtures and a synthetic loud song.

### Integration / CLI comparison

- Golden fingerprint run in three modes (libc, pool of measured size, shim libc). Existing `make test` suites unchanged and still passing.
- Source scan test for forbidden tokens in engine core.
- `beatbax verify` over canonical output continues via `tools/verify-bax.py`.

### Hardware / QA

- `docs/hardware/checklist-009.md`: self-test PASS, measured pool high-water and stack, no watchdog reset, audio callback unaffected.

## Migration and compatibility

- Host API: `bax_instrument_t.duty` (float) is removed in favour of `duty_x1000`; no external consumers exist. Parser and writer behavior for supported input is unchanged (golden).
- No `.bax` or blob format change.

## Open implementation questions

- Pool size and whether `gb_ev_t` is slimmed: **measured, still open.** `tools/engine-mem` shows the parsed model dominates (a 1.2 KB `.bax` needs ~24 KB; `grassland_dash` 164 KB; largest fixture 241 KB), more than the 96 KB linker RAM region. The self-test uses a 64 KiB pool. Slimming the model records (name/raw buffers) and/or validating more AC791N RAM is a decision for a follow-up spec; see `docs/engine.md`.
- Whether the streaming peak pass is fast enough to run synchronously at PLAY: measure on hardware; if too slow it is sliced across main-loop iterations (still deterministic). The self-test runs it on a 538,570-frame song and feeds the watchdog from the timer ISR.

## Implementation notes (findings that changed the plan)

- The pi32 toolchain has no 64-bit divide helper reachable from flash, so engine code uses `bax_udivmod64` instead of `/` and `%` on 64-bit operands; `make check-engine` rejects any reference to `__*di3`.
- The pi32 `call` cannot span XIP <-> SRAM, so flash-resident engine code calls the SRAM renderer through `GB_FAR(fn)` (volatile function pointer; `-DGB_FAR_CALLS` in the firmware build). The link fails with "relocation truncated" if a direct call slips in.
- `gb_stream_mix` (shared by the audio callback and the peak pass) is now one SRAM function instead of being forced inline; the audio callback budget must be re-measured on hardware (checklist-009 row 8).
- `gb_fingerprint.{h,c}` holds the FNV-1a fingerprints so the host golden test and the on-device self-test compute identical values.
