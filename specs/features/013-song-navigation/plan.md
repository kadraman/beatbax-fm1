# Implementation Plan: Song screen navigation

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-11 | **Branch**: `feat/013-song-navigation`

## Summary

Carry the song shape into the control tables, then let the movement encoders move.

1. Add `ctl_ctx_t { voice, structured }` to `host/composer/controls.{h,c}` and thread it through
   `ctl_knob_label()`, `ctl_job()` and `ctl_unused_text()`. `NULL` keeps today's default
   (pulse 1, classic) so unrelated call sites stay boring.
2. Structured Song page: `CURSOR` = section (X) including the drawn `+` stop, `PAGE` = role (Y),
   K1 = tile/pattern, K2 = role instrument, K3 = tempo, K4 = steps/bar. `SELECT` on the `+` stop
   adds a section; on a real section it opens the tile's pattern. Classic Song page: unchanged.
3. Delete the page-local K1–K4 label array in `screens.c`; the canvas strip reads
   `ctl_knob_label()` with the composer's context, so screen, help card and generated matrix share
   one table.

## Technical context

- **Packages / surfaces**: `host/composer/` (portable core, compiled into the firmware),
  `firmware/app/ui/` (canvas renderer), `host/tests/composer/`, `docs/`, `specs/`
- **Languages**: C99; fixed-point; no libc in the core (`-DBAX_FREESTANDING` on device)
- **Testing**: host unit tests (`make test-composer`), canvas frame tests (`test_canvas`),
  generated docs (`make controls-matrix`, `make canvas-doc`), hardware checklist 013
- **Client profile**: both (the same core runs in host tests and on the device)
- **Performance / constraints**: no audio-path change; labels are table lookups evaluated on
  redraw only. `ctl_ctx_t` is two ints passed by pointer — no allocation, no new libc use.

## Constitution Check

GATE: must pass before implementation. Re-check after design changes.

- [x] No invented `.bax` syntax or undocumented BeatBax language behavior — panel mapping only; no
      model, parser or writer change (FR-007).
- [x] Song model / expansion / timing impact identified (or N/A) — N/A; golden fingerprints must be
      unchanged and `make test-engine` is part of the gate.
- [x] Chip voices remain isolated; song model does not gain chip-specific semantics — untouched.
- [x] Determinism and BeatBax compatibility preserved (or migration documented) — canonical output
      unchanged; `tools/test-composer.py` oracle still runs over the edit operations.
- [x] Audio callback rules respected (or N/A for host-only) — N/A; no callback or SRAM change.
- [x] UI remains graphical multi-screen; no on-panel source editor (or N/A) — this is a graphical
      screen's control map; no text editing added.
- [x] Licensing boundary respected (host Apache; Felucca only in firmware) — host-only files plus
      the already-GPL firmware app; no new dependency.
- [x] Tests planned for new behavior — nav tests for both shapes, label/job table checks, canvas
      assertions, regenerated docs.

**Exceptions**: none.

## Project structure

| Path | Change |
|---|---|
| `host/composer/controls.h` | add `ctl_ctx_t`; new signatures for label/job/unused-text |
| `host/composer/controls.c` | shape-aware Song tables; `PAGE`/`CURSOR`/`SELECT`/`EDIT` jobs |
| `host/composer/composer.c` | `song_knob`, `cursor_enc`, `page_enc`; ctx at the `ctl_*` gates |
| `host/composer/screens.c` | strip labels from `ctl_knob_label`; structured knob values; help card |
| `host/tests/composer/test_composer.c` | nav + label tests for both shapes; matrix prints both |
| `host/tests/composer/test_canvas.c` | structured Song strip assertions |
| `docs/ui/controls-matrix.md`, `docs/ui/screens.md` | regenerated (`make controls-matrix`) |
| `docs/beatbax-fm-guide.md`, `docs/beatbax-fm1-tutorial.md` | Song screen + panel tables |
| `specs/global/ui.md` | control contract gains the `CURSOR`/`PAGE` rule |
| `docs/hardware/checklist-013.md`, `specs/STATUS.md` | release gate and index |

## Implementation

### Foundation — control context

`controls.h` gains:

