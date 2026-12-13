# Tasks: PAGE knob coverage

**Input**: [spec.md](spec.md), [plan.md](plan.md) · Issue [#31](https://github.com/kadraman/beatbax-fm1/issues/31)

## Phase 0: Control table

- [x] T001 `host/composer/controls.c`: `k_page[PG_INSTRUMENT] = "PAGE OF 8 INSTRUMENTS"` and
      `k_page[PG_ENV] = "PAGE OF 16 SAMPLES"` so the gate stops reporting them as unused.
- [x] T002 `host/composer/composer.c`: add `INSTR_PER_PAGE` (8) and `WAVE_SAMPLES_PER_PAGE` (16)
      beside `SEQ_TILES_PER_PAGE`.

## Phase 1: User Story 1 — instrument list paging (P1)

- [x] T010 `host/composer/composer.c` `page_enc()`: `PG_INSTRUMENT` → `instrument_select_knob(c,
      d * INSTR_PER_PAGE)` (clamped, redraws the header and parameters).
- [x] T011 `host/tests/composer/test_composer.c`: 10-instrument song — `PAGE` +1 → 8, +1 → 9
      (clamped), -1 → 1; a 4-instrument song clamps at 0/3 with no unused toast.

## Phase 2: User Story 2 — wave editor window (P1)

- [x] T020 `host/composer/composer.c` `page_enc()`: `PG_ENV` wave voice → `wave_cursor` ±16 clamped
      to 0–31, `wave_scroll` follows (0 or 16).
- [x] T021 `host/tests/composer/test_composer.c`: wave page — `PAGE` +1 → cursor 16 / scroll 16,
      +1 at 31 clamped, -1 → 0 / 0.

## Phase 3: User Story 3 — no silent control (P2)

- [x] T030 `host/composer/composer.c` `page_enc()`: non-wave `PG_ENV` → `PAGE: WAVE INSTRUMENT ONLY`.
- [x] T031 `host/tests/composer/test_composer.c`: pulse page keeps cursor and scroll and shows the
      toast.

## Polish

- [x] T900 Regenerate `docs/ui/controls-matrix.md`; update `docs/beatbax-fm-guide.md` (at-a-glance
      PAGE row, Instrument screen, wave draw) and `docs/beatbax-fm1-tutorial.md`; reprint PDFs.
- [x] T901 Update `specs/global/ui.md` (PAGE contract covers samples and instruments) and
      `specs/STATUS.md` (row 014, next number 015).
- [x] T902 Write `docs/hardware/checklist-014.md` (host rows recorded; EMU/HW left unticked).
- [x] T903 Run `make test` — composer suite green, engine golden unchanged.
- [x] T904 When the hardware rows are signed, move this folder to `specs/complete/014-page-knob-coverage/`
      and update `specs/STATUS.md`. (2026-12-13: rows 8–10 signed PASS on the 015 image.)
