---
title: "Production song-memory budget"
id: 10
slug: "production-memory-budget"
status: in-progress
authors: ["kadraman"]
created: 2026-12-02
updated: 2026-12-06
issue: "https://github.com/kadraman/beatbax-fm1/issues/16"
area: song-model
---

# Feature Specification: Production song-memory budget

## Summary

Choose and implement the production on-device memory budget so the shared song engine can load,
edit, and save real `.bax` songs on the FM-1 — up to the largest tracked fixture (241 KB) — without
exceeding RAM, while keeping canonical `.bax` output byte-identical to the host and refusing loudly
when a song still does not fit. This is the follow-up to feature 009's open question: 009 proved the
engine runs in a 64 KiB pool, but left the production pool size undecided because real songs need
more than the linker's 96 KB `RAM` region.

## Problem

Feature 009 shipped the engine self-test in a 64 KiB pool (`BAX_POOL_BYTES`). Host measurements
(`tools/engine-mem`, reproduced in `docs/engine.md`) show the parsed model — not the source text —
dominates memory: fixed-size records carry name/raw-text buffers, so a 1.2 KB `.bax` needs ~24 KB of
model, and representative minimum pools are `gb_uge_note_demo` 23 KB, `gb_sweep_demo` 36 KB,
`tutorial_groove` 93 KB, `grassland_dash` 164 KB, and `advanced_modifiers_demo` 241 KB. The linker
`RAM` region is 96 KB and the self-test image already uses ~69 KB of it, so the composer (005) and
store/USB (006) cannot hold a typical song in RAM today.

Two independent levers exist:

1. **Slim the model records.** The fixed-size buffers (for example the two 64-byte name fields per
   raw event in `gb_ev_t`, and the per-instrument/pattern/sequence name and raw-text buffers) can be
   interned or shrunk. This must not change canonical output — the golden fingerprints must stay
   byte-identical.
2. **Validate more SRAM.** The part has 512 KB on-chip; the ~336 KB span `0x01C20000..0x01C74000`
   is unallocated by `app.ld` and unvalidated. Extending `RAM` requires a measured hardware test.

## User scenarios

### User Story 1 — Real songs load, compile, and save on-device (Priority: P1)

**Why this priority**: Features 005 (edit) and 006 (store/USB) cannot function for real songs until
the largest fixture fits. Constitution IV and VI require device behavior to match the host exactly.

**Independent test**: Parse, compile, and write the largest tracked fixture on-device within the
chosen pool; canonical text hash and blob hash equal `host/tests/engine/golden.txt`.

**Acceptance scenarios**:

1. **Given** the largest tracked fixture, **When** it is parsed, compiled, and written canonically
   on-device at 44118 Hz, **Then** the canonical text and blob fingerprints equal the host golden in
   every build mode.
2. **Given** a song within the budget, **When** parsed and freed repeatedly, **Then** pool usage
   returns to zero and the high-water mark is stable.

### User Story 2 — Bounded refusal is preserved (Priority: P1)

**Why this priority**: Constitution II and IV. The device has a fixed budget; running out must never
corrupt or silently simplify a song.

**Independent test**: Parse a fixture in a pool smaller than it needs.

**Acceptance scenarios**:

1. **Given** a song larger than the pool, **When** it is parsed or compiled, **Then** the engine
   refuses with `BAX_ERR_OUT_OF_MEMORY` and a named reason, and no partial song is left allocated.
2. **Given** any allocation failure, **When** it occurs, **Then** the parser/compiler return a
   refusal and never dereference a failed allocation.

### User Story 3 — Any extra RAM is hardware-validated (Priority: P1)

**Why this priority**: Constitution VIII and IX. Unvalidated SRAM must not be assumed usable.

**Independent test**: Hardware checklist.

**Acceptance scenarios**:

1. **Given** an extended `RAM` region (if chosen), **When** the device runs a stress self-test,
   **Then** there are no faults, the audio callback is unaffected, and the measured high-water is
   recorded.
2. **Given** the production pool, **When** the largest fixture is parsed and compiled, **Then**
   peak pool use and stack depth are measured and recorded.

### Edge cases

- A song still larger than the (grown) budget: refuse, do not silently simplify.
- Interned/shrunk strings that share storage: freeing must not double-free or leak; determinism
  preserved.
- Model slimming that changes `sizeof` on device vs host: golden fingerprints remain identical.
- Stack depth grows as records are slimmed (more indirection): re-measure; the 009 baseline was
  21,764 B of 24,320 B.

## Requirements

### Functional requirements

- **FR-001**: The production pool size MUST be a measured build-time constant chosen from measured
  device high-water marks, not a guess (continues 009 FR-012).
- **FR-002**: Model-record changes MUST NOT change canonical `.bax` output or the compiled blob;
  `host/tests/engine/golden.txt` MUST stay byte-identical in libc, pool, and shim modes.
- **FR-003**: The engine MUST still refuse with `BAX_ERR_OUT_OF_MEMORY` and a named reason; no
  silent simplification (Constitution IV).
- **FR-004**: Any use of SRAM beyond the current 96 KB `RAM` region MUST be validated on hardware
  before shipping (Constitution VIII/IX).
- **FR-005**: The engine MUST remain one set of shared C sources (no device-specific model).
- **FR-006**: BeatBax compatibility preserved: a saved song MUST `beatbax verify` and open in
  BeatBax Desktop for the supported subset.

### Non-goals

- Editing operations on the model (feature 005).
- Flash storage and USB transfer (feature 006).
- Live play/record (feature 007).
- FPU, new chips, or changing the blob format (`GB_BLOB_VERSION` stays 4).
- On-device UGE/WAV/MIDI export.

## Success criteria

- **SC-001**: The largest tracked fixture parses/compiles/writes on-device within the chosen budget,
  byte-identical to the host golden (automated + hardware).
- **SC-002**: Measured device high-water for the largest fixture recorded in `docs/engine.md`.
- **SC-003**: A song exceeding the budget is refused with a named reason and zero live blocks
  (automated).
- **SC-004**: Hardware checklist signed off; any RAM extension validated with no audio regression.

## Assumptions

- Features 001–004, 008, and 009 are complete and unchanged.
- Fixtures in `songs/` are the compatibility oracle; BeatBax CLI 0.6.2 on the maintainer machine.
- The 512 KB on-chip SRAM figure is correct (global/hardware.md); the unvalidated span is
  `0x01C20000..0x01C74000`.

## Open questions

- Which lever (slim model, validate RAM, or both) — **decided: both** (see [plan.md](plan.md) "Phase 0
  decision"): extend `RAM` to 432 KB and slim the `gb_ev_t` transient.
- Final pool size — **224 KiB** (`BAX_POOL_BYTES`), sized from the host-measured largest fixture
  (204 KB) with headroom; device high-water recorded in `docs/engine.md`.
- Whether slimming grows stack depth enough to matter — re-measured in `docs/engine.md`;
  `gb_ev_t` stores indices, not names, so no added stack frames.

## References

- [specs/global/song-model.md](../../global/song-model.md)
- [specs/global/hardware.md](../../global/hardware.md)
- [specs/complete/009-device-song-engine/spec.md](../../complete/009-device-song-engine/spec.md)
- [docs/engine.md](../../../docs/engine.md)