```c
typedef struct {
    int voice;      /* bax_voice_t of the focused instrument */
    int structured; /* non-zero when the Song page draws the section/form builder */
} ctl_ctx_t;

const char *ctl_knob_label(page_t page, int k, const ctl_ctx_t *ctx);
ctl_job_t ctl_job(page_t page, ctl_control_t control, const ctl_ctx_t *ctx);
void ctl_unused_text(page_t page, ctl_control_t control, const ctl_ctx_t *ctx,
                     char *buf, int cap);
```

`ctx == NULL` means `{ BAX_VOICE_PULSE1, 0 }`. `PG_SONG` gets two K1–K4 tables
(structured / classic); every other page keeps its current table, and the voice-dependent patches
stay in `ctl_knob_label`.

### Composer dispatch

- `song_knob()` structured branch: K1 = tile cursor (+`EDIT` to edit/append), K2 = role instrument,
  K3 = `edit_adjust_bpm(d * step_mult)`, K4 = `edit_adjust_steps_per_bar(d)`. The classic branch is
  untouched.
- `cursor_enc()` `PG_SONG` structured: section ±1 clamped to `[0, section_count]`, where
  `section_count` is the drawn `+` stop; turning never edits.
- `select_button()` `PG_SONG` structured: on the `+` stop (or with no sections) `edit_section_new`
  + `edit_form_insert` append and select a section — re-reading `section_count` after each edit
  because the form array can be reallocated; otherwise the existing open-pattern path, now guarded
  by `< section_count`.
- `clamp_state()` allows `sec_cursor == section_count` (the `+` stop) and K1 on that stop answers
  `SELECT: ADD SECTION`; `cur_section_index()`, `cv_cur_section()`, the grid body, the canvas body
  and `cv_song_knob_value()` all guard `section_names[]` with `< section_count` (the last shows
  `NEW` on the `+` stop).
- `page_enc()` `PG_SONG`: role ±1, clearing `sec_pat` (moved from K2).
- `composer_encoder()` and `composer_button()` build the ctx once per event and pass it to the
  `ctl_job()` gate, so a structured Song's `PAGE`/`EDIT` are not treated as unused.

### UI / screens

`cv_knobs()` drops the `sl[4]` table and calls `ctl_knob_label()` with the ctx;
`cv_song_knob_value()` reports the PATTERN tile name, role instrument, tempo and steps/bar for
K1–K4; the help card passes the ctx to `ctl_job()`.

### Documentation updates

`docs/ui/controls-matrix.md` and `docs/ui/screens.md` are regenerated (never hand-edited).
`docs/beatbax-fm-guide.md` (Song section, panel table) and the tutorial get the new map;
`specs/global/ui.md` states that `CURSOR`/`PAGE` are the movement encoders and that `PAGE` is unused
only where there is nothing to page.

## Testing strategy

### Unit tests (`make test-composer`)

- Structured Song: `PAGE` moves `role_cursor`; `CURSOR` moves `sec_cursor`, stops on the trailing
  `+` without creating (`SEL` there adds and selects the section); K1 moves the tile cursor without
  editing; `EDIT`+K1 edits/appends; K2/K3/K4 edit instrument/tempo/steps; no control toasts
  `UNUSED HERE`.
- Classic Song: the 005 assertions are unchanged (K1 tempo, K2 steps, K4 instrument, `PAGE` unused).
- Label table: `ctl_knob_label()`/`ctl_job()` against the rendered strip and help card, both shapes.

### Canvas

`test_canvas` asserts the structured Song strip reads `PATTERN / INSTRUMENT / TEMPO / STEPS/BAR`
and the classic strip keeps `TEMPO / STEPS/BAR / CHANNEL / INSTRUMENT`.

### Integration / golden

`make test-engine` must stay byte-identical; `tools/test-composer.py` (BeatBax oracle) unchanged.

### Hardware / QA

`docs/hardware/checklist-013.md`: EMU rows (both knobs move, no dead toast, strip labels) and HW
rows for the panel feel, recorded after the host gate is green.

## Migration and compatibility

No song, `.bax` or blob format change. The only user-visible difference is the Song screen's control
map on structured songs; classic songs and every other page behave exactly as before.

## Open implementation questions

- Whether the two Song tables live as separate arrays or one array indexed by `ctx->structured` —
  either way `controls.c` keeps a single table per page shape.

