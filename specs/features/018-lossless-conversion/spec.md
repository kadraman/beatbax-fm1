---
title: "Classic to sectional conversion is lossless or refused"
id: 18
slug: "lossless-conversion"
status: draft
authors: ["kadraman"]
created: 2026-12-13
updated: 2026-12-13
issue: "https://github.com/kadraman/beatbax-fm1/issues/37"
area: song-model
related:
  - "specs/features/017-song-form-ownership/spec.md"
  - "specs/complete/012-shared-visual-vocabulary/spec.md"
  - "specs/complete/013-song-navigation/spec.md"
  - "specs/complete/015-panel-fixes/spec.md"
  - "specs/global/song-model.md"
---

# Feature Specification: Lossless conversion

## Summary

On a classic song, `SEL` (`MAKE SECTIONAL`) converts the song to the section/form shape that then
drives playback. `edit_song_make_sectional()` copies each bound sequence's items into a role part by
**pattern name only**, so every per-tile modifier is dropped from the structure that plays — silently.
This feature makes the conversion **lossless or refused**: refuse with a named reason when a tile
carries a modifier a section part cannot express, and when conversion succeeds, leave the file
stating one structure instead of two.

## Problem

Measured on the current tree (throwaway probe against `edit.c`, 2026-12-13):

```text
seq s1 = p1:oct(-1) p2*2          item 0: pattern_name "p1", raw "p1:oct(-1)", oct=-1
convert: EDIT_OK                   no refusal, no message
section section1 { mel = p1 p2*2 } :oct(-1) gone; *2 survived by accident
written:  seq s1 = p1:oct(-1) p2*2     orphan — no channel uses it
          section section1 { mel = p1 p2*2 }
          form f1 = section1
          channel auto form f1 inst=lead|lead|lead|lead
```

Three defects in one operation:

| # | Defect |
|---|---|
| 1 | The audio changes: the tile that was an octave down now plays at the pattern's own octave |
| 2 | The user is told the opposite: the guide says "Everything you wrote keeps playing" |
| 3 | The saved `.bax` states two different structures: an unbound `seq` list and the sections that actually play |

`bax_seq_item_t` carries `raw`, `inst_override`, `oct_offset`, `vol_override` and named effects;
`bax_section_part_t` carries pattern names only, and BeatBax owns those semantics
(`docs/song-model.md` §8), so the model cannot be extended locally to hold them.

## User scenarios

### User Story 1 — Refuse rather than silently rewrite (Priority: P1)

**Why this priority**: the constitution forbids silently simplifying a song to make it fit; this is
that case on the device's most-used structural action.

**Independent test**: a song whose bound sequence carries `:oct(-1)` refuses conversion with a
message naming the sequence, the tile and the modifier, and the model is unchanged.

**Acceptance scenarios**:

1. **Given** `seq s1 = p1:oct(-1)` bound to channel 1, **When** `SEL` is pressed on the Song screen,
   **Then** the toast reads e.g. `CONVERT: s1 TILE 1 HAS :oct(-1)`, the song stays classic, and
   `PLAY` is unchanged.
2. **Given** the same song, **When** the conversion is attempted twice, **Then** both attempts refuse
   identically and nothing is half-converted (no new section, form or `channel auto` line).
3. **Given** a song whose bound sequence has no modifiers, **When** `SEL` is pressed, **Then** the
   conversion succeeds and `PLAY` is bit-identical before and after.

### User Story 2 — One structure in the saved file (Priority: P2)

**Why this priority**: an unconverted orphan `seq` block makes the file lie about what plays, and the
next host-side edit has to guess which structure is real.

**Independent test**: after a successful conversion, the written `.bax` contains the section, the
form and `channel auto`, and no `seq` definition the conversion consumed.

**Acceptance scenarios**:

1. **Given** a lossless classic song, **When** it is converted and written, **Then** no `seq` block
   from the consumed channels remains and `beatbax verify` accepts the file without warnings.
2. **Given** that written file, **When** it is parsed again and written, **Then** the text is
   byte-identical (idempotence).
