---
title: "Panel fixes from the 013/014 hardware pass"
id: 15
slug: "panel-fixes"
status: in-progress
authors: ["kadraman"]
created: 2026-12-11
updated: 2026-12-11
issue: "https://github.com/kadraman/beatbax-fm1/issues/32"
area: ui
---

# Feature Specification: Panel fixes from the 013/014 hardware pass

## Summary

Fixes for what the real FM-1 showed while running the 013 and 014 checklists:

1. the **Instrument / Envelope page draws a fixed polyline** on the canvas renderer — every
   instrument looks the same and the wave has nothing to edit;
2. the **K1–K4 values are unreadable** at arm's length (small font);
3. **Song K4 = Steps/bar is meaningless** in the builder, where a *form* switch is missing instead;
4. **Sequence PAGE does not move down** — it paged the same axis as CURSOR, by more than the visible
   row.

## Problem

| # | What the panel did | Why |
|---|---|---|
| 1 | Same waveform for every instrument; K1 on the wave page changed nothing on screen | `screens.c` `cv_instrument()` drew a hard-coded `canvas_polyline`; the envelope/wave graphics were only ever written for the legacy **grid** renderer, which the device stopped using in 012 |
| 2 | K1–K4 values needed close inspection | `cv_knobs()` drew values in the 4 px-pitch small font in the 150–236 px strip |
| 3 | Turning K4 on the Song builder edited Steps/bar | 013 put song settings on the last free knob instead of using it for the builder's own gap: a multi-`form` song has no way to select a form |
| 4 | PAGE on Sequence jumped tiles; "did not move down" | `page_enc()` moved `tile` by `SEQ_TILES_PER_PAGE = 8` — the same axis as CURSOR and larger than the ~4 visible slots |

## Requirements

### Functional requirements

- **FR-001**: `cv_instrument()` MUST draw the selected instrument's real data: for a wave voice the
  32 samples of the current 16-sample window (with the cursor bar outlined on the envelope page);
  otherwise the hardware envelope (level, direction, period) with its values.
- **FR-002**: The wave cursor bar MUST follow `wave_cursor`/`wave_scroll` and redraw when K1, the
  cursor knob, PAGE or a preset changes the wave.
- **FR-003**: K1–K4 values MUST be drawn in the normal (8 px-pitch) font, right-aligned in the value
  strip, and MUST stay clear of the labels.
- **FR-004**: On the Song builder K3 MUST remain Tempo and K4 MUST select the active **form**
  (clamped, no creation); a knob the table labels `UNUSED HERE` MUST be routed to the unused
  response instead of being dispatched.
- **FR-005**: On the Sequence page `PAGE` MUST move the channel lane (vertical); K4 MUST be unused
  and say so. CURSOR keeps scrolling the lane's tiles.
- **FR-006**: No `.bax`, model or audio change; golden fingerprints unchanged.
- **FR-007**: A wave instrument's own page MUST be a wave editor: K1 sets the sample under the
  cursor, CURSOR walks the samples, PAGE jumps a 16-sample window, K2 is the wave volume, K3 selects
  the instrument and K4 the length; the highlighted bar follows the cursor and the graph redraws on
  every edit. The `ENV` page keeps its preset on K3.
- **FR-008**: A pulse instrument's graph MUST show the duty square (so K1 changes what is drawn).
- **FR-009**: Adding a section to a form MUST ask first (`NEW SECTION?` card, `SEL` = yes,
  `HOME` = no) instead of creating one on a single press.
- **FR-010**: Adding a pattern to a channel's sequence MUST ask which pattern (`ADD WHICH
  PATTERN?`: the song's patterns plus a `NEW PATTERN` entry; CURSOR/PAGE pick, `SEL` adds,
  `HOME` cancels) instead of silently taking the next one.
- **FR-011**: `EDIT` + the section knob on a structured Song MUST open `RENAME SECTION` (same
  character wheel as the pattern rename) and rename the section **and every form reference** to it,
  all-or-nothing; the existing refusals (empty, bad shape, name taken) apply.
- **FR-012**: The wave editor MUST draw the instrument's whole wave — `count` samples (16 or 32,
  as the model holds) — with the cursor bar outlined; PAGE jumps 16 samples and CURSOR walks one.
  No hidden window.
- **FR-013**: Mix `K1` MUST change a channel's level for every voice, including wave channels
  (whose level is the wave volume) — it previously edited `vol` only and did nothing there.

### Non-goals

- Mix `PAGE` stays unused (K1 already edits the channel level; a PAGE volume would duplicate it).
- No new form *creation* gesture (forms are authored in `.bax`/BeatBax Desktop; K4 only selects).
- No redesign of the pages beyond the fixes above.

## Success criteria

- **SC-001**: `docs/ui/screenshots/instrument.png` and `envelope.png` regenerate with the wave/
  envelope drawings and differ per voice (host frames).
- **SC-002**: `make test-composer` covers: the wave graph follows the cursor, K1 edits a sample,
  Song K4 switches forms (single-form songs are a no-op), Sequence PAGE moves the channel and K4
  answers `K4: UNUSED HERE`.
- **SC-003**: The regenerated screenshots show legible K1–K4 values (host frames, human check).
- **SC-004**: `make test-engine` golden unchanged; `make canvas-doc` invariants pass.
- **SC-005**: `docs/hardware/checklist-013.md` and `checklist-014.md` record the pass results and the
  re-test rows for this fix.

## Assumptions

- The device renders through `screens_render_canvas()` (012); the grid renderer stays host-only.
- "Legible" is judged from the host frames plus the next hardware session.

## References

- Issue: [#32](https://github.com/kadraman/beatbax-fm1/issues/32)
- `docs/hardware/checklist-013.md`, `docs/hardware/checklist-014.md` (the pass that found these)
- `specs/features/013-song-navigation/spec.md`, `specs/features/014-page-knob-coverage/spec.md`
