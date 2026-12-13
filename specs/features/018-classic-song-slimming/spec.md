---
title: "Classic Song screen: a landing page, not a second settings page"
id: 18
slug: "classic-song-slimming"
status: draft
authors: ["kadraman"]
created: 2026-12-13
updated: 2026-12-13
issue: "https://github.com/kadraman/beatbax-fm1/issues/36"
area: ui
related:
  - "specs/complete/005-graphical-composer/spec.md"
  - "specs/complete/013-song-navigation/spec.md"
  - "specs/features/015-panel-fixes/spec.md"
  - "specs/features/017-song-form-arrangement/spec.md"
---

# Feature Specification: Classic Song screen — a landing page

## Summary

A **classic** song (`channel N => inst X seq Y`) is what `NEW SONG` creates and what most `.bax`
files from BeatBax Desktop look like. On that shape the Song screen — the session's home, since
`HOME` backs out to it from everywhere — spends all four knobs on values other pages already own.
This feature reduces the classic Song screen to the two jobs that are about the song's routing,
leaves `SEL = MAKE SECTIONAL` as its headline action, and keeps the tempo/steps pairing on `GLO`
only.

## Problem

| Song (classic) knob | Already available on |
|---|---|
| K1 `TEMPO` | `GLO` K3 `TEMPO` |
| K2 `STEPS/BAR` | `GLO` K4 `STEPS/BAR` |
| K3 `CHANNEL` | `CURSOR` on the same page, `MIX` K4, `MIX` `CURSOR` |
| K4 `INSTRUMENT` | `INSTRUMENT` page `SEL` = `USE FOR CHANNEL` |

Two places for one value is a defect of its own on a panel with four knobs and no undo: the user
cannot tell which screen is authoritative, and the help card and the generated matrix have to
document both. The screen's unique content is the `CLASSIC SONG` / `SEL = BUILD` notice and the
four-lane overview.

## User scenarios

### User Story 1 — The home screen states the song, not the settings (Priority: P1)

**Why this priority**: it is the first screen a new song shows and the one `HOME` always returns to.

**Independent test**: on a fresh `NEW SONG`, the strip reads `CHANNEL` / `INSTRUMENT` / `UNUSED
HERE` / `UNUSED HERE`, and tempo/steps are edited on `GLO`.

**Acceptance scenarios**:

1. **Given** a classic song on Song, **When** K1 turns, **Then** the channel cursor moves and the
   four lanes follow; `CURSOR` still moves the same cursor.
2. **Given** a classic song on Song, **When** K2 turns, **Then** the channel's instrument changes and
   `PLAY` reflects it.
3. **Given** a classic song on Song, **When** K3 or K4 turns, **Then** the panel answers
   `K3: UNUSED HERE` / `K4: UNUSED HERE` and no value is shown for them.
4. **Given** a classic song, **When** tempo or steps per bar is needed, **Then** `GLO` edits it and the
   Song title bar/notice shows the current tempo read-only.

### User Story 2 — Conversion stays one press (Priority: P1)

**Why this priority**: `SEL` is the only unique job left on the screen, so it must not be weakened.

**Independent test**: `SEL` on a classic Song converts and the strip switches to the builder map.

**Acceptance scenarios**:

1. **Given** a classic song, **When** `SEL` is pressed, **Then** the song becomes sectional, the
   toast says so, and the strip becomes `PATTERN` / `INSTRUMENT` / `TEMPO` / `FORM` with no reload
   (013 FR-005 behaviour).
2. **Given** that just-converted song, **When** the user presses `HOME` from another screen, **Then**
   they land on the builder, not on a stale classic face.
3. **Given** a song the conversion must refuse (see the lossless-conversion spec), **When** `SEL` is
   pressed, **Then** the named reason is shown and the screen stays classic.

### Edge cases

- A song with more than four channels' worth of information? Not possible on Game Boy: four lanes.
- A classic song whose channel has no instrument bound: K2 answers the existing named toast rather
  than a silent turn.
- A structured song never sees this map (its strip is 017's).

## Requirements

### Functional requirements

- **FR-001**: On a classic Song page, `K1` MUST select the channel (`CURSOR` keeps the same job) and
  `K2` MUST set that channel's instrument.
- **FR-002**: `K3` and `K4` MUST read `UNUSED HERE` on a classic Song page and MUST show no value;
  tempo and steps per bar MUST be editable on `GLO` only.
- **FR-003**: `SEL` MUST keep `MAKE SECTIONAL`, and the drawn notice MUST state it (as it does today
  with `SEL = BUILD`).
- **FR-004**: Labels and jobs MUST come from the single control table for both song shapes, so the
  drawn strip, the hold-`HOME` help card and `docs/ui/controls-matrix.md` cannot disagree, and the
  "every control has a job" gate MUST keep passing for the classic shape.
- **FR-005**: No `.bax`, song-model or audio change: canonical text and the compiled blob MUST stay
  byte-identical, and the BeatBax oracle round-trip MUST stay green.
- **FR-006**: A structured song's Song page MUST be unaffected (its map is feature 017).

### Non-goals

- Removing the classic song shape: `.bax` files from BeatBax Desktop stay editable as they are.
- Redesigning the `GLO` page (tempo, steps per bar, root, mode already live there in that order).
- A 2-D cursor, or role lanes, on the classic face.

## Success criteria

- **SC-001**: On a classic song no value is editable from two pages: tempo/steps only on `GLO`, and
  the Song screen keeps channel + instrument routing.
- **SC-002**: `make test-composer` asserts the classic strip (`CHANNEL`, `INSTRUMENT`, `UNUSED HERE`,
  `UNUSED HERE`), the two unused values being blank, and the `GLO` tempo/steps edits still working.
- **SC-003**: `docs/ui/controls-matrix.md` and `docs/ui/screenshots/song-classic.png` regenerate and
  agree with the help card.
- **SC-004**: `make test-engine` golden unchanged; a hardware pass is recorded in
  `docs/hardware/checklist-018.md`.

## Assumptions

- The `GLO` page is reachable from every screen (`BTN_GLO`), so moving tempo/steps there costs no
  extra navigation on the device.
- 005's classic strip is not load-bearing for any workflow the guides teach; the tutorial is updated
  with this feature.

## Open questions

- Whether the title bar should show the tempo read-only on classic Song (one line of nine cells) or
  leave the value entirely to `GLO`; decide from the canvas frame at arm's length.

## References

- Issue: [#36](https://github.com/kadraman/beatbax-fm1/issues/36)
- `specs/complete/005-graphical-composer/spec.md` D1/D8 (screen order, Song meaning)
- `specs/complete/013-song-navigation/spec.md` (classic map kept as-is; conversion in place)
- `specs/features/015-panel-fixes/spec.md` (Steps/bar moved to `GLO`; `NEW SECTION?` card)
- `specs/global/ui.md` (K1–K4 must always be four labeled parameters)
