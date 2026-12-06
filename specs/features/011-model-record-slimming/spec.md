---
title: "Slim the song-model name/raw buffers"
id: 11
slug: "model-record-slimming"
status: draft
authors: ["kadraman"]
created: 2026-12-06
updated: 2026-12-06
issue: "https://github.com/kadraman/beatbax-fm1/issues/24"
area: song-model
---

# Feature Specification: Slim the song-model name/raw buffers

## Summary

Reduce the parsed song model's memory by replacing the fixed-size inline name/raw buffers in the
model records (`bax_pat_token_t`, `bax_instrument_t`, `bax_effect_t`, `bax_seq_item_t`,
`bax_song_t`, …) with pointerized (and, where it pays, interned) strings — without changing
canonical `.bax` output or the compiled blob. This is the follow-up to feature 010: 010 extended
RAM and slimmed the *transient* expansion record (`gb_ev_t`); this feature slims the *persistent*
model so the 224 KiB pool has headroom for the resident model + edit + compiled blob that
features 005/006/007 hold at once.

## Problem

Feature 010 measured that the parsed model — not the source text — dominates on-device memory.
`tools/engine-mem --breakdown` shows why: records carry fixed-size buffers sized for the worst
case, not the actual string.

| Record | Inline buffers | Notes |
|--------|----------------|-------|
| `bax_pat_token_t` | `text[64]` + `effect_name[64]` | 128 of 152 B; a note `G5` is 2 B |
| `bax_instrument_t` | `name[64]` + `subpat[64]` (+ small `uge_note`/`note`/`pan`) | |
| `bax_effect_t` | `name[64]` + `raw_expr[256]` | |
| `bax_seq_item_t` | `pattern_name[64]` + `inst_override[64]` + `effect[64]` + `raw[256]` | 448 of 456 B |
| `bax_subpat_step_t` | `raw_line[256]` | |
| `bax_song_t` | `name[256]` + `artist[256]` + `description[1024]` + `tags[256]` | ~1.8 KB |
| sections/parts/forms/channels | `name[64]`/`part_name[64]`/`role[64]`/… | |

For `grassland_dash` the measured model is 71,208 B (theoretical sizeof sum 46,155 B, inflated by
capacity-doubling and 8-byte allocator headers), and `advanced_modifiers_demo`'s is 181,368 B.
Roughly 40–50% of that is fixed-size padding that this feature removes.

## User scenarios

### User Story 1 — Model records are slimmed with byte-identical output (Priority: P1)

**Why this priority**: Constitution III (song model is stable core) and IV (BeatBax
compatibility). The slimming must be invisible to `.bax` and the blob.

**Independent test**: Run the engine fingerprint tool over every tracked `.bax` fixture in libc,
pool, and freestanding-shim modes; output equals `host/tests/engine/golden.txt`.

**Acceptance scenarios**:

1. **Given** every fixture in `songs/`, **When** it is parsed, written canonically, and compiled,
   **Then** the canonical-text and blob fingerprints equal the golden in every build mode.
2. **Given** the largest fixture, **When** parsed and compiled, **Then** the measured model and
   compile high-water are lower than the feature-010 baseline and recorded in `docs/engine.md`.

### User Story 2 — Shared/shrunk strings free cleanly and stay deterministic (Priority: P1)

**Why this priority**: Constitution VI. Interned strings share storage; freeing must not
double-free, leak, or perturb allocation order.

**Independent test**: Parse/free repeatedly; pool returns to zero live blocks with a stable
high-water.

**Acceptance scenarios**:

1. **Given** a parsed song, **When** freed, **Then** `bax_mem_in_use()` and
   `bax_mem_live_blocks()` return to zero.
2. **Given** the same input twice, **When** parsed and compiled, **Then** output and allocator
   layout are byte-identical (deterministic).

### Edge cases

- A name longer than the remaining field bound: existing parser refusal reasons are kept.
- An interned string referenced by multiple records: freeing one must not free the shared storage.
- `sizeof` changes on device vs host: golden fingerprints remain identical.
- Stack depth as records add indirection: re-measure (010 baseline 21,796 B of 24,320 B).

## Requirements

### Functional requirements

- **FR-001**: Canonical `.bax` output and the compiled blob MUST NOT change;
  `host/tests/engine/golden.txt` MUST stay byte-identical in libc, pool, and shim modes.
- **FR-002**: The engine MUST remain one set of shared C sources (no device-specific model).
- **FR-003**: Freed songs MUST leave zero live blocks and zero in-use bytes; interned/shrunk
  strings MUST NOT double-free or leak, and allocation order MUST stay deterministic.
- **FR-004**: The model's measured memory for the largest fixture MUST be lower than the
  feature-010 baseline (181,368 B), recorded in `docs/engine.md` (measured, not guessed).
- **FR-005**: Every reader of the changed fields (parser, writer, `gb_expand`, the composer core
  `host/composer/`) MUST be updated in lockstep; `make test-composer` MUST pass.
- **FR-006**: No `.bax` or blob format change (`GB_BLOB_VERSION` stays 4); refusal reasons for
  unsupported constructs MUST be preserved verbatim.

### Non-goals

- Editing operations on the model (feature 005).
- Flash storage and USB transfer (feature 006).
- Live play/record (feature 007).
- FPU, new chips, or on-device UGE/WAV/MIDI export.

## Success criteria

- **SC-001**: All fixtures reproduce `host/tests/engine/golden.txt` in libc/pool/shim modes.
- **SC-002**: Measured largest-fixture model high-water reduced vs 010, recorded in
  `docs/engine.md` and `docs/hardware/checklist-011.md`.
- **SC-003**: Parse/free/re-parse leaves zero live blocks; high-water stable.
- **SC-004**: Composer and self-test images still build and pass (host + emulator + hardware).

## Assumptions

- Features 001–010 are complete; the production pool is 224 KiB and `RAM` is 432 KB.
- Fixtures in `songs/` are the compatibility oracle; BeatBax CLI 0.6.2 on the maintainer machine.

## Open questions

- Pointerize only vs full interning (decided in the plan from measurements).
- Which records to slim and by how much.
- Whether interning's dedup of repeated names is worth the shared-ownership complexity.

## References

- [specs/global/song-model.md](../../global/song-model.md)
- [specs/complete/009-device-song-engine/spec.md](../../complete/009-device-song-engine/spec.md)
- [specs/complete/010-production-memory-budget/spec.md](../../complete/010-production-memory-budget/spec.md)
- [docs/engine.md](../../../docs/engine.md)