3. **Given** a sequence shared by two channels, **When** the song converts, **Then** both role parts
   receive its items and the definition is removed once.

### Edge cases

- A `pat`-bound channel (`channel N => pat a b`): the items are patterns with no modifiers, so it
  converts; a modified `pat` reference refuses like `seq`.
- A channel bound to nothing: it contributes an empty part, as today.
- A song already sectional: `MAKE SECTIONAL` keeps its existing refusal, unchanged.
- A sequence item whose pattern does not exist: refused today by the parser; the conversion never
  sees it.
- Refusal must not allocate: the check runs before `edit_section_new()`, so a refusal leaks nothing.

## Requirements

### Functional requirements

- **FR-001**: The classic → sectional conversion MUST be refused with a named reason when any bound
  sequence item carries a modifier a section part cannot express (`:oct`, `:inst`, `:vol`, `:rev`,
  `:slow`, `:fast`, `:st`, `:trans`, `:semitone`, a named effect, or a `*n` repeat). The message MUST
  name the sequence, the tile and the modifier, and MUST fit the toast/text budget.
- **FR-002**: The refusal MUST be all-or-nothing: no section, form, `channel auto` line or channel
  rebinding may be created before the check passes; the model MUST be byte-identical after a refusal.
- **FR-003**: A successful conversion MUST preserve what plays: the same patterns, in the same order,
  on the same channels, with the same instruments.
- **FR-004**: A successful conversion MUST remove the sequence definitions and `channel N => seq …`
  bindings it consumed, so the written `.bax` requires no second reading to know what plays.
- **FR-005**: The panel MUST report the refusal through the existing toast path and MUST NOT report
  success; the user guide and tutorial MUST describe the real behaviour of `SEL`.
- **FR-006**: No new `.bax` syntax, directive or model field; BeatBax keeps ownership of the
  section/part/`channel auto` semantics.
- **FR-007**: `make test-composer` (writer + `beatbax verify` oracle) and `make test-engine` (golden
  fingerprints) MUST stay green; canonical text for songs that do not convert is unchanged.

### Non-goals

- Teaching section parts to carry transposition or instrument overrides (a `.bax` language change,
  owned by BeatBax; see the shared visual vocabulary).
- Converting structured songs, or offering a "convert anyway, drop the modifiers" option.
- Changing the Sequence screen's per-tile editing for classic songs (it keeps `:oct`).

## Success criteria

- **SC-001**: A modifier fixture refuses conversion, names sequence + tile + modifier, and leaves the
  model byte-identical (`make test-composer` asserts the written text before/after).
- **SC-002**: A plain fixture converts, plays identically (compiled blob fingerprint equal for the
  converted song), and writes a file with no orphan `seq` block.
- **SC-003**: `beatbax verify` reports no warnings on every converted fixture.
- **SC-004**: The guide's `SEL` / conversion text matches the behaviour, and a hardware pass is
  recorded in `docs/hardware/checklist-018.md`.

## Assumptions

- `edit_song_editable()`/`song_is_classic()` remain the gate for "is this a classic song"; this
  feature changes what conversion does, not when it is offered.
- The refusal can be computed from `bax_seq_item_t` (`raw` non-empty beyond the pattern name, or
  `oct_offset != 0`, `inst_override[0]`, `vol_override >= 0`, `effect[0]`), so no model change is
  needed.
- Dropping the consumed `seq` blocks is safe because every channel they served is now routed by the
  form; a sequence no channel used was already dead weight.

## Open questions

- Whether a partial conversion (converting the lossless channels and refusing only the modified one)
  is ever wanted; the spec currently refuses the whole operation, per the constitution.

## References

- Issue: [#37](https://github.com/kadraman/beatbax-fm1/issues/37)
- `docs/song-model.md` §7–§9 (channel bindings, sections, forms, `channel auto`)
- `specs/global/song-model.md` ("refuse unsupported constructs with a named reason"; no invented
  syntax)
- `specs/complete/012-shared-visual-vocabulary/spec.md` (the conversion was introduced here)
- `specs/complete/015-panel-fixes/spec.md` (`NEW SECTION?` card; the conversion notice)
