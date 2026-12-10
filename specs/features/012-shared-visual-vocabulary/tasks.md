# Tasks: Shared visual composition vocabulary

**Input**: [spec.md](spec.md), [plan.md](plan.md)

- [x] T001 Amend `specs/global/ui.md` and spec 005 D1 to cite the shared vocabulary and the Song → Sequence → Pattern → Instrument → Mix order
- [x] T002 Change `host/composer/nav.c` primary order and update `nav.h` comments
- [x] T003 Rework the Song screen in `host/composer/screens.c` toward the section/form builder within the supported subset
- [x] T004 Update `host/composer/controls.c` so every control has a job or "unused here" on the amended pages
- [x] T005 Regenerate `docs/ui/controls-matrix.md` and `docs/ui/screens.md`
- [x] T006 Add host composer tests for section/form edit ops and builder navigation
- [x] T006a Pattern cell vocabulary as pixels (`canvas.c` chips/primitives + `cv_pattern`): note names, length bars, sustain bars, hit names, fixed FX/INST/VOL badge slots with a black ring for contrast on green, and an on-screen legend; asserted in `host/tests/composer/test_canvas.c`
- [x] T006b Confirm-before-create: `K3` past the last pattern opens a `NEW PATTERN?` dialog (`SELECT` yes / `HOME` no / other controls ignored); only a confirmed answer calls `edit_pattern_new`
- [x] T006c Pattern naming: `edit_pattern_rename` renames the pattern and every reference (sequence items, section role parts, `channel => pat` lists, modifiers preserved) with `EDIT_NAME_SHAPE` / `EDIT_NAME_TAKEN` refusals; `EDIT`+`K3` drives a character-wheel dialog
- [x] T006d Instrument selection + audition: `edit_pattern_set_inst` / `edit_pattern_inst_at` (inline `inst` switch, `EDIT`+`K4`), `edit_auto_form_set_inst` / `edit_auto_form_inst_index` (structured Song `K4` = the role channel's instrument, replacing "UNUSED HERE"), the Pattern header shows channel + instrument (`(OWN)` when the note carries one), and note keys resolve the instrument down a fallback chain so entry is never silent
- [x] T006e Pattern audition: `PLAY` on the Pattern screen compiles and loops one pattern via `host/composer/solo.c` (host-tested through `gb_blob_build`); firmware recompiles on a scope change and repeats the solo blob
- [x] T006f Help card rebuilt one line per control (knobs first, then buttons) plus the page's extra gestures (EDIT combos on Pattern, `PLAY` scope), so the card is legible at 240 × 240
- [x] T006g Title-bar legend in `cv_title()`: the octave shift spells `OCT±n` (the 3x5 `O` and `0` are indistinguishable), the transport is a drawn play triangle / stop square followed by `PLAY` / `STOP`, and the `EDIT` chip returns to the canvas bar so `CW_STATUS` again covers transport + octave + modifier; the grid twin `draw_title()` keeps the same words for `docs/ui/screens.md`, and `host/tests/composer/test_canvas.c` asserts the icon, word, octave field and chip pixels
- [x] T007 Validate in `fm1-emu` and capture 240 × 240 LCD snapshots — 13 frames from the pinned master (`badaa0127`) in [`docs/ui/screenshots/emulator/`](../../../docs/ui/screenshots/README.md): page order + wrap, `HOME`, hold-`HOME` help card, Song builder, `OCT-1` / `OCT+3` clamp / `EDIT` chip, and pattern solo `▶PLAY` → `■STOP`. Recorded in [`docs/hardware/checklist-012.md`](../../../docs/hardware/checklist-012.md); attach the frames to the PR when it is opened
- [x] T008 Hardware checklist before any flashing release: [`docs/hardware/checklist-012.md`](../../../docs/hardware/checklist-012.md) run on a real FM-1, 2026-12-10 — all 21 rows pass (boot, page order + help, title-bar legibility, builder edits, pattern legend, solo loop, redraw cost, unused stubs, rescue path, USB-MIDI/OTA)
