---
title: "Song screen navigation: CURSOR/PAGE move the grid, K1-K4 edit values"
id: 13
slug: "song-navigation"
status: in-progress
authors: ["kadraman"]
created: 2026-12-11
updated: 2026-12-11
issue: "https://github.com/kadraman/beatbax-fm1/issues/30"
area: ui
---

# Feature Specification: Song screen navigation

## Summary

On the Song screen's section/form builder, the 2-D grid (sections × roles) is currently moved by
**K1** (section) and **K2** (role), while the two encoders the panel prints for movement — the
**SELECT** knob (`CURSOR`) and the **ALGORITHM** knob (`PAGE`) — either duplicate K1 or do nothing.
This feature moves grid navigation onto `CURSOR` (horizontal) and `PAGE` (vertical) and gives all
four K-knobs value work: pattern tile, role instrument, tempo, steps/bar. The drawn trailing `+`
tile becomes a **real cursor stop confirmed with `SELECT`**, so turning a knob never creates a
section by overscroll. It also makes the control labels **shape-aware**, so the drawn K1–K4 strip,
the hold-`HOME` help card and the generated `docs/ui/controls-matrix.md` can no longer disagree.

## Problem

Feature 012 turned Song into the section/form builder and kept the four builder fields on the
K1–K4 strip (`SECTION`, `ROLE`, `PATTERN`, `INSTRUMENT`). That reads well, but it spends both
dedicated movement encoders on navigation-adjacent work and leaves dead controls:

| Evidence | Where |
|---|---|
| `PAGE` has no Song job: turning ALGORITHM only toasts `PAGE: UNUSED HERE` | `host/composer/controls.c` (`k_page[PG_SONG] = NULL`) |
| `CURSOR` duplicates K1 on a structured song: both move `sec_cursor` | `host/composer/composer.c` (`cursor_enc`, `song_knob`) |
| The help card and controls matrix advertise the *classic* map (`TEMPO / STEPS/BAR / CHANNEL / INSTRUMENT`, CURSOR = CHANNEL) while the canvas draws `SECTION / ROLE / PATTERN / INSTRUMENT` | `controls.c` (`k_knobs[PG_SONG]`) vs `screens.c` (`cv_knobs` `sl[]`) |
| Root cause: the label/job API has no song-shape input | `ctl_knob_label(page, k, voice)` / `ctl_job(page, control)` |

The last row is why the first three drifted: the UI has two Song shapes but the control tables can
only describe one.


## User scenarios

### User Story 1 — Move the grid with the movement knobs (Priority: P1)

**Why this priority**: it is what the panel prints on the hardware (`SELECT = CURSOR (move)`,
`ALGORITHM = PAGE`) and it removes the dead control.

**Independent test**: with a structured song on Song, turning ALGORITHM moves the role lane,
turning SELECT moves the section, and neither produces an "unused" toast; turning K1–K4 does not
move the grid.

**Acceptance scenarios**:

1. **Given** a structured song on Song, **When** `PAGE` turns +1, **Then** `role_cursor` advances
   one lane (clamped to `PERC`) and the lane highlight follows.
2. **Given** a structured song on Song, **When** `CURSOR` turns past the last section, **Then** it
   lands on the trailing `+` tile and **nothing is created**; turning further is a no-op, and
   pressing `SEL` there appends a new empty section and selects it.
3. **Given** a structured song with the cursor on a role lane, **When** K1 turns, **Then** only the
   tile cursor moves (never the pattern contents); **When** `EDIT`+K1 turns, **Then** the selected
   tile's pattern changes, or a tile is appended when the `+` slot is selected.
4. **Given** a structured song, **When** K2/K3/K4 turn, **Then** they edit the role's instrument,
   the tempo and the active form respectively, and never move the grid.

### User Story 2 — Classic songs keep working (Priority: P1)

**Why this priority**: classic songs are still what `NEW SONG` creates, and the 005 map is shipped
and documented.

**Independent test**: on a classic song the Song screen keeps K1 tempo, K2 steps/bar, K3 channel,
K4 instrument, `CURSOR` = channel, and `PAGE` still answers `PAGE: UNUSED HERE`.

**Acceptance scenarios**:

1. **Given** a classic song on Song, **When** K1/K2/K3/K4 turn, **Then** tempo, steps/bar, channel
   and channel instrument change exactly as in feature 005.
2. **Given** a classic song, **When** the same screen becomes structured via `SEL`, **Then** the
   K1–K4 strip, the help card and the knob behaviour switch to the structured map with no reload.

### User Story 3 — One source of truth for labels (Priority: P2)

**Why this priority**: the mismatch is a shipped defect (the help card contradicts the screen) and
it recurs for every future shape-dependent page unless the API carries the context.

**Independent test**: `make test-composer` fails if the canvas strip, the help card and
`ctl_knob_label()`/`ctl_job()` disagree on any page, for either song shape.

**Acceptance scenarios**:

1. **Given** a structured song, **When** the canvas draws the K1–K4 strip, **Then** its labels come
   from `ctl_knob_label()` (no page-local label table).
2. **Given** either shape, **When** `make controls-matrix` runs, **Then** the Song page is emitted
   for both shapes and matches the screen and the help card.
