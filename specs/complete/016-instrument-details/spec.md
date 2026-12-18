---
title: "Instrument details: envelope preview, pulse sweep, hUGETracker wave bank"
id: 16
slug: "instrument-details"
status: complete
authors: ["kadraman"]
created: 2026-12-12
updated: 2026-12-13
issue: "https://github.com/kadraman/beatbax-fm1/issues/34"
area: ui
---

# Feature Specification: Instrument details

## Summary

Follow-up to the uniform Instrument page (015 revision). Four gaps the panel showed:

1. the pulse/noise graph is a timbre sketch (duty square / invented LFSR bars), not the
   instrument's amplitude shape — it should preview the **envelope** and keep a small duty/width
   rail for K1 feedback;
2. long instrument names overlap the right-aligned voice label;
3. the Instrument page offered `VOLUME` (`vol=`) and `LENGTH` knobs that sound plausible but do
   nothing on a Game Boy pulse no matter how the knob is turned — BeatBax does not render
   `vol` on pulse/noise and only applies `length` to the noise channel; the page now shows the
   real hardware envelope controls instead;
4. Pulse 1's hardware **sweep** is parsed and written but has no clear editor, and a sweep edit
   was drawn like an amplitude envelope on a page still titled ENVELOPE;
5. new instruments always came out Pulse 1 and could not be renamed or deleted.

## Problem

| # | What the panel does | Why |
|---|---|---|
| 1 | Pulse page draws a duty square; noise page draws bars that are not a real signal | `cv_inst_graph()` draws `cv_duty_graph`/`cv_noise_graph`; the envelope is only drawn on `ENV` |
| 2 | `2/9 P1/2 MELODY_HOLD` runs into `PULSE1` at x=150 | `cv_instrument()` draws the name at x=4 and the voice label at a fixed x=150 |
| 3 | No sweep control | `bax_gb_sweep_t` and `song_write` exist, but `edit.h` has no sweep parameter and no UI |
| 4 | Only four presets, no list, no confirmation; selecting one silently overwrites edits | `wave_fill_preset` has 4 shapes and `K2`/`K3` step the preset directly |

## Requirements

### Functional requirements

- **FR-001**: The Instrument page MUST preview the envelope for pulse/noise instruments (level →
  direction → period), with a **duty rail** (12.5 / 25 / 50 / 75 %, current stop lit) on pulse and
  a **width bar** (7 ↔ 15, current lit) on noise. The `ENV` page MUST draw the same envelope and edit
  it live. The invented LFSR bar graph MUST be removed. Values are shown **once**, in the K1–K4
  strip; the duplicate body rows are removed.
- **FR-002**: The instrument header MUST right-align the voice label (`PULSE1`, `PULSE2`, `WAVE`,
  `NOISE`) and fit the position/page/name text into the space left of it, truncating the name with
  `..` when needed. Names MUST NOT overlap the voice label.
- **FR-003**: Pulse 1 MUST expose sweep editing as a **live SWEEP view of the ENV page**, not a
  modal: `SEL` toggles `ENVELOPE` ↔ `SWEEP`; on SWEEP, K1 is TIME (0–7), K2 MODE (OFF/UP/DOWN),
  K3 SHIFT (0–7). The ENV title bar MUST read `SWEEP` (not `ENVELOPE`) while this view is open,
  and the graph MUST be drawn as a stepped SWEEP ladder — never an amplitude envelope. Edits
  apply live and the note keys audition them; `HOME` returns to Instrument. The model/API support
  present/time/direction/shift and the canonical writer emits `sweep={…}`. Pulse 2/noise/wave
  refuse sweep editing.
- **FR-004**: The wave preset bank MUST contain the 11 default waves of hUGETracker (public domain),
  in their order, with a name and a 32-sample shape each. Applying a preset sets `wave.count = 32`.
- **FR-005**: A **PICK WAVE** dialog MUST list the presets with a shape preview. It opens from
  `K3` (`PRESET`) on the wave Instrument page, from `K3` (`PRESET`) on the wave `ENV` page, and from
  `SEL` (`WAVE LIST`) on the wave `ENV` page. `CURSOR`/`PAGE` scroll the list, `SEL` chooses,
  `HOME` cancels.
- **FR-006**: Choosing a preset that differs from the current wave MUST open a standard
  `REPLACE WAVE?` confirmation (`SEL = REPLACE`, `HOME = KEEP`, warning that edits are lost). If the
  current wave already equals the chosen preset, nothing happens.
