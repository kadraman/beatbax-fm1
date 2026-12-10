# Tasks: Graphical composer

**Input**: [spec.md](spec.md), [plan.md](plan.md)

Tasks marked **(hw)** need the physical FM-1 and stay unticked until verified on hardware.

> **Superseded in part by feature 012** (shared visual vocabulary). The primary page order is now
> Song → Sequence → Pattern → Instrument → Mix, the Song screen is the section/form builder, and the
> Chain screen is named Sequence. T010 / T022 / T030 below record the wording as 005 shipped; the live
> UI contract is [`specs/global/ui.md`](../../global/ui.md) with
> [`specs/features/012-shared-visual-vocabulary/`](../../features/012-shared-visual-vocabulary/), and the
> current hardware checklist is [`docs/hardware/checklist-012.md`](../../../docs/hardware/checklist-012.md).

## Phase 0: Foundation (blocks stories)

- [x] T001 Confirm dependencies: features 002–004 are complete; feature 009 (on-device song engine) is `in-progress` or later
- [x] T002 Create `docs/ui/controls-matrix.md` listing every control × screen (fill jobs during implementation)
- [x] T003 Portable nav core `host/composer/nav.{h,c}` (screen stack, SEQ / HOME / hold-HOME) with host tests
- [x] T004 UI foundation `firmware/app/ui/gfx.{h,c}`: bitmap text, rect/line, dirty-rect list, widget helpers. Replaces the 2×2-rect glyphs in `player.c`. Must compile with the pi32 toolchain; no draw in the audio callback. Done: text and cells are portable (`host/composer/grid.c`, `glyphs.c`, host-tested); `firmware/app/ui/gfx.c` links in `make build-composer`; not yet run on a panel (T033)
- [x] T005 `make test-composer` target and `host/tests/composer/` harness

**Checkpoint**: navigation shell shows placeholder screens (host-tested; panel check in T033).

## Phase 1: User Story 1 — Navigate (P1)

- [x] T010 [US1] SEQ cycling Song → Pattern → Chain → Instrument → Mix → Song (spec D1)
- [x] T011 [US1] HOME back navigation; from a top-level screen returns to Song
- [x] T012 [US1] Hold-HOME help card per screen (implemented in `host/composer/screens.c`, cards generated from the controls table)

**Checkpoint**: navigation and help work without editing.

## Phase 2: User Story 2 — Edit structure (P1)

- [x] T019 [US2] `host/composer/edit.{h,c}` model edit ops with canonical round-trip tests (write → parse → write is idempotent)
- [x] T020 [US2] Song screen: tempo, chip label, four lanes, playhead
- [x] T021 [US2] Pattern screen: step cells, note entry from keys, channel select, step/page math
- [x] T022 [US2] Chain screen: sequence tiles editing channel sequences
- [x] T023 [US2] Instrument screen: duty, envelope graph, wave draw, noise
- [x] T024 [US2] Mix screen: transient mute/solo; levels edit instrument volume only: `vol=` / wave volume (spec D5; `:vol(n)` is not accepted by the oracle)
- [x] T025 [US2] PLAY auditions the live model via the 009 compile entry and the device player (`firmware/app/composer_app.c`; built, not yet run on the device: T033)

**Checkpoint**: in-RAM loop authorable and audible (hardware verification in T033).

## Phase 3: User Story 3 — Control coverage (P1)

- [x] T030 [US3] Bind K1–K4 with on-screen labels on every page; encoders 4–6 per spec D3
- [x] T031 [US3] Map PRESETS, SELECT, ALGORITHM, ENV, LFO, FX, ARP, SCL, GLO per spec D4 (or unused response)
- [x] T032 [US3] Wire OCT±, EDIT, MASTER, note audition; SAVE/REC are labeled on-screen stubs until 006/007
- [x] T034 [US3] (hw) Identify the 14 button ids and confirm K1–K4 = encoder ids 0–3; fill `controls.c`; fix any spec labels that do not exist on the device (spec D2)
- [x] T033 [US3] (hw) Complete and verify `docs/ui/controls-matrix.md` on hardware (`docs/hardware/checklist-005.md`)

## Polish

- [x] T900 Update README with composer screen list
- [x] T901 Move this folder to `specs/complete/005-graphical-composer/` and update `specs/STATUS.md` when shipped (requires T033 and T034)
