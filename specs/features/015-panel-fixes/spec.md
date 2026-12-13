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
   row;
5. *(revision 2026-12-12)* the **Instrument page changed its movement jobs by voice** — CURSOR/PAGE
   moved the instrument list on pulse/noise but the wave samples on a wave instrument, K3 duplicated
   the instrument selection, and the noise graph never changed (it drew the envelope);
6. *(revision 2026-12-13)* the **Sequence page advertised jobs it refuses** on a structured song —
   the strip printed the classic `OCTAVE` / `BIND SEQ`, while the handlers answer
   `K2/K3: UNUSED HERE`, and the value strip printed the section name under `BIND SEQ`.

## Problem

| # | What the panel did | Why |
|---|---|---|
| 1 | Same waveform for every instrument; K1 on the wave page changed nothing on screen | `screens.c` `cv_instrument()` drew a hard-coded `canvas_polyline`; the envelope/wave graphics were only ever written for the legacy **grid** renderer, which the device stopped using in 012 |
| 2 | K1–K4 values needed close inspection | `cv_knobs()` drew values in the 4 px-pitch small font in the 150–236 px strip |
| 3 | Turning K4 on the Song builder edited Steps/bar | 013 put song settings on the last free knob instead of using it for the builder's own gap: a multi-`form` song has no way to select a form |
| 4 | PAGE on Sequence jumped tiles; "did not move down" | `page_enc()` moved `tile` by `SEQ_TILES_PER_PAGE = 8` — the same axis as CURSOR and larger than the ~4 visible slots |
| 5 | On the Instrument page, CURSOR/PAGE changed job when a wave instrument was selected (list ↔ samples) and K3 also selected instruments; the noise graph drew the envelope, so K1 (WIDTH) never changed it | `cursor_enc()`/`page_enc()` branched on `composer_voice()`; `instrument_knob()` case 2 was an instrument selector for every voice; `cv_inst_graph()` had no noise signature and ignored `noise_width`; an unset duty drew 5 % while the strip said 50 % |
| 6 | On a structured song the Sequence strip printed `OCTAVE` and `BIND SEQ`, but turning those knobs answered `K2/K3: UNUSED HERE`, and the value strip showed the section name under `BIND SEQ` | `controls.c` had a structured map only for `PG_SONG`; `k_knobs[PG_SEQUENCE]` is the classic map, and the "every control has a job" test checked the Sequence page in its classic shape only |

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
- **FR-007** *(superseded by 016 FR-007)*: the wave editor is on `ENV`; the Instrument page shows a
  dim sample cursor and edits with K1 + `EDIT`+CURSOR while bare CURSOR/PAGE stay the instrument list.
- **FR-008** *(superseded by 016 FR-001)*: the pulse graph previews the envelope with a duty rail;
  K1 changes the rail marker.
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
- **FR-014**: The instrument header MUST show the page block when the list is longer than one PAGE
  jump (`<pos>/<total> P<page>/<pages> <name>`, e.g. `9/10 P2/2`), so a jump of 8 is visible even
  when the list clamps on its last instrument. The grid preview and the device canvas share the same
  header text.
- **FR-015**: The Envelope page MUST resolve `CURSOR`/`PAGE` jobs per voice in the control table:
  a wave voice gets `WAVE SAMPLE` / `PAGE OF 16 SAMPLES`; a pulse/noise envelope page answers
  `WAVE INSTRUMENT ONLY`. The Instrument page's jobs are the same for every voice (`INSTRUMENT` /
  `PAGE OF 8 INSTRUMENTS`). `docs/ui/controls-matrix.md` MUST print both voice maps so the strip,
  help card and matrix cannot claim a job the panel refuses.
- **FR-016**: The wave graph's header MUST name the current 16-sample block on the `ENV` editor
  (`WAVE <count> (<start>-<end>)`, e.g. `WAVE 32 (16-31)`); the Instrument page's preview shows
  `WAVE <count>`. The cursor MUST be clamped to the instrument's own `wave.count` whenever the
  selection changes.
- **FR-017**: An unset duty (`duty_x1000 == 0`) MUST be drawn as the 50 % hardware duty (the value
  the strip shows), and the Instrument page MUST draw one filled duty period plus the four
  hardware stops (12.5 / 25 / 50 / 75 %) so turning K1 is unmistakable.
- **FR-018** *(superseded by 016 FR-001)*: the Instrument page's pulse/noise graph previews the
  envelope with a duty rail (pulse) or width bar (noise); there is no LFSR art.
- **FR-019**: The Sequence page's K1–K4 map MUST follow the song's shape, resolved from the single
  control table: classic keeps `PATTERN` / `OCTAVE` / `BIND SEQ` / `UNUSED HERE`, and a structured
  song (whose lane is a section role part) is `PATTERN` only, with `K2`, `K3` and `K4` reading
  `UNUSED HERE` and showing no value. `docs/ui/controls-matrix.md` MUST print both shapes, and
  `make test-composer` MUST check the rendered strip and the knob values for both, so a knob can
  never advertise a job its handler refuses.

### Non-goals

- Mix `PAGE` stays unused (K1 already edits the channel level; a PAGE volume would duplicate it).
- No new form *creation* gesture (forms are authored in `.bax`/BeatBax Desktop; K4 only selects).
- No redesign of the pages beyond the fixes above.

## Success criteria

- **SC-001**: `docs/ui/screenshots/instrument.png` and `envelope.png` regenerate with the wave/
  envelope drawings and differ per voice (host frames).
- **SC-002**: `make test-composer` / `make canvas-doc` cover: the uniform Instrument map
  (CURSOR/PAGE = instrument list for pulse, noise **and** wave), K1 duty/width/wave-vol, K2
  volume/preset, K3 length, K4 unused, the ENV wave editor's sample walk, duty default 50 %,
  noise 7 ≠ 15 frames, the page block for a 10-instrument song, voice-aware ENV labels, Song K4
  forms (single-form songs are a no-op), Sequence PAGE = channel lane and K4 unused, and the
  Sequence strip for both song shapes (FR-019).
- **SC-003**: The regenerated screenshots show legible K1–K4 values (host frames, human check).
- **SC-004**: `make test-engine` golden unchanged; `make canvas-doc` invariants pass.
- **SC-005**: `docs/hardware/checklist-013.md` and `checklist-014.md` record the pass results and the
  re-test rows (013 row 14; 014 rows 5 and 8–10) for this fix, with the final header wording
  (`WAVE <count> (<start>-<end>)`, `<pos>/<total> P<page>/<pages>`) and the voice-aware movement
  labels.

## Assumptions

- The device renders through `screens_render_canvas()` (012); the grid renderer stays host-only.
- "Legible" is judged from the host frames plus the next hardware session.

## References

- Issue: [#32](https://github.com/kadraman/beatbax-fm1/issues/32)
- `docs/hardware/checklist-013.md`, `docs/hardware/checklist-014.md` (the pass that found these)
- `specs/complete/013-song-navigation/spec.md`, `specs/complete/014-page-knob-coverage/spec.md`
