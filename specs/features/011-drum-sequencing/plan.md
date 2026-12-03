# Implementation Plan: Drum sequencing and macro envelopes

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-03 | **Branch**: `feat/011-drum-sequencing`

## Summary

Expose two model capabilities in the composer: (1) per-tile `inst(...)` override on the Chain page,
and (2) a `pitch_env`/`vol_env` macro-envelope editor on the instrument pages. The model already
stores both; the work is the edit ops, the UI, and the controls wiring, all in the portable
composer core (`host/composer/`), plus host tests and a hardware checklist.

## Technical context

- **Packages / surfaces**: `host/composer/` (edit ops, screens, controls), `host/tests/composer/`,
  `docs/`.
- **Languages**: C99.
- **Testing**: host unit tests (edit round-trip, controls table, screen rendering) + `beatbax verify`
  oracle.
- **Client profile**: firmware (composer core runs unchanged on-device via 009).
- **Performance / constraints**: N/A (no audio-callback changes).

## Constitution Check

- [x] No invented `.bax` syntax: only existing `inst(...)`, `pitch_env`, `vol_env`.
- [x] Song model / expansion / timing impact identified: `inst_override` and macro envelopes are already in the model; editing them only changes serialization, not expansion semantics.
- [x] Chip voices remain isolated: macro envelopes are voice-generic model data.
- [x] Determinism and BeatBax compatibility preserved: round-trip idempotence + `beatbax verify`.
- [x] Audio callback rules respected: N/A (UI only).
- [x] UI remains graphical multi-screen: macro-envelope editor is graphical; no source editor.
- [x] Licensing boundary respected: host/composer stays Apache-2.0.
- [x] Tests planned for new behavior.

**Exceptions**: none.

## Project structure

```
host/composer/edit.{h,c}        # edit_seq_set_inst / clear; edit macro envelope ops
host/composer/composer.{c,h}    # chain tile inst override; macro envelope editor state
host/composer/screens.c         # chain tile inst label; macro envelope graph
host/composer/controls.c        # chain K2 label; macro env page labels
host/tests/composer/test_composer.c
docs/ui/controls-matrix.md      # regenerated
docs/hardware/checklist-011.md
```

## Implementation

### Host / song model
- `edit_seq_set_inst(song, seq, pos, inst)` / `edit_seq_clear_inst(...)` on `bax_seq_item_t.inst_override`.
- Macro-envelope edit ops: add/adjust/remove `pitch_env` and `vol_env` values and loop points.
- Preserve `duty_env`/`arp_env` verbatim (never touched).

### UI
- Chain page: a tile instrument selector (the existing `inst(...)` slot) alongside pattern/octave.
- Instrument page(s): a macro-envelope editor (graph) for `pitch_env`/`vol_env`, replacing or
  extending the current ENV page.

### Documentation updates
- `docs/ui/controls-matrix.md`, `docs/hardware/checklist-011.md`, spec references.

## Testing strategy

### Unit tests
- `edit_seq_set_inst`/clear round-trip and canonical write.
- Macro-envelope ops: add/adjust/remove, loop points, signed pitch, 0..15 volume.
- Controls table totals; screen rendering of the macro-envelope graph.

### Integration / CLI comparison
- Round-trip + `beatbax verify` over authored kick/snare/hat songs (the 005 oracle harness).

### Hardware / QA
- `docs/hardware/checklist-011.md`: author drums on-device, PLAY, round-trip via host.

## Migration and compatibility

- No `.bax` format change. Unknown envelope directives are preserved (never dropped).

## Open implementation questions

- Chain K-layout: use K2 for the tile instrument (currently K2 = octave) or add a new slot?
- Macro-envelope editor: extend the ENV page or add a new page?
- Whether the 32-sample wave editor is folded in here.
