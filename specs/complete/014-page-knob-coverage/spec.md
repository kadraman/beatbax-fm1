---
title: "PAGE knob coverage: wave editor window and instrument list"
id: 14
slug: "page-knob-coverage"
status: complete
authors: ["kadraman"]
created: 2026-12-11
updated: 2026-12-13
issue: "https://github.com/kadraman/beatbax-fm1/issues/31"
area: ui
---

# Feature Specification: PAGE knob coverage

## Summary

`PAGE` (the **ALGORITHM** knob) is the "page a list longer than the screen" encoder: 16 steps on
Pattern/FX, 8 tiles on Sequence, and (since 013) the role lane on the Song builder. Two pages whose
data is longer than the screen still have no `PAGE` job:

1. the **wave editor** (`ENV` on a wave instrument) draws 32 samples in a 16-sample window and only
   moves one sample per cursor click;
2. the **instrument list** (`INSTRUMENT`) shows one instrument at a time and steps one per click.

This feature gives both a `PAGE` job: jump the wave cursor by a window (16 samples) and the
instrument cursor by 8, both clamped, with the on-screen labels coming from the one control table.

## Problem

| Page | What is drawn | Movement today | Gap |
|---|---|---|---|
| Envelope (wave) | `WAVE 32 (n-n+15)` — `screens.c` `draw_wave_graph()` window | `CURSOR` ±1 sample with auto-scroll | 31 clicks to reach sample 31 |
| Instrument | `n/total name` header (`draw_instrument()`) | K3 / `CURSOR` ±1 instrument | one click per instrument, however many the song has |

`k_page[PG_ENV]` and `k_page[PG_INSTRUMENT]` are `NULL` in `host/composer/controls.c`, so the gate in
`composer_encoder()` toasts `PAGE: UNUSED HERE` on both pages. After feature 013 removed the last
dead `PAGE` job on the Song screen, these are the remaining two.

## User scenarios

### User Story 1 — Page through the instrument list (Priority: P1)

**Why this priority**: a song can hold many instruments; the header already shows the position, so
the list is evidently meant to be navigable.

**Independent test**: with a 10-instrument song on the Instrument page, `PAGE` +1 selects index 8,
`PAGE` +1 again clamps at 9, `PAGE` -1 returns to 1.

**Acceptance scenarios**:

1. **Given** a song with more instruments than one page, **When** `PAGE` turns, **Then** the selected
   instrument moves by 8, clamped to the first/last instrument, and the header/parameters follow.
2. **Given** a song with 4 instruments, **When** `PAGE` turns, **Then** the selection clamps (0 or 3)
   and no "unused" toast appears — the control has a job even when it cannot move.

### User Story 2 — Page the wave editor by a window (Priority: P1)

**Why this priority**: the wave editor is the only page where the cursor is a position in a fixed
32-entry table drawn 16 at a time; `PAGE` should move between the two windows.

**Independent test**: on a wave instrument's `ENV` page, `PAGE` +1 puts the cursor on sample 16 with
the window scrolled to 16–31; `PAGE` -1 returns cursor and window to 0.

**Acceptance scenarios**:

1. **Given** the wave editor, **When** `PAGE` turns +1, **Then** `wave_cursor` becomes 16 and
   `wave_scroll` 16 (the drawn window shows samples 16–31).
2. **Given** the wave editor, **When** `PAGE` turns -1 from sample 16, **Then** cursor and window
   return to 0.
3. **Given** the wave editor with the cursor at 31, **When** `PAGE` turns +1, **Then** nothing moves
   (clamped) and the window stays on 16–31.

### User Story 3 — No silent controls (Priority: P2)

**Why this priority**: `specs/global/ui.md` forbids a silent control.

**Independent test**: on a pulse or noise instrument's `ENV` page, `PAGE` toasts
`PAGE: WAVE INSTRUMENT ONLY` and changes nothing.

**Acceptance scenarios**:

1. **Given** a pulse/noise envelope page, **When** `PAGE` turns, **Then** the toast names the reason
   and no state changes.

### Edge cases

