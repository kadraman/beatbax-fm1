---
title: "Graphical composer"
id: 5
slug: "graphical-composer"
status: in-progress
authors: ["kadraman"]
created: 2026-11-11
updated: 2026-11-29
issue: "https://github.com/kadraman/beatbax-fm1/issues/5"
area: ui
---

# Feature Specification: Graphical composer

## Summary

Add fully graphical Song, Pattern, Chain, Instrument, and Mix screens on the FM-1 so users can create and edit Game Boy songs without text editing. Map every physical control per [ui.md](../../global/ui.md). Edits update the in-RAM song model from feature 002; persistence is labeled (SAVE) but storage semantics are owned by feature 006.

## Problem

The 240×240 panel cannot host a comfortable `.bax` source editor. Users need multi-screen graphical editing with knobs and keys, following patterns proven by Sidou/OPN-1 while remaining BeatBax-compatible.

## User scenarios

### User Story 1 — Navigate composer screens (Priority: P1)

**Why this priority**: Without navigation, no editing workflow exists.

**Independent test**: SEQ cycles screens; HOME backs out; hold HOME shows help card.

**Acceptance scenarios**:

1. **Given** the composer firmware, **When** the user presses SEQ repeatedly, **Then** the UI cycles Song → Pattern → Chain → Instrument → Mix → (back per plan).
2. **Given** a nested or detail view, **When** the user presses HOME, **Then** the UI returns one level.
3. **Given** any composer screen, **When** the user holds HOME, **Then** a help/control card for that screen appears.

### User Story 2 — Edit song structure graphically (Priority: P1)

**Why this priority**: Core authoring loop.

**Independent test**: Create/edit pattern steps, chain order, instruments, mix; play to hear changes.

**Acceptance scenarios**:

1. **Given** Song screen, **When** the user adjusts tempo with a bound knob, **Then** the model BPM updates and PLAY uses the new tempo.
2. **Given** Pattern screen on a channel, **When** the user enters notes with note keys, **Then** step cells show notes (graphical cells, not source glyphs) and playback reflects them.
3. **Given** Chain screen, **When** the user arranges sequence tiles, **Then** channel sequences match the model and `.bax` sequence semantics.
4. **Given** Instrument screen, **When** the user edits duty, envelope graph, wave drawing, or noise params with K1–K4 / keys as labeled, **Then** the instrument in the model updates and audition reflects it.
5. **Given** Mix screen, **When** the user changes channel levels or mute/solo, **Then** playback follows.

### User Story 3 — Full control coverage (Priority: P1)

**Why this priority**: Constitution forbids dead buttons.

**Independent test**: Checklist of every Felucca control on each screen.

**Acceptance scenarios**:

1. **Given** each composer screen, **When** K1–K4 turn, **Then** four on-screen labels match the parameters being edited.
2. **Given** PRESETS, SELECT, ALGORITHM, ENV, LFO, FX, ARP, SCL, GLO, **When** pressed, **Then** they jump to the Game Boy parameter those names map to, or show an on-screen unused response.
3. **Given** OCT-/+, EDIT, PLAY, REC, SAVE, MASTER, note keys, **When** used, **Then** behavior matches [ui.md](../../global/ui.md) (REC/SAVE may be stubbed to “coming in 006/007” messages only if explicitly labeled on-screen — prefer wiring labels: SAVE may no-op with “needs store” toast until 006; REC until 007).

### Edge cases

- Pattern longer than visible steps — scroll/page with documented controls.
- Empty song — valid defaults that still write valid `.bax` once 006 lands.
- Attempt to edit unsupported construct — refuse with on-screen reason.

## Requirements

### Functional requirements

- **FR-001**: UI MUST be fully graphical; MUST NOT provide a `.bax` source text editor.
- **FR-002**: MUST implement Song, Pattern, Chain, Instrument, Mix screens as specified.
- **FR-003**: MUST bind K1–K4 to four labeled parameters on every page.
- **FR-004**: MUST define behavior for every Felucca-reported control on each screen (job or unused response).
- **FR-005**: Edits MUST mutate the shared song model (feature 002).
- **FR-006**: PLAY MUST audition the current model using the device player/renderer.
- **FR-007**: Draw dirty regions; avoid full-screen redraw every frame.
- **FR-008**: Note keys audition; on Pattern they enter notes. OCT-/+ set octave. EDIT is modifier.

