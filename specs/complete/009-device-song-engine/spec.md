---
title: "On-device song engine"
id: 9
slug: "device-song-engine"
status: complete
authors: ["kadraman"]
created: 2026-11-29
updated: 2026-12-02
issue: "https://github.com/kadraman/beatbax-fm1/issues/15"
area: song-model
---

# Feature Specification: On-device song engine

## Summary

Make the portable song engine (`.bax` parse, structured model, event expansion, compiled song blob, canonical `.bax` write) run on the FM-1 itself, from the **same C sources the host uses**, with no heap from libc, no floating point, and no stdio. The device can then hold an editable song model in RAM, compile it for the existing streaming renderer, and write canonical `.bax` back. This is the foundation that features 005 (composer), 006 (store/USB) and 007 (live record) consume.

## Problem

Feature 004 shipped a device player that streams a **build-time** compiled blob. The device has no `.bax` parser, no allocator and no floating point. The host engine (`host/song`, `host/render/gameboy/gb_expand.c`, `gb_embed.c`, `gb_note_desc.c`) depends on `malloc`/`realloc`/`free`, `stdio`, `strtol`/`atof`, `qsort`, and `float`/`double`.

Spec 005 requires an editable in-RAM model with live PLAY. Spec 006 requires parsing uploaded `.bax` and writing canonical `.bax` on SAVE. No existing spec owns this. The 004 plan only noted that on-device parse/write was "a feature 006 concern".

## User scenarios

### User Story 1 — Device engine reproduces the host engine exactly (Priority: P1)

**Why this priority**: Constitution IV and VI. A song edited or loaded on the device must behave and serialize exactly as on the host.

**Independent test**: Run the engine fingerprint tool over every tracked `.bax` fixture in libc mode, pool mode, and the freestanding-shim mode; output equals the golden file captured from the pre-009 engine.

**Acceptance scenarios**:

1. **Given** each fixture in `songs/`, **When** it is parsed, written canonically, and compiled at 44118 Hz, **Then** the canonical text hash and the blob hash equal `host/tests/engine/golden.txt` in every build mode.
2. **Given** an unsupported fixture, **When** it is parsed or compiled, **Then** it is refused with the same named reason as before 009.
3. **Given** the same input twice, **When** parsed and compiled, **Then** the output is byte-identical (stable event ordering, deterministic allocator).

### User Story 2 — Bounded, refusing memory behavior (Priority: P1)

**Why this priority**: Constitution II and IV. The device has a fixed budget; running out must never corrupt or silently simplify a song.

**Independent test**: Run a fixture in a pool that is too small.

**Acceptance scenarios**:

1. **Given** a pool smaller than a song needs, **When** the song is parsed or compiled, **Then** the engine refuses with `BAX_ERR_OUT_OF_MEMORY` and a named reason that includes the pool size, and no partial song is left allocated.
2. **Given** a song within the pool, **When** parsed and freed repeatedly, **Then** pool usage returns to zero and the high-water mark is stable.
3. **Given** any allocation failure inside the parser, **When** it occurs, **Then** the parser returns a refusal (never dereferences a failed allocation).

### User Story 3 — Device-side compile with no whole-song buffer (Priority: P1)

**Why this priority**: The offline peak-limit pass allocates a buffer the length of the song; the device cannot.

**Independent test**: Compare the streaming peak analysis to `gb_song_peak_scale_q15` on fixtures and on a synthetic loud song.

**Acceptance scenarios**:

1. **Given** a parsed song, **When** the device compiles it, **Then** the baked peak scale equals `gb_song_peak_scale_q15` exactly.
2. **Given** a song whose peak exceeds the ceiling, **When** compiled, **Then** the scale is non-zero and equals the offline value (fixtures all have scale 0, so a synthetic loud song is required).
3. **Given** the analysis pass, **When** it runs, **Then** it does not allocate memory proportional to song length.

### User Story 4 — Engine runs on the FM-1 (Priority: P1)

**Why this priority**: Host success does not prove SRAM, stack, or toolchain limits.

**Independent test**: Hardware checklist 009.

**Acceptance scenarios**:

1. **Given** the pinned pi32 toolchain, **When** the engine sources are compiled, **Then** they compile with no libc dependency beyond the memory functions the BSP provides.
2. **Given** the engine self-test image, **When** it boots, **Then** it parses an embedded `.bax`, compiles it, writes canonical text, and shows PASS only if the hashes equal values computed on the host.
3. **Given** the self-test, **When** it runs, **Then** peak pool use and stack depth are measured and recorded in the checklist.

