# Implementation Plan: Production song-memory budget

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-02 | **Branch**: `feat/010-production-memory-budget`

## Summary

Make real songs fit the FM-1's RAM. The work is in three parts: (1) measure the exact per-record and
per-fixture memory on the device so the budget is a measured number, (2) choose the lever(s) — slim
the model records, validate/use more SRAM, or both — against a decision gate, and (3) implement the
chosen lever(s) and re-verify golden fingerprints and the hardware checklist. Correctness and
BeatBax compatibility are the constraints, not speed.

## Technical context

- **Packages / surfaces**: `host/song/`, `host/render/gameboy/` (model records), `firmware/app/app.ld`,
  `firmware/app/` (pool + self-test), `tools/engine-mem.c`, `docs/`.
- **Languages**: C99.
- **Testing**: host golden fingerprints (libc/pool/shim), allocator + OOM unit tests, a device
  self-test image, hardware checklist 010.
- **Client profile**: both (host sources, firmware).
- **Performance / constraints**: pool size, stack depth (009 measured 21,764 B of 24,320 B), audio
  callback untouched.

## Constitution Check

- [x] No invented `.bax` syntax or undocumented BeatBax behavior: model layout changes only; parser/writer surface unchanged; goldens prove output byte-identical.
- [x] Song model / expansion / timing impact identified: record layouts and string storage change; semantics unchanged; covered by golden fingerprints for every fixture.
- [x] Chip voices remain isolated: no chip semantics added to the song model.
- [x] Determinism and BeatBax compatibility preserved: golden hashes of canonical text and blobs unchanged.
- [x] Audio callback rules respected: no engine call or allocation in the callback; RAM extension validated on hardware.
- [x] UI remains graphical: N/A.
- [x] Licensing boundary respected: engine sources stay Apache-2.0 and do not link Felucca; the firmware self-test links Felucca (GPL).
- [x] Tests planned for new behavior.

**Exceptions**: none.

## Project structure

```
host/song/                             # model records (intern strings / shrink buffers) if slimming
host/render/gameboy/gb_expand.c        # gb_ev_t record if slimming
host/tests/engine/                     # golden + new allocator/OOM tests (unchanged output)
tools/engine-mem.c                     # per-record and per-fixture measurement
firmware/app/app.ld                    # RAM region (if validating more SRAM)
firmware/app/engine_selftest.c         # self-test pool size / stress image
docs/engine.md, docs/hardware/checklist-010.md
```

## Implementation

### Host / song model
- Instrument the allocator or a one-off tool to report per-type record counts and bytes, so slimming
  is targeted at the actual cost, not guessed.
- If slimming: intern strings and/or shrink fixed-size buffers; keep `sizeof` and layout changes
  isolated; re-run `make test-engine` and the golden comparison after each step.

### Firmware / platform
- If validating RAM: extend `RAM` in `app.ld` to the measured span, then run a write/read stress test
  on hardware before adopting it.
- Set the production `BAX_POOL_BYTES` from the measured device high-water, with headroom.

### Documentation updates
- `docs/engine.md` budgets and measured numbers; `docs/hardware/checklist-010.md`; `specs/global/hardware.md`
  memory table if the region changes.

## Testing strategy

### Unit tests
- Allocator/OOM tests unchanged; new tests if string interning is added (free/leak/determinism).
- Golden fingerprints remain byte-identical in all three modes (the compatibility oracle).

### Integration / CLI comparison
- `make test-engine`, `make test`, `beatbax verify` over canonical output.

### Hardware / QA
- `docs/hardware/checklist-010.md`: self-test PASS, measured high-water + stack for the largest
  fixture, no faults, audio callback unchanged (re-read `MAX`), rescue path intact.

## Migration and compatibility

- No `.bax` or blob format change. Host API may change internal field types, but the parser/writer
  behavior for supported input is unchanged (golden).

## Open implementation questions

- Lever decision (slim / more RAM / both) — decided at the Phase 0 measurement gate.
- Final pool size and record layout.
