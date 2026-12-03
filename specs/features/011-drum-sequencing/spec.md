---
title: "Drum sequencing and macro envelopes"
id: 11
slug: "drum-sequencing"
status: draft
authors: ["kadraman"]
created: 2026-12-03
updated: 2026-12-03
issue: "https://github.com/kadraman/beatbax-fm1/issues/19"
area: ui
---

# Feature Specification: Drum sequencing and macro envelopes

## Summary

Support BeatBax drums on the FM-1. Two additions to the composer: per-tile instrument overrides
on the Chain page (so a single channel — channel 4, noise — can sequence kick/snare/hat), and a
macro-envelope editor for `pitch_env`/`vol_env` (so those drum sounds can be authored on-device).
The song model already stores both (`bax_seq_item_t.inst_override`, `bax_instrument_t.pitch_env` /
`vol_env`); this feature exposes them in the UI. No new `.bax` syntax is invented.

## Problem

BeatBax drums need two things the composer does not expose today:

1. **Per-tile instrument override.** BeatBax binds one *default* instrument per channel
   (`channel 4 => inst kick`), but a sequence item can override it per tile
   (`kick_pat:inst(kick)  snare_pat:inst(snare)  hat_pat:inst(hat)`). The Chain page only edits
   pattern + octave (`:oct(n)`), so multiple drum sounds cannot be sequenced on one channel.

2. **Macro envelopes.** BeatBax noise drums use `pitch_env=[...]` and `vol_env=[...]`, e.g.

   ```
   inst kick  type=noise gb:width=7  uge_note=C-6 length=16 pitch_env=[0,-2,-4,-6] vol_env=[15,12,8,4]
   inst snare type=noise gb:width=7  env=gb:13,down,1 length=16 uge_note=C-7 note=C6 pitch_env=[0,7,0] vol_env=[13,10,6,2]
   inst hat   type=noise gb:width=15 env=gb:5,down,1  uge_note=C-8 note=C6
   ```

   The model has `vol_env`/`pitch_env`/`duty_env`/`arp_env` (`bax_macro_env_t`), but the composer's
   ENV page only edits the standard `env=gb:level,dir,period`. Kick/snare/hat cannot be authored.

## User scenarios

### User Story 1 — Per-tile instrument override on the Chain (Priority: P1)

**Why this priority**: Drums (kick/snare/hat on channel 4) are impossible without it.

**Independent test**: On the Chain page, set a tile's instrument override, save, and confirm the
canonical `.bax` has `pat:inst(name)` and `beatbax verify` accepts it.

**Acceptance scenarios**:

1. **Given** a channel bound to a noise instrument, **When** the user sets a tile's `inst(...)`
   override, **Then** the sequence item writes `pattern:inst(name)` in canonical `.bax`.
2. **Given** a tile with an override, **When** the user clears it, **Then** the item falls back to
   the channel default (no `inst(...)` written).
3. **Given** a channel with a non-noise instrument, **When** the user overrides to a noise
   instrument (or vice versa), **Then** the write still round-trips and verifies.

### User Story 2 — Macro-envelope editing (Priority: P1)

**Why this priority**: `pitch_env`/`vol_env` define kick/snare/hat; without them the drums sound wrong.

**Independent test**: Author a `kick` instrument on-device (`gb:width`, `pitch_env`, `vol_env`),
write canonical `.bax`, and confirm `beatbax verify` + round-trip idempotence.

**Acceptance scenarios**:

1. **Given** a noise instrument, **When** the user edits `pitch_env` values (0..15, signed) and
   `vol_env` values, **Then** the model and canonical `.bax` reflect them.
2. **Given** an instrument with no `pitch_env`/`vol_env`, **When** the user adds one, **Then** the
   directive appears; when removed, it disappears.
3. **Given** a `duty_env` or `arp_env`, **When** the user edits the instrument, **Then** those
   envelopes are preserved verbatim (not silently dropped).

### Edge cases

- A tile override references an instrument that no longer exists: refuse with a named reason.
- `pitch_env`/`vol_env` lengths/loop points: preserve the writer's exact semantics; no silent
  reordering.
- Wave instrument with a macro envelope: `pitch_env`/`vol_env` apply to any voice; do not assume noise.

## Requirements

### Functional requirements

- **FR-001**: The Chain page MUST expose a per-tile `inst(...)` override (set and clear), writing
  `bax_seq_item_t.inst_override` and canonical `.bax` `pattern:inst(name)`.
- **FR-002**: The composer MUST edit `pitch_env` and `vol_env` (`bax_macro_env_t`) for any voice,
  with signed pitch and 0..15 volume values.
- **FR-003**: `duty_env` and `arp_env` (and any other unknown envelope) MUST be preserved verbatim
  through any edit; never silently dropped.
- **FR-004**: Canonical write → parse → write MUST be idempotent, and `beatbax verify` MUST accept
  the output for the supported subset.
- **FR-005**: No new `.bax` syntax; only the existing `inst(...)`, `pitch_env`, `vol_env` surface.

### Non-goals

- An "instrument preset" library (separate idea).
- The 32-sample wave-table editor (related gap; tracked separately if wanted).
- New chips, `duty_env`/`arp_env` editing (preserve only, edit later).

## Success criteria

- **SC-001**: A user can author channel-4 drums (kick/snare/hat) entirely on-device.
- **SC-002**: Round-trip and `beatbax verify` pass for the authored songs (host test + CLI oracle).
- **SC-003**: Unknown envelope directives are preserved through edits (no silent simplification).

## Assumptions

- Features 005 (composer) and 009 (engine) are complete; the model already stores the fields.
- BeatBax CLI 0.6.2 on the maintainer machine is the oracle.

## Open questions

- Whether `duty_env`/`arp_env` editing is in scope now or deferred (this spec defers: preserve only).
- The 32-sample wave editor (`BAX_MAX_WAVE_SAMPLES` is 32, but the composer draws 16) — fold in here
  or open a separate feature.

## References

- [specs/global/song-model.md](../../global/song-model.md)
- [specs/features/005-graphical-composer/spec.md](../005-graphical-composer/spec.md)
- [specs/complete/009-device-song-engine/spec.md](../../complete/009-device-song-engine/spec.md)