### Edge cases

- Song needs more memory than the pool: refuse (US2).
- Event count exceeds the active-note pool: existing refusal `schedule exceeds active-note pool` is kept.
- More than 255 instruments or effects: blob stores indices as `uint8_t`; refuse with a named limit reason rather than truncate.
- Name or string longer than the model field: existing parser refusals are kept.
- Re-entrancy: the engine is not called from the audio callback or from interrupts.

## Requirements

### Functional requirements

- **FR-001**: The song engine MUST be one set of C99 sources shared by host and firmware. No parallel device implementation.
- **FR-002**: The engine MUST NOT use `float`, `double`, `atof`, `strtod`, or math library calls.
- **FR-003**: The engine MUST allocate only through `bax_malloc`/`bax_calloc`/`bax_realloc`/`bax_free` (`host/song/bax_rt.h`). The pool backend MUST be deterministic (first-fit, address order).
- **FR-004**: Engine core files MUST NOT include `<stdio.h>`; file I/O helpers live in separate host-only files.
- **FR-005**: The engine MUST NOT depend on libc string/number/format functions on the device beyond what `bax_libc` provides (`strlen`, `strcmp`, `strncmp`, `strchr`, `strstr`, `strncpy`, `strtol`, `atoi`, `snprintf`/`vsnprintf` for `%s %d %u %c %zu %%`, `isalnum`/`isalpha`/`isdigit`/`toupper`).
- **FR-006**: Instrument pulse duty MUST be stored as an integer (`duty_x1000`, percent × 1000, exact for decimal input of up to three fractional digits). The song model's semantics do not change; only the stored representation. Canonical output for duty values `12.5`, `25`, `50`, `75` MUST be unchanged.
- **FR-007**: Event ordering MUST be a stable sort by `(start, channel, original index)`.
- **FR-008**: The compile step MUST compute the peak-limit scale with a streaming pass that does not allocate memory proportional to song length, and MUST equal the offline scale exactly.
- **FR-009**: Every allocation failure MUST produce a refusal with `BAX_ERR_OUT_OF_MEMORY`; NULL results MUST be checked at every allocation site in the parser, model, expander and compiler.
- **FR-010**: Existing refusal reasons for unsupported constructs MUST be preserved verbatim.
- **FR-011**: The engine MUST NOT be called from the audio callback.
- **FR-012**: Memory budget (pool size) and stack depth MUST be measured and recorded; the pool size is a build-time constant chosen from measured fixture high-water marks, not a guess.

### Non-goals

- Editing operations on the model (feature 005).
- Flash storage and USB transfer (feature 006).
- Enabling the FPU or any floating point on device.
- New `.bax` syntax or new chips.
- Changing blob format (`GB_BLOB_VERSION` stays 4).

## Success criteria

- **SC-001**: All tracked fixtures reproduce `host/tests/engine/golden.txt` in libc, pool, and freestanding-shim modes (automated).
- **SC-002**: A source scan test proves no `float`/`double`/`atof`/`strtod` or `<stdio.h>` in the engine core files (automated).
- **SC-003**: The streaming peak scale equals the offline scale on all fixtures and on a synthetic song with scale != 0 (automated).
- **SC-004**: The engine compiles with the pinned pi32 toolchain (automated build check) and the self-test image reports PASS on hardware (checklist-009).
- **SC-005**: Measured peak pool use and stack depth for the largest fixture are recorded in `docs/engine.md` and `docs/hardware/checklist-009.md`.

## Assumptions

- Features 001–004 and 008 are complete and unchanged.
- Fixtures in `songs/` are the compatibility oracle; BeatBax CLI 0.6.2 is installed on the maintainer machine.
- The linker-allocated 96 KB `RAM` region is the initial budget. Using more of the 512 KB SRAM requires a measured, hardware-verified change to `firmware/app/app.ld` and is a separate decision.

## Open questions

- Final pool size: decided from `tools/engine-mem` measurements in plan phase P0; any value above the current linker headroom needs hardware verification before it ships.
- Whether `gb_ev_t` (two 64-byte name fields per raw event) must be slimmed to fit the budget; decided from the measurements. Slimming must not change output (golden file).

## References

- [specs/global/song-model.md](../../global/song-model.md)
- [specs/global/audio.md](../../global/audio.md)
- [specs/global/hardware.md](../../global/hardware.md)
- [specs/complete/004-device-player/plan.md](../../complete/004-device-player/plan.md)