### Non-goals

- Flash persistence and USB transfer (006).
- Full live record semantics (007) — REC may show armed state stub if needed.
- Multi-chip songs; Copilot; Bluetooth.

## Success criteria

- **SC-001**: A user can build a short four-channel Game Boy loop entirely on device (in RAM) and hear it.
- **SC-002**: Control coverage matrix is complete in docs and verified on hardware.
- **SC-003**: No source-text editor path exists in the firmware UI.

## Assumptions

- Features 002–004 are available for model + render + play.
- Feature 009 provides the on-device song engine (see D7).
- SAVE/REC full behavior arrives in 006/007; 005 still labels controls.

## Decisions (resolved 2026-11-29)

- **D1 — Navigation**: Song is home. SEQ cycles Song → Pattern → Chain → Instrument → Mix → Song. HOME backs out one level; from a top-level screen it returns to Song. Hold HOME shows the help card.
- **D2 — Panel map** (resolved T034): the 14 button ids are 0=OCT-, 1=OCT+, 2=FX, 3=SELECT, 4=ENV, 5=LFO, 6=EDIT, 7=GLO, 8=HOME, 9=SAVE, 10=ARP, 11=SEQ, 12=PLAY, 13=REC. The id→label table lives in `controls.c` (`ctl_raw_button_map`). The spec's earlier PRESETS, ALGORITHM and SCL labels do not exist as buttons on the device and were removed.
- **D3 — Encoders** (resolved T034): Felucca reports 7. K1–K4 are encoder ids 0–3, confirmed on hardware. Encoders 4–6: cursor move (4), page/scroll (5), and fine/coarse value step (6). Physical layout: encoder 0 is the knob labeled SELECT (next to MASTER), 1 is the unlabeled knob diagonally below it, 2–5 are the KNOB1–KNOB4 row, and 6 is the knob labeled PRESETS.
- **D4 — Parameter buttons** (Game Boy only):

  | Button | Job |
  |--------|-----|
  | SELECT | Pick/confirm the highlighted item |
  | ENV | Envelope page of the current instrument |
  | LFO | Vibrato effect page |
  | FX | Named-effect picker |
  | ARP | Arpeggio effect page |
  | GLO | Song-level page (tempo, steps per bar, root, mode) |

  A button with no meaning on the current screen shows an on-screen unused response. PRESETS and SCL (and the instrument-list and scale pages they opened) are gone: the GLO settings page exposes song root/mode, and the instrument screen (K3) selects instruments.
- **D5 — Mix**: `.bax` has no mute/solo/level directive in the supported subset, and syntax MUST NOT be invented. Mute and solo are transient monitoring state: never saved, clearly shown on screen. Levels edit only existing data: the channel's instrument volume (`vol=` on a pulse or noise instrument; on a wave instrument the wave volume, which the BeatBax oracle accepts only as 0, 25, 50 or 100 percent). Sequence `:vol(n)` overrides are **not** used: `beatbax verify` rejects them, so the composer does not write them and the Chain page uses `:oct(N)` for per-tile transposition only.
- **D6 — Testability**: The composer core (navigation state machine, control-map dispatch, step math, model edit operations) is portable C with no LCD or Felucca dependency. It is unit-tested on the host. Edits MUST round-trip through the canonical writer.
- **D7 — Dependency**: Feature 009 (on-device song engine) MUST be at least `in-progress` before on-device edit code is flashed. It owns the fixed-capacity model, parser, compiler and writer that 005 mutates.

## Open questions

- Pool and stack budget for the composer on top of 009's measured numbers — settle in the plan once 009 T043 reports them.

## References

- [specs/global/ui.md](../../global/ui.md)
- Sidou / OPN-1 product patterns (not code)