- **FR-007**: Wave sample editing MUST be available on both wave pages: on the Instrument page K1
  edits the sample under a **dim cursor** and `EDIT`+`CURSOR` moves that cursor (bare CURSOR/PAGE
  stay the instrument list); on `ENV`, K1 edits the sample and `CURSOR`/`PAGE` move it (bright
  cursor). K2 is the wave volume, K3 the preset picker; K4 is unused on both (there is no
  renderable wave `length`).
- **FR-008**: `docs/ui/controls-matrix.md` MUST print Instrument variants for pulse 1, pulse 2,
  noise and wave, and ENV variants for pulse 1 envelope, pulse 1 SWEEP, pulse 2/noise and wave; the
  guides, screenshots and hardware checklists MUST be regenerated.
- **FR-009**: Turning `CURSOR` past the last instrument (or `EDIT`+`SEL`) MUST open a **type
  picker** card: `PULSE1`, `PULSE2`, `WAVE`, `NOISE`. `CURSOR`/`K1`/`K2`/`PAGE` pick the type,
  `SEL` creates, `HOME` cancels. It adds `INST1`, `INST2`, … (pulse duty 50 ; wave default
  triangle ; noise width 15; pulse/noise a flat 15 envelope so they sound immediately) and
  selects it. `PAGE` on the list only clamps.
- **FR-010**: The ENV page on pulse 2/noise MUST make `SEL = DONE (BACK)` return to the Instrument
  screen; CURSOR/PAGE have no list there and answer the unused response. The page hint states that
  edits are live.
- **FR-011**: `EDIT`+`K3` on the Instrument page MUST rename the instrument and every reference to
  it (channel defaults, `seq … :inst(...)` overrides, `channel auto … inst=` lists, pattern hit
  and `inst <name>` tokens). A pattern raw RHS that cannot be regenerated from its tokens
  (repeat/group) and a sequence item with a repeat MUST refuse the rename rather than simplify
  the song. `EDIT`+`K4` MUST ask `DELETE INSTRUMENT?` (`SEL` = delete, `HOME` = keep); if any
  reference exists the delete MUST be refused with a named reason (`INSTRUMENT IS IN USE`).
- **FR-012**: Because BeatBax does not render a constant `vol=` on pulse/noise (their signal level
  is the NRx2 envelope start) and only applies `length` to the noise NR41, the Instrument page
  MUST expose the real controls: pulse/noise K2 = envelope LEVEL, K3 = envelope PERIOD; K4 =
  LENGTH (NR41, `OFF`/0–63) only on noise; K4 is unused on pulse/wave. Mix `LEVEL` for pulse/noise
  MUST edit the envelope start level. The graph under-note MUST NOT repeat the K1–K3 knob labels.

### Non-goals

- No new `.bax` syntax. Sweep and wave samples already round-trip; the 11 shapes are written as
  ordinary `wave=[…]`.
- No shared wave bank in the `.bax` file: each instrument keeps its own wave.

## Success criteria

- **SC-001**: `make test-composer` covers the envelope preview/rails, the header fit (long name),
  the SWEEP view and live sweep edits, wave sample editing on both pages, the picker/confirm flow,
  the 11-wave bank, the type picker, instrument rename/delete (including the in-use refusal) and
  the real vol/length semantics; the oracle accepts the written songs.
- **SC-002**: `make canvas-doc` produces `instrument.png` (envelope + duty rail),
  `instrument-noise.png` (envelope + width bar, K4 length), the wave instrument/editor frames, a
  long-name header frame, `sweep-view.png` (SWEEP page, stepped ladder), the picker/confirm
  dialogs, `dialog-new-instrument.png` (type list) and `dialog-delete-instrument.png`; the
  invariants pass.
- **SC-003**: `docs/ui/controls-matrix.md` shows the pulse/noise `LEVEL / PERIOD` (+ noise
  `LENGTH`), wave `SAMPLE / WAVE VOL / PRESET`, the ENV `SWEEP`/`ENVELOPE`/`DONE` jobs and the
  Instrument `NEW (+SEL) RENAME (+K3) DELETE (+K4)` edit; the guides and checklists match.
- **SC-004**: A song with sweep values and a preset wave survives `bax_song_write` → parse →
  write byte-identically and passes the BeatBax oracle.

## References

- `specs/complete/015-panel-fixes/spec.md` (uniform Instrument map)
- `specs/global/ui.md` (movement encoders, dialogs)
- hUGETracker (`SuperDisk/hUGETracker`, public domain) default wave bank
