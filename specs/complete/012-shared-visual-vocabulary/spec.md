---
title: "Shared visual composition vocabulary"
id: 12
slug: "shared-visual-vocabulary"
status: complete
authors: ["kadraman"]
created: "2026-12-07"
updated: "2026-12-10"
issue: "https://github.com/kadraman/beatbax-fm1/issues/26"
area: ui
related:
  - "specs/complete/005-graphical-composer/spec.md"
  - "specs/global/ui.md"
---

# Feature Specification: Shared visual composition vocabulary

> **Partly superseded by feature 013** ([song-navigation](../../features/013-song-navigation/spec.md),
> issue [#30](https://github.com/kadraman/beatbax-fm1/issues/30)): the Song builder's control map
> below (K1–K4 = SECTION / ROLE / PATTERN / INSTRUMENT with `EDIT`+K3 editing a tile) is replaced by
> **CURSOR = section, PAGE = role, K1 = pattern tile (`EDIT`+K1 edits/appends), K2 = role
> instrument, K3 = tempo, K4 = steps/bar**. The classic Song map, the page order and the vocabulary
> itself are unchanged.

## Summary

Align the FM-1 composer with BeatBax Desktop's shared visual vocabulary ([`specs/global/ui-vocabulary.md`](https://github.com/kadraman/beatbax/blob/main/specs/global/ui-vocabulary.md)), owned by BeatBax feature 117. The FM-1 keeps its 240 × 240 character-grid renderer but adopts the shared primary page order and Song-screen meaning.

## Problem

- The FM-1 primary pages cycle Song → Pattern → Sequence → Instrument → Mix (005 D1); the shared vocabulary uses Song → Sequence → Pattern → Instrument → Mix.
- The FM-1 Song screen is a lane overview; the shared vocabulary makes Song the section and form builder.
- Channel identity, selection, and K1–K4 meaning should cite one document rather than redefining them in each repository.

## Requirements

- **FR-001**: The FM-1 repository MUST reference BeatBax's `specs/global/ui-vocabulary.md` for shared page names, channel identity, step-cell states, and knob-page names; it MUST NOT maintain a conflicting local copy of those definitions.
- **FR-002**: `specs/global/ui.md` MUST state the shared primary page order Song → Sequence → Pattern → Instrument → Mix and cite the vocabulary document.
- **FR-003**: Spec 005 D1 MUST be amended to the shared order, and the Song screen MUST become the section/form builder.
- **FR-004**: `host/composer/` (navigation, controls, screens) MUST implement the amended order and Song-screen role; `docs/ui/controls-matrix.md` and `docs/ui/screens.md` MUST be regenerated from source.
- **FR-005**: Every physical control MUST keep a specified job or an on-screen "unused here" response on every amended page.

## Non-goals

- Changing `.bax` syntax or song-model semantics.
- Adopting Desktop's free-form pixel rendering, rotary-knob graphics, or a `.bax` source text editor.
- Shipping a flashing release without the real-hardware checklist.

## Success criteria

- **SC-001**: The FM-1 page order and Song-screen meaning match the shared vocabulary, verified in `fm1-emu` and on hardware.
- **SC-002**: Host composer tests and generated control/screen docs reflect the amended UI.
- **SC-003**: Existing song round-trip and renderer parity suites remain green.

## References

- BeatBax shared vocabulary: `specs/global/ui-vocabulary.md`
- BeatBax feature 117: `specs/features/117-visual-composition-workspace/`
- Graphical composer: [`specs/complete/005-graphical-composer/spec.md`](../../complete/005-graphical-composer/spec.md)
