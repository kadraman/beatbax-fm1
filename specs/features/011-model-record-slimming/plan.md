# Implementation Plan: Slim the song-model name/raw buffers

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-06 | **Branch**: `feat/011-model-record-slimming`

## Summary

Replace the fixed-size name/raw buffers in the song-model records with pointerized strings (and,
where the measurement shows it pays, interned shared strings), so the parsed model shrinks ~40–50%
without changing canonical `.bax` output or the compiled blob. The decision between "pointerize
only" (each record owns its own exact-length string) and "intern" (shared storage, dedup of
repeated names) is made at the Phase 0 measurement gate. Correctness and BeatBax compatibility
are the constraints, not speed.

## Technical context

- **Packages / surfaces**: `host/song/song_model.h`, `song_model.c`, `song_parse.c`,
  `song_write.c`; `host/render/gameboy/gb_expand.c` (name lookups); `host/composer/` (reads model
  fields); `host/tests/engine/`, `tools/engine-mem.c`; `firmware/app/composer_app.c` +
  `engine_selftest.c` (consumers, if field access changes).
- **Languages**: C99.
- **Testing**: host golden fingerprints (libc/pool/shim), allocator + OOM + free/leak unit tests,
  `make test-composer`, `make engine-mem`, emulator self-test, hardware checklist 011.
- **Client profile**: both (host sources + firmware).
- **Performance / constraints**: pool size, stack depth (010 baseline 21,796 B of 24,320 B),
  audio callback untouched.

## Constitution Check

- [x] No invented `.bax` syntax or undocumented BeatBax behavior: model layout changes only; parser/writer surface unchanged; goldens prove output byte-identical.
- [x] Song model / expansion / timing impact identified: record layouts and string storage change; semantics unchanged; covered by golden fingerprints for every fixture.
- [x] Chip voices remain isolated: no chip semantics added to the song model.
- [x] Determinism and BeatBax compatibility preserved: golden hashes of canonical text and blobs unchanged.
- [x] Audio callback rules respected: no engine call or allocation in the callback; this feature touches main-loop model memory only.
- [x] UI remains graphical: N/A (composer core field reads are updated in lockstep, no new screens).
- [x] Licensing boundary respected: engine sources stay Apache-2.0 and do not link Felucca.
- [x] Tests planned for new behavior.

**Exceptions**: none.

## Project structure

```
host/song/song_model.h               # record shapes: char[N] -> char* (or interned ref)
host/song/song_model.c               # add/free helpers; string ownership
host/song/song_parse.c               # allocate exact-length strings / intern
host/song/song_write.c               # read fields unchanged (writer surface)
host/render/gameboy/gb_expand.c      # name lookups (already index-based since 010)
host/composer/                       # field readers (edit/screens/grid) if shapes change
host/tests/engine/                   # golden + free/leak/determinism tests (unchanged output)
tools/engine-mem.c                   # re-measure model/compile high-water
docs/engine.md, docs/hardware/checklist-011.md
```

## Implementation

### Host / song model
- Instrument the allocator or `tools/engine-mem.c` to report per-record string bytes, so the
  pointerize-vs-intern decision is measured, not guessed.
- Pointerize: change `char name[N]` → `char *name` (owned, exact-length). Free in the same helper
  that owns the record; no shared storage, so free/leak reasoning stays simple.
- Intern (if chosen): add a string table to the pool; records hold `const char *` into it; the
  table owns the bytes and frees them once. Re-run golden + free/leak tests after each step.

### Firmware / platform
- No `app.ld` or pool change (pool stays 224 KiB). Rebuild the composer and self-test images to
  confirm they still link; update any field access in `composer_app.c` if the model shapes change.

### Documentation updates
- `docs/engine.md` budgets and measured numbers; `docs/hardware/checklist-011.md`; no
  `specs/global/` contract change unless the model's public shape is documented there.

## Testing strategy

### Unit tests
- Allocator/OOM/free/leak tests unchanged and extended for interned/shrunk strings
  (free-once, zero live blocks, determinism).
- Golden fingerprints remain byte-identical in all three modes (the compatibility oracle).

### Integration / CLI comparison
- `make test-engine`, `make test-composer`, `make test`, `beatbax verify` over canonical output.

### Hardware / QA
- `docs/hardware/checklist-011.md`: self-test PASS, measured model high-water for the largest
  fixture (reduced vs 010), audio callback unchanged, rescue path intact.

## Migration and compatibility

- No `.bax` or blob format change. The host API's internal field types may change
  (`char[N]` → `char *`); parser/writer behavior for supported input is unchanged (golden).

## Open implementation questions

- Pointerize only vs full interning — decided at the Phase 0 measurement gate.
- Which records to slim and by how much.
- Whether the composer core's field reads force a wider API change (e.g. accessor functions).
