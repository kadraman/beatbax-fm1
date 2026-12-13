---
title: "Song owns the form, Sequence owns the tiles"
id: 17
slug: "song-form-ownership"
status: draft
authors: ["kadraman"]
created: 2026-12-13
updated: 2026-12-13
issue: "https://github.com/kadraman/beatbax-fm1/issues/35"
area: ui
related:
  - "specs/complete/005-graphical-composer/spec.md"
  - "specs/complete/012-shared-visual-vocabulary/spec.md"
  - "specs/complete/013-song-navigation/spec.md"
  - "specs/features/015-panel-fixes/spec.md"
  - "specs/features/018-lossless-conversion/spec.md"
---

# Feature Specification: Song owns the form, Sequence owns the tiles

## Summary

Two screens currently hold the same information and neither is complete. The Song screen became the
section/form builder in feature 012, but it can only **add** and **rename** sections: the operations
that would arrange a form (`edit_form_move`, `edit_form_remove_at`, `edit_section_remove`) exist with
no control wired to them. Meanwhile both screens edit a tile's pattern, so the panel cannot answer
"where do I change this?" — and on a **classic** song, which is what `NEW SONG` creates, the Song
screen spends all four knobs on values other pages already own.

This feature settles the split for both song shapes:

| Screen | Owns |
|---|---|
| **Song** | The song's structure: the active form, its section order, section names, the role instruments, the tempo, and the conversion to sectional |
| **Sequence** | The tiles of one section (or one channel's sequence): add, change, move, remove |

No value is editable from two screens.

## Problem

| Gap | Evidence |
|---|---|
| A section cannot be moved within the form | `edit_form_move()` in `host/composer/edit.c`, no caller in `composer.c` |
| A section cannot be removed from the form | `edit_form_remove_at()` exists, no caller |
| A section definition cannot be removed | `edit_section_remove()` exists, no caller |
| Song and Sequence edit the same tile's pattern | `song_knob()` `EDIT`+K1 and `sequence_knob()` K1 both call `edit_section_set_pattern()` |
| The classic Song screen duplicates four values | K1 `TEMPO` = `GLO` K3, K2 `STEPS/BAR` = `GLO` K4, K3 `CHANNEL` = `CURSOR` here + `MIX` K4 + `MIX` `CURSOR`, K4 `INSTRUMENT` = `INSTRUMENT` `SEL` = `USE FOR CHANNEL` |

So a song built on device keeps whatever section order it arrived with (every real arrangement still
needs BeatBax Desktop), the user cannot tell which screen owns a tile, and the session's home screen —
`HOME` backs out to Song from everywhere — is a second settings page.

## User scenarios

### User Story 1 — Reorder the form (Priority: P1)

**Why this priority**: without it the builder cannot express a song's structure, which is its whole
purpose since 012.

**Independent test**: a three-section form is reordered twice on the panel and the written `.bax`
`form` line follows.

**Acceptance scenarios**:

1. **Given** a structured song with `form f1 = a, b, c` and the cursor on `b`, **When** `EDIT`+`PAGE`
   turns +1, **Then** the form reads `a, c, b`, the cursor stays on the moved section, and nothing is
   created or dropped.
2. **Given** the cursor on the first section, **When** `EDIT`+`PAGE` turns −1, **Then** nothing
   changes (clamped) and no control reports "unused".
3. **Given** two forms sharing sections, **When** a section is reordered in `f1`, **Then** `f2` is
   unchanged.

### User Story 2 — Remove a section (Priority: P1)

**Why this priority**: an accidental extra section is otherwise permanent on the device.

**Independent test**: `EDIT`+`SEL` on a section asks first, `SEL` removes it, `HOME` cancels.

**Acceptance scenarios**:

1. **Given** the cursor on a section, **When** `EDIT`+`SEL` is pressed, **Then** a `REMOVE SECTION?`
   card appears (`SEL` = yes, `HOME` = no) and no other control answers it.
2. **Given** that card, **When** `SEL` is pressed, **Then** the section leaves the form and its
   definition is removed when no other form lists it.
3. **Given** a section another form still plays, **When** removal is confirmed, **Then** it is refused
   with a named reason and the model is unchanged.
4. **Given** the last section of the form, **When** removal is confirmed, **Then** the form is empty
   and the strip shows the `+` stop where `SEL` adds one again.

### User Story 3 — A classic song's Song screen is a landing page (Priority: P1)

**Why this priority**: it is the first screen a new song shows and the one `HOME` always returns to.

**Independent test**: on a fresh `NEW SONG`, the strip reads `CHANNEL` / `INSTRUMENT` / `UNUSED HERE`
/ `UNUSED HERE`, and tempo/steps are edited on `GLO`.

**Acceptance scenarios**:

1. **Given** a classic song on Song, **When** K1 turns, **Then** the channel cursor moves and the four
   lanes follow; `CURSOR` still moves the same cursor.
2. **Given** a classic song on Song, **When** K2 turns, **Then** the channel's instrument changes and
   `PLAY` reflects it.
3. **Given** a classic song on Song, **When** K3 or K4 turns, **Then** the panel answers
   `K3: UNUSED HERE` / `K4: UNUSED HERE` and neither shows a value.
4. **Given** a classic song, **When** tempo or steps per bar is needed, **Then** `GLO` edits it, and
   no other page edits the same value.
5. **Given** a classic song, **When** `SEL` is pressed, **Then** the song becomes sectional, the notice
   says so, and the strip becomes `PATTERN` / `INSTRUMENT` / `TEMPO` / `FORM` with no reload
   (013 FR-005). A conversion the lossless rule refuses shows its named reason and stays classic.

### User Story 4 — One owner per value (Priority: P2)

**Why this priority**: it is the fix for the reported overlap, and it costs a shipped gesture.

**Independent test**: `EDIT`+K1 on Song reports the unused response; K1 on Sequence edits the tile.

**Acceptance scenarios**:

1. **Given** a structured song on Song, **When** `EDIT`+K1 turns, **Then** the panel answers
   `EDIT+K1: UNUSED HERE` (tiles are the Sequence screen's job) instead of silently changing the song.
2. **Given** the same song on Sequence, **When** K1 turns, **Then** the tile's pattern changes and both
   screens show the new name.
3. **Given** either shape, **When** `make controls-matrix` runs, **Then** the Song and Sequence rows,
   the help card and the drawn strips agree.

### Edge cases

- Empty form (`section_count == 0`): every structural gesture answers a named toast; `SEL` on the `+`
  stop is the way back to a section.
- A classic song whose channel has no instrument bound: K2 answers the existing named toast rather
  than a silent turn.
- `EDIT` held while `CURSOR` turns stays `RENAME SECTION` (013 behaviour), not reorder.
- A section being removed while `sec_pat` points past the remaining tiles: the cursor clamps.
- A structured song never sees the classic map, and vice versa.

## Requirements

### Functional requirements

- **FR-001**: On a structured Song page, `EDIT`+`PAGE` MUST move the selected section one position
  within the active form, clamped at both ends, never duplicating or dropping a section, and MUST keep
  the cursor on the moved section.
- **FR-002**: On a structured Song page, `EDIT`+`SEL` MUST open a `REMOVE SECTION?` confirm card
  (`SEL` = yes, `HOME` = no, no other control answers it) and remove the section from the active form
  on confirmation.
- **FR-003**: Removing the last form reference to a section MUST also remove the section definition; a
  definition another form lists MUST be kept, and a removal that would break a form MUST be refused
  with a named reason and leave the model unchanged.
- **FR-004**: `EDIT`+K1 on a structured Song page MUST be retired: the control table reports it unused
  and the tile's pattern is edited on the Sequence page only. The Sequence page keeps add (`SEL`),
  change (K1), move (`EDIT`+`CURSOR`) and remove (`EDIT`+`SEL`).
- **FR-005**: On a classic Song page, `K1` MUST select the channel (`CURSOR` keeps the same job) and
  `K2` MUST set that channel's instrument.
- **FR-006**: On a classic Song page, `K3` and `K4` MUST read `UNUSED HERE` and show no value; tempo
  and steps per bar are edited on `GLO` only, so no value is editable from two pages.
- **FR-007**: `SEL` MUST keep `MAKE SECTIONAL` on a classic Song page, with the drawn notice stating
  it, and the conversion MUST land on the same screen with the builder map immediately (013 FR-005);
  a refused conversion (feature 018) MUST show its named reason and keep the classic face.
- **FR-008**: Labels and jobs MUST come from one control table for both pages and both song shapes, so
  the drawn strip, the hold-`HOME` help card, the dispatch and `docs/ui/controls-matrix.md` cannot
  disagree; the "every control has a job" gate MUST cover the Song and Sequence pages in both shapes.
- **FR-009**: No `.bax`, song-model or audio change: canonical text and the compiled blob MUST stay
  byte-identical (`host/tests/engine/golden.txt` unchanged), and `beatbax verify` MUST stay green over
  every song the edits produce.
- **FR-010**: Every physical control MUST keep a job or an explicit unused response on every page and
  shape; no gesture may become silent.

### Non-goals

- Creating a form on the panel (forms stay authored in `.bax` / BeatBax Desktop; 015 non-goal kept).
- Per-tile transposition, instrument override or repeat modifiers inside a section part (see feature
  018: a part is a plain pattern list).
- Moving tiles between sections, or copying a section.
- A 2-D cursor or role lanes on the classic Song page.
- Removing the classic song shape: `.bax` files from BeatBax Desktop stay editable as they are.
- Redesigning the `GLO` page (tempo, steps per bar, root, mode already live there in that order).

## Success criteria

- **SC-001**: A four-section form is reordered and shortened entirely on the panel, and the written
  `.bax` `form` line matches the drawn order (`make test-composer` asserts the round-trip).
- **SC-002**: `EDIT`+K1 on Song reports unused; `make test-composer` fails if the retired gesture still
  edits, and K1 on Sequence still edits the tile.
- **SC-003**: On a classic song no value is editable from two pages: the strip reads `CHANNEL`,
  `INSTRUMENT`, `UNUSED HERE`, `UNUSED HERE`, the surplus values are blank, and `GLO` still edits
  tempo and steps per bar.
- **SC-004**: `docs/ui/controls-matrix.md`, `docs/ui/screenshots/song-classic.png`,
  `song-structured.png` and the new confirm card regenerate and agree with the strips and the help
  card.
- **SC-005**: `make test-engine` golden unchanged; `make test-composer` oracle verification green.
- **SC-006**: A hardware pass is recorded in `docs/hardware/checklist-017.md` (reorder, remove,
  refusal, retired gesture, classic strip, conversion).

## Assumptions

- The FM-1 reports the ALGORITHM knob as `ENC_PAGE` and the SELECT knob as `ENC_CURSOR` (005 D3), so
  `EDIT`+`PAGE` is reachable while `EDIT` is held.
- Section identity is the name in the form (`section_names[]`), so moving a section moves a reference,
  not the definition.
- The `GLO` page is reachable from every screen (`BTN_GLO`), so moving tempo/steps there costs no extra
  navigation on the device.

## Open questions

- Whether removal offers "empty section only" vs "delete definition" as separate gestures; the plan
  settles it from the FR-003 rule once the refusal texts are written.
- Whether the classic title bar shows the tempo read-only or leaves it entirely to `GLO`; decide from
  the canvas frame at arm's length.

## References

- Issues: [#35](https://github.com/kadraman/beatbax-fm1/issues/35) (this feature);
  [#36](https://github.com/kadraman/beatbax-fm1/issues/36) closed and folded in here
- `specs/complete/005-graphical-composer/spec.md` D1/D8 (screen order, Song meaning)
- `specs/complete/012-shared-visual-vocabulary/spec.md` (Song = section/form builder)
- `specs/complete/013-song-navigation/spec.md` (CURSOR = section, PAGE = role, the `+` stop)
- `specs/features/015-panel-fixes/spec.md` (Song K4 = FORM, `NEW SECTION?` card, Sequence page)
- `specs/features/018-lossless-conversion/spec.md` (what `MAKE SECTIONAL` must refuse)
- `specs/global/ui.md`, `docs/song-model.md` §8–§9