3. **Given** either shape, **When** the help card is opened, **Then** `SELECT` reads `OPEN PATTERN`
   (structured) or `MAKE SECTIONAL` (classic), and `EDIT` reads `PATTERN / APPEND (+K1)`
   (structured) or the explicit unused response (classic).

### Edge cases

- Form with no sections, or a section with no tiles for the selected role: `CURSOR`/`PAGE`/K1 give
  the existing named toasts, never a silent turn. With no sections the `+` stop is where `SEL`
  creates the first one; K1 there answers `SELECT: ADD SECTION`.
- A structured song without `channel auto`: K2 answers `K2: UNUSED HERE` (as K4 does today).
- `EDIT` held while a movement knob turns: movement stays movement (no edit), matching 012's
  "navigation never edits" rule.
- Classic → structured conversion mid-session (the 012 `SEL` action): labels and jobs follow the
  new shape immediately.

## Requirements

### Functional requirements

- **FR-001**: On the Song page for a structured song, the `CURSOR` encoder MUST move the form's
  section cursor (horizontal) and the `PAGE` encoder MUST move the role cursor (vertical).
- **FR-002**: K1 MUST be tile navigation within the selected role lane (a plain turn moves the
  cursor over the lane's tiles and the trailing `+` slot); `EDIT`+K1 MUST change the selected
  tile's pattern, or append a tile at the `+` slot. Navigation never edits; editing never navigates.
- **FR-003**: K2 MUST set the role's channel instrument, K3 MUST set the tempo and K4 MUST select
  the active **form** (clamped; `UNUSED` when the song has a single form). Steps/bar stays on the
  `GLO` settings page — it is not a Song-screen knob (amended during the 015 hardware pass).
- **FR-002a**: The section strip's trailing `+` tile MUST be a cursor stop (`sec_cursor` may equal
  `section_count`). Turning onto it MUST NOT create anything; the `SEL` button there MUST append a
  new empty section to the form and select it, and every lookup of `section_names[]` MUST guard the
  `+` stop (`< section_count`) so no out-of-range name is read.
- **FR-004**: For a classic song the Song page MUST keep the feature-005 map and labels unchanged.
- **FR-005**: Control labels and jobs MUST be resolved from a context that carries the song shape,
  so the canvas strip, the help card and `docs/ui/controls-matrix.md` are generated from one table
  and agree for both shapes.
- **FR-006**: Every control on every page MUST still resolve to a job or an explicit unused
  response and MUST never be silent. `PAGE` MUST NOT be unused on a structured Song page.
- **FR-007**: No `.bax`, song-model or audio change: canonical text and the compiled blob MUST stay
  byte-identical (`host/tests/engine/golden.txt` unchanged).

### Non-goals

- No 2-D cursor for classic songs (there is no grid; `PAGE` stays unused there).
- No change to the Sequence, Pattern, Instrument, Mix, Envelope, Vibrato, Effects, Arpeggio or
  Settings jobs, beyond sharing the shape-aware label plumbing. (Feature 015 later gave Sequence
  `PAGE` = channel lane and retired its K4; that is specified there.)
- No new `.bax` syntax, model fields, or section/role semantics.
- Envelope-wave paging by 16 and instrument-list paging are not part of this feature.

## Success criteria

- **SC-001**: On a structured song `PAGE` and `CURSOR` both have jobs and neither toasts
  `UNUSED HERE`; `make test-composer` asserts it.
- **SC-002**: `make test-composer` passes — navigation, edit, canvas frames and the "every control
  has a job" table, for both song shapes.
- **SC-003**: `docs/ui/controls-matrix.md` documents the Song page for both shapes and matches the
  drawn screen and the help card.
- **SC-004**: `make test-engine` golden fingerprints are unchanged.
- **SC-005**: A hardware pass is recorded in `docs/hardware/checklist-013.md`.
- **SC-006**: Turning `CURSOR` past the last section never changes the song; `SEL` on the `+` tile
  adds exactly one section and selects it (asserted on the host for a two-section form).

## Assumptions

- The FM-1's physical SELECT knob is encoder id 0 (`ENC_CURSOR`) and ALGORITHM is id 1 (`ENC_PAGE`),
  as resolved by feature 005 T034 and stated in `specs/global/hardware.md`.
- Section creation is the drawn `+` tile confirmed with `SELECT` (FR-002a); the cursor can rest on it
  and turning past it does nothing. This replaces the 012 gesture where turning past the last
  section appended one immediately.

## Open questions

_None: the PAGE-coverage question moved to feature 014 (issue #31), which is implemented._

## References

- Issue: [#30](https://github.com/kadraman/beatbax-fm1/issues/30)
- `specs/features/014-page-knob-coverage/spec.md` (PAGE also pages the wave window and instruments)
- `specs/complete/005-graphical-composer/spec.md` D2/D3 (panel map, encoder remap)
- `specs/complete/012-shared-visual-vocabulary/spec.md` (Song = section/form builder)
- `specs/global/ui.md`, `specs/global/hardware.md` (control contracts)
- `docs/beatbax-fm-guide.md` (Song screen; "Buttons and knobs at a glance")

