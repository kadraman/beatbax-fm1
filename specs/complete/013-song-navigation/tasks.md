# Tasks: Song screen navigation

**Input**: [spec.md](spec.md), [plan.md](plan.md) · Issue [#30](https://github.com/kadraman/beatbax-fm1/issues/30)

**Format**: `- [ ] Tnnn [P?] [USn?] Description` with **exact repo paths**.

## Phase 0: Foundation (blocks stories)

- [x] T001 Add `ctl_ctx_t { int voice; int structured; }` and the new `ctl_knob_label()`,
      `ctl_job()`, `ctl_unused_text()` signatures to `host/composer/controls.h` (`NULL` ctx =
      pulse 1 + classic).
- [x] T002 In `host/composer/controls.c`, resolve `ctx` once per call and give `PG_SONG` two K1–K4
      tables: classic `TEMPO / STEPS/BAR / CHANNEL / INSTRUMENT`, structured
      `PATTERN / INSTRUMENT / TEMPO / STEPS/BAR`.
- [x] T003 In `host/composer/controls.c`, make the Song `CURSOR` (`SECTION` / `CHANNEL`), `PAGE`
      (`ROLE` / unused), `SELECT` (`OPEN PATTERN` / `MAKE SECTIONAL`) and `EDIT`
      (`PATTERN / APPEND (+K1)` / unused) jobs shape-aware.
- [x] T004 Update every existing `ctl_*` call site for the new signatures: `host/composer/composer.c`,
      `host/composer/screens.c`, `host/tests/composer/test_composer.c`,
      `host/tests/composer/test_canvas.c`.

**Checkpoint**: `make test-composer` builds and passes with behaviour unchanged (classic ctx).

## Phase 1: User Story 1 — the movement knobs move the grid (P1)

- [x] T010 `host/composer/composer.c` `song_knob()`: structured K1 = tile cursor (plain turn) and
      `EDIT`+K1 = change/append the tile's pattern; K2 = role instrument; K3 = tempo; K4 =
      steps/bar. Classic branch untouched.
- [x] T011 `host/composer/composer.c` `cursor_enc()`: `PG_SONG` structured moves `sec_cursor` over
      the sections and the trailing `+` stop (clearing `sec_pat`, creating nothing); classic stays
      `select_channel`.
- [x] T012 `host/composer/composer.c` `page_enc()`: `PG_SONG` moves `role_cursor` (clearing
      `sec_pat`).
- [x] T013 `host/composer/composer.c`: build the ctx in `composer_encoder()` and
      `composer_button()` and pass it to the `ctl_job()` gate so `PAGE` is not "unused" on a
      structured Song.
- [x] T014 `host/tests/composer/test_composer.c`: new structured-Song nav test — `PAGE` walks
      MEL→HARM→BASS→PERC and clamps; `CURSOR` walks sections and stops on the `+`; K1 moves only the
      tile cursor; `EDIT`+K1 changes/appends; K2/K3/K4 edit instrument/tempo/steps; no control toasts
      `UNUSED HERE`.
- [x] T015 `host/tests/composer/test_composer.c`: re-point the existing structured builder turns
      (`ENC_K1`→`ENC_CURSOR`, `ENC_K2`→`ENC_PAGE`, `ENC_K3`→`ENC_K1`, `ENC_K4`→`ENC_K2`) and keep
      their assertions.

- [x] T016 `host/composer/composer.c` `song_section_move()`: clamp `sec_cursor` to
      `[0, section_count]` so the drawn `+` tile is a cursor stop and turning never creates a
      section; `clamp_state()` accepts `sec_cursor == section_count`.
- [x] T017 `host/composer/composer.c` `select_button()`: on the `+` stop (or with no form sections)
      append via `edit_section_new` + `edit_form_insert` and select the new section, re-reading
      `section_count` after each edit; guard the open-pattern path with `< section_count`. K1 on the
      `+` stop answers `SELECT: ADD SECTION`.
- [x] T018 `host/composer/screens.c`: outline the `+` tile when `sec_cursor == section_count` (canvas)
      and show the grid body's `+ ADD SECTION: PRESS SEL` line; `cv_song_knob_value()` shows `NEW`
      there; guard every `section_names[]` lookup.
- [x] T019 `host/tests/composer/test_composer.c`: turning onto `+` and past it leaves the form
      unchanged; `SEL` adds exactly one section and selects it; the Song page stays open.

**Checkpoint**: on a structured song the panel's two movement encoders work and nothing is dead.

## Phase 2: User Story 2 — classic songs unchanged (P1)

- [x] T020 `host/tests/composer/test_composer.c`: assert the classic Song map and labels are
      unchanged (K1 tempo, K2 steps/bar, K3 channel, K4 instrument, `CURSOR` channel, `PAGE`
      unused) and that `SELECT` reads `MAKE SECTIONAL`.
- [x] T021 `host/tests/composer/test_composer.c`: assert the classic → structured conversion
      (`SEL`) switches the label table with no reload.

## Phase 3: User Story 3 — one source of truth for labels (P2)

- [x] T030 `host/composer/screens.c` `cv_knobs()`: delete the `sl[4]` table, use
      `ctl_knob_label()` with the ctx; `cv_song_knob_value()` reports PATTERN tile, role
      instrument, tempo and steps/bar for K1–K4.
- [x] T031 `host/composer/screens.c`: pass the ctx to `ctl_job()`/`ctl_knob_label()` in the help
      card and the legacy grid renderer.
- [x] T032 `host/tests/composer/test_composer.c` + `host/tests/composer/test_canvas.c`: assert the
      drawn strip, the help card and `ctl_knob_label()`/`ctl_job()` agree for both shapes.
- [x] T033 `host/tests/composer/test_composer.c` `print_matrix()`: emit the Song page for both
      shapes; regenerate `docs/ui/controls-matrix.md` and `docs/ui/screens.md` with
      `make controls-matrix`.

## Polish

- [x] T900 Update user-facing docs: `docs/beatbax-fm-guide.md` (panel table + Song section),
      `docs/beatbax-fm1-tutorial.md`; regenerate `docs/*.pdf` with `make docs-pdf`.
- [x] T901 Update `specs/global/ui.md` with the `CURSOR`/`PAGE` movement rule.
- [x] T902 Update `specs/STATUS.md` (row 013, next number 014).
- [x] T903 Write `docs/hardware/checklist-013.md` (host + EMU rows recorded; HW rows left unticked).
- [x] T904 Run `make test` (host suite) and `make test-engine` — golden fingerprints unchanged.
- [x] T905 When the hardware rows are signed, move this folder to `specs/complete/013-song-navigation/`
      and update `specs/STATUS.md`. (2026-12-13: row 14 signed PASS on the 015 image.)
