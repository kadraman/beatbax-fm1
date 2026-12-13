---
title: "Song builder: arrange the form"
id: 17
slug: "song-form-arrangement"
status: draft
authors: ["kadraman"]
created: 2026-12-13
updated: 2026-12-13
issue: "https://github.com/kadraman/beatbax-fm1/issues/35"
area: ui
related:
  - "specs/complete/012-shared-visual-vocabulary/spec.md"
  - "specs/complete/013-song-navigation/spec.md"
  - "specs/features/015-panel-fixes/spec.md"
---

# Feature Specification: Song builder — arrange the form

## Summary

The Song screen became the section/form builder in feature 012 and got its 2-D navigation in 013,
but it can only **add** and **rename** sections. It cannot arrange them: reordering, removing a
section from the form, and removing a section definition all exist as edit operations
(`edit_form_move`, `edit_form_remove_at`, `edit_section_remove`) with **no control wired to them**.
This feature gives the builder those gestures and settles the duplicate it shares with the Sequence
page by retiring Song's tile edit: Song owns the form, Sequence owns the tiles.

## Problem

| Gap | Evidence |
|---|---|
| A section cannot be moved within the form | `edit_form_move()` in `host/composer/edit.c`, no caller in `composer.c` |
| A section cannot be removed from the form | `edit_form_remove_at()` exists, no caller |
| A section definition cannot be removed | `edit_section_remove()` exists, no caller |
| Song and Sequence edit the same tile | `song_knob()` `EDIT`+K1 and `sequence_knob()` K1 both call `edit_section_set_pattern()` |

On device, a song therefore keeps the section order it arrived with: the builder can grow a form but
never shorten or reorder it, so every real arrangement still needs BeatBax Desktop. And because both
screens edit the tile's pattern, a user cannot tell which screen owns that value — which is the
overlap reported against 015.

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
3. **Given** a song with two forms sharing sections, **When** a section is reordered in `f1`,
   **Then** `f2` is unchanged.

### User Story 2 — Remove a section (Priority: P1)

**Why this priority**: an accidental extra section is otherwise permanent on the device.

**Independent test**: `EDIT`+`SEL` on a section asks first, `SEL` removes it, `HOME` cancels.

**Acceptance scenarios**:

1. **Given** the cursor on a section, **When** `EDIT`+`SEL` is pressed, **Then** a `REMOVE SECTION?`
   card appears (`SEL` = yes, `HOME` = no) and no other control answers it.
2. **Given** that card, **When** `SEL` is pressed, **Then** the section leaves the form and its
   definition is removed if no other form lists it.
3. **Given** a section another form still plays, **When** removal is confirmed, **Then** it is
   refused with a named reason and the model is unchanged.
4. **Given** the last section of the form, **When** removal is confirmed, **Then** the form is empty
   and the strip shows the `+` stop where `SEL` adds one again.

### User Story 3 — One owner per value (Priority: P2)

**Why this priority**: it is the fix for the Song/Sequence overlap; it costs a shipped gesture.

**Independent test**: `EDIT`+K1 on Song reports the unused response; K1 on Sequence edits the tile.

**Acceptance scenarios**:

1. **Given** a structured song on Song, **When** `EDIT`+K1 turns, **Then** the panel answers
   `EDIT+K1: UNUSED HERE` (tiles are edited on Sequence) instead of silently changing the song.
2. **Given** the same song on Sequence, **When** K1 turns, **Then** the tile's pattern changes and
   both screens show the new name.
3. **Given** either shape, **When** `make controls-matrix` runs, **Then** the Song rows, the help card
   and the drawn strip agree.

### Edge cases

- Empty form (`section_count == 0`): all three gestures answer a named toast; `SEL` on the `+` stop
  is the only way back to a section.
- A section whose name a second form lists: reordering is per form and never touches the definition.
- `EDIT` held while `CURSOR` turns stays `RENAME SECTION` (013 behaviour), not reorder.
- A section being removed while it is the cursor target of a stale `sec_pat`: the cursor clamps to
  the last remaining section.

## Requirements

### Functional requirements

- **FR-001**: On a structured Song page, `EDIT`+`PAGE` MUST move the selected section one position
  within the active form, clamped at both ends, never duplicating or dropping a section, and MUST
  keep the cursor on the moved section.
- **FR-002**: On a structured Song page, `EDIT`+`SEL` MUST open a `REMOVE SECTION?` confirm card
  (`SEL` = yes, `HOME` = no, no other control answers it) and remove the section from the active form
  on confirmation.
- **FR-003**: Removing the last form reference to a section MUST also remove the section definition;
  a definition another form lists MUST be kept, and a removal that would break a form MUST be refused
  with a named reason and leave the model unchanged.
- **FR-004**: `EDIT`+K1 on the Song page MUST be retired for the structured shape: the control table
  MUST report it unused, and the tile's pattern MUST be edited on the Sequence page only.
- **FR-005**: Labels and jobs MUST come from `ctl_*_label()` / `ctl_job()` for both song shapes, so the
  canvas strip, the hold-`HOME` help card, `docs/ui/controls-matrix.md` and the dispatch cannot
  disagree; the "every control has a job" gate MUST cover the Song page in both shapes.
- **FR-006**: No `.bax`, song-model or audio change: canonical text and the compiled blob MUST stay
  byte-identical (`host/tests/engine/golden.txt` unchanged), and `beatbax verify` MUST stay green over
  every song the edits produce.
- **FR-007**: A classic song's Song page MUST be unchanged by this feature (its map is feature 018).

### Non-goals

- Creating a form on the panel (forms stay authored in `.bax` / BeatBax Desktop; 015 non-goal kept).
- Per-tile transposition, instrument override or repeat modifiers inside a section part (see the
  lossless-conversion spec: a part is a plain pattern list).
- Moving tiles between sections, or copying a section.
- A 2-D cursor on the classic Song page.

## Success criteria

- **SC-001**: A four-section form is reordered and shortened entirely on the panel, and the written
  `.bax` `form` line matches the drawn order (`make test-composer` asserts the round-trip).
- **SC-002**: `EDIT`+K1 on Song reports unused; `make test-composer` fails if the retired gesture still
  edits.
- **SC-003**: `docs/ui/controls-matrix.md` and `docs/ui/screenshots/song-structured.png` regenerate and
  agree with the strip and the help card.
- **SC-004**: `make test-engine` golden unchanged; `make test-composer` oracle verification green.
- **SC-005**: A hardware pass is recorded in `docs/hardware/checklist-017.md`.

## Assumptions

- The FM-1 reports the ALGORITHM knob as `ENC_PAGE` and the SELECT knob as `ENC_CURSOR` (005 D3), so
  `EDIT`+`PAGE` is reachable while `EDIT` is held.
- Section identity is the name in the form (`section_names[]`), so moving a section moves a reference,
  not the definition.

## Open questions

- Whether removal should offer "empty section only" vs "delete definition" as separate gestures; the
  plan settles it from the FR-003 rule once the refusal texts are written.

## References

- Issue: [#35](https://github.com/kadraman/beatbax-fm1/issues/35)
- `specs/complete/012-shared-visual-vocabulary/spec.md` (Song = section/form builder)
- `specs/complete/013-song-navigation/spec.md` (CURSOR = section, PAGE = role, the `+` stop)
- `specs/features/015-panel-fixes/spec.md` (Song K4 = FORM, `NEW SECTION?` card, Sequence page)
- `specs/global/ui.md`, `docs/song-model.md` §8–§9
