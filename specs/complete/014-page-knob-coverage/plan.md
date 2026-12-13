# Implementation Plan: PAGE knob coverage

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-11 | **Branch**: `feat/014-page-knob-coverage`

## Summary

Declare the two missing `PAGE` jobs in the control table and implement them in `page_enc()`, reusing
the existing cursor helpers so clamping, redraws and `clamp_state()` behave exactly like `CURSOR`.

- `host/composer/composer.c`: two page constants (`INSTR_PER_PAGE 8`, `WAVE_SAMPLES_PER_PAGE 16`);
  `page_enc()` cases for `PG_INSTRUMENT` (jump 8) and `PG_ENV` (jump 16 for a wave voice, else the
  named toast).
- `host/composer/controls.c`: `k_page[PG_INSTRUMENT] = "PAGE OF 8 INSTRUMENTS"`,
  `k_page[PG_ENV] = "PAGE OF 16 SAMPLES"` — the gate then stops answering "unused" there.
- Tests, docs and the generated matrix/screenshots follow.

## Technical context

- **Packages / surfaces**: `host/composer/` (portable core; runs host-side and on the device),
  `host/tests/composer/`, `docs/`, `specs/`
- **Languages**: C99, no libc (`-DBAX_FREESTANDING` on device)
- **Testing**: `make test-composer` (host), `make controls-matrix`, `make canvas-doc`, hardware
  checklist 014
- **Performance / constraints**: no audio-path change; `PAGE` is one call per detent and touches
  only composer state.

## Constitution Check

GATE: must pass before implementation. Re-check after design changes.

- [x] No invented `.bax` syntax or undocumented BeatBax language behavior — UI cursor movement only.
- [x] Song model / expansion / timing impact identified (or N/A) — N/A; golden fingerprints must
      stay identical (`make test-engine` in the gate).
- [x] Chip voices remain isolated — the wave editor only moves the cursor over the existing table.
- [x] Determinism and BeatBax compatibility preserved — no writer change.
- [x] Audio callback rules respected (or N/A) — N/A.
- [x] UI remains graphical multi-screen; no on-panel source editor — unchanged.
- [x] Licensing boundary respected — host-only files plus the already-GPL firmware app.
- [x] Tests planned for new behavior — host tests for both jumps and the non-wave refusal, plus the
      regenerated matrix.

**Exceptions**: none.

## Project structure

| Path | Change |
|---|---|
| `host/composer/composer.c` | `page_enc()` cases + page-size constants |
| `host/composer/controls.c` | `k_page` entries for Instrument and Envelope |
| `host/tests/composer/test_composer.c` | instrument-page jump, wave-page jump, non-wave toast |
| `docs/ui/controls-matrix.md`, `song-*.png` | regenerated |
| `docs/beatbax-fm-guide.md`, `docs/beatbax-fm1-tutorial.md` | PAGE row, wave draw, instrument screen |
| `specs/global/ui.md`, `specs/STATUS.md`, `docs/hardware/checklist-014.md` | contract, index, gate |

## Implementation

`page_enc()` gains:

- `case PG_INSTRUMENT: instrument_select_knob(c, d * INSTR_PER_PAGE); break;` — the existing helper
  clamps, re-runs `clamp_state()` and redraws the body.
- `case PG_ENV:` for a wave voice, `wave_cursor = clampi(wave_cursor + d * WAVE_SAMPLES_PER_PAGE,
  0, 31)` then the same window-follow rule `CURSOR` uses (`wave_scroll = cursor`, i.e. 0 or 16 for
  the two page stops); for other voices `toast(c, "PAGE: WAVE INSTRUMENT ONLY")`.

`k_page` gets the two labels; `ctl_job()` therefore reports a job and `composer_encoder()`'s gate no
longer toasts "unused" on those pages.

## Testing strategy

- Instrument page: a parsed song with 10 instruments; `PAGE` +1 → 8, +1 → 9 (clamped), -1 → 1;
  a 4-instrument song clamps at 0/3 without a toast.
- Wave page: `PAGE` +1 → cursor 16, window 16; +1 at 31 stays 31; -1 → 0.
- Pulse page: `PAGE` toasts `PAGE: WAVE INSTRUMENT ONLY` and the cursor stays put.
- `make test-composer`, `make controls-matrix`, `make canvas-doc`, `make test`.

## Migration and compatibility

No song or blob change; the only user-visible difference is that ALGORITHM now pages these two pages
and no longer answers "unused" on them.

## Open implementation questions

- Whether the instrument header should show a page range (`9-16/23`) — left as the spec's open
  question, not implemented here.