- Song with zero instruments: the Instrument page already shows `NO INSTRUMENT`; `PAGE` must not
  crash and must not change the selection.
- Wave instrument whose window is already at 16 while the cursor is below 16 (after `CURSOR` moved
  back): `PAGE` uses the cursor, not the window, as its anchor, so it always lands on 0 or 16.
- `SEL`/K1 behaviour on both pages is unchanged.


## Requirements

> **Amended by feature 015** (panel fixes). 015 FR-012 retired the hidden 16-sample window:
> the wave editor draws the **whole** wave (16 or 32 samples) and `PAGE` walks the cursor by 16
> (`wave_scroll` stays 0), so FR-002's "drawn window" wording and the rows that quote it are
> read as "current 16-sample block". 015 FR-015 makes the movement labels voice-aware and
> prints both voice maps in `docs/ui/controls-matrix.md`. **015 revision (2026-12-12):** the
> Instrument page is the same inspector for every voice — `CURSOR`/`PAGE` always move the
> instrument list; the wave sample walk is on `ENV` only. The list-paging requirements
> (FR-001 / FR-004) are unchanged.

### Functional requirements

- **FR-001**: On `PG_INSTRUMENT`, `PAGE` MUST move the instrument cursor by 8, clamped to
  `[0, instrument_count - 1]`, reusing `instrument_select_knob()` semantics (clamp + redraw).
  On a **wave** instrument the page is a wave editor instead (015 FR-007): `PAGE` walks the
  samples by 16 and `K3` selects the instrument.
- **FR-002**: On `PG_ENV` with a wave voice, `PAGE` MUST move `wave_cursor` by 16 samples, clamped to
  `[0, 31]`, and set `wave_scroll` so the cursor's 16-sample window is drawn. *(As amended by 015
  FR-012: the whole wave is drawn and `wave_scroll` stays 0; the header names the current block.)*
- **FR-003**: On `PG_ENV` with a non-wave voice, `PAGE` MUST show an on-screen reason
  (`PAGE: WAVE INSTRUMENT ONLY`) and change nothing.
- **FR-004**: Both jobs MUST be declared in `host/composer/controls.c` (`k_page`) so the K1–K4 strip,
  the help card and `docs/ui/controls-matrix.md` stay generated from one table.
- **FR-005**: No `.bax`, model, renderer or audio change: the wave editor still writes the same
  32-sample array and the golden fingerprints stay identical.

### Non-goals

- No change to the Song/Sequence/Pattern/Mix maps (feature 013 owns those).
- No new list view, no acceleration of `CURSOR`, no new gesture.
- No change to `SEL`, K1–K4 or the note keys on either page.

## Success criteria

- **SC-001**: `PAGE` moves the instrument selection by 8 with clamping (asserted on the host with a
  10-instrument song).
- **SC-002**: `PAGE` moves the wave cursor between the 0–15 and 16–31 windows (asserted on the host).
- **SC-003**: A pulse/noise envelope page answers `PAGE: WAVE INSTRUMENT ONLY`.
- **SC-004**: `make test-composer` passes; `docs/ui/controls-matrix.md` regenerates with
  `PAGE OF 8 INSTRUMENTS` and `PAGE OF 16 SAMPLES`; `make test-engine` golden unchanged.
- **SC-005**: Hardware rows recorded in `docs/hardware/checklist-014.md`.

## Assumptions

- 8 instruments per "page" matches the Sequence page size (`SEQ_TILES_PER_PAGE = 8`); the instrument
  screen has no visible page boundary, so the constant only governs how far one click jumps.
- 16 samples per page is exactly the drawn window (`WAVE 32 (n-n+15)`), so `PAGE` and the window
  coincide.

## Open questions

- Should the Instrument page draw a page boundary (e.g. `1-8 / 23`) now that `PAGE` jumps 8?

## References

- Issue: [#31](https://github.com/kadraman/beatbax-fm1/issues/31)
- `specs/complete/013-song-navigation/spec.md` (the open question this answers)
- `specs/global/ui.md` (CURSOR/PAGE movement rule; no silent controls)
- `docs/beatbax-fm-guide.md` (Detail pages; Instrument screen)

