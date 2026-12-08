# Implementation Plan: Shared visual composition vocabulary

**Spec**: [spec.md](spec.md) | **Issue**: [#26](https://github.com/kadraman/beatbax-fm1/issues/26)

## Constitution Check

- [x] No invented `.bax` syntax or song-model change — UI/order only (spec IV).
- [x] Song model stable core untouched; navigation and screens only.
- [x] BeatBax compatibility preserved — canonical write and verification unchanged.
- [x] Chip voice isolation unaffected — no renderer/audio change.
- [x] Determinism preserved — screen changes are display-only.
- [x] Tests planned — host composer tests + regenerated control/screen docs.

## Work

1. Amend `specs/global/ui.md` and spec 005 D1 to cite the shared vocabulary and the new order.
2. Change `host/composer/nav.c` primary order to Song → Sequence → Pattern → Instrument → Mix.
3. Rework the Song screen in `host/composer/screens.c` (and related edit code) toward the section/form builder within the supported song-model subset.
4. Update `host/composer/controls.c` so every control has a job or "unused here" on the amended pages.
5. Regenerate `docs/ui/controls-matrix.md` and `docs/ui/screens.md` (`make controls-matrix`).
6. Add host composer tests for the amended navigation and control map.
7. Validate in `fm1-emu` (`make emu-test`) and follow the hardware checklist before any flashing release.

## Testing

- `make test` (host suites) and `make controls-matrix` diff review.
- Emulator LCD captures at 240 × 240 for the amended Song screen and page order.
- Real-hardware checklist before flashing.
