# Implementation Plan: Shared visual composition vocabulary

**Spec**: [spec.md](spec.md) | **Issue**: [#26](https://github.com/kadraman/beatbax-fm1/issues/26)

## Constitution Check

- [x] No invented `.bax` syntax or song-model change — UI/order only (spec IV).
- [x] Song model stable core untouched; navigation and screens only.
- [x] BeatBax compatibility preserved — canonical write and verification unchanged.
- [x] Chip voice isolation unaffected — no renderer/audio change.
- [x] Determinism preserved — screen changes are display-only.
- [x] Tests planned — host composer tests + regenerated control/screen docs.

## Design decisions (resolved 2026-12-08)

1. **Role set is fixed and proven**: `mel`, `harm`, `bass`, `perc` (exactly what `gb_expand.c::expand_channel_auto` maps to channels 1–4). The builder only emits these four roles — no invented role names.
2. **Structure model**: a `form` = ordered list of `section`s; a `section` = four role parts (mel/harm/bass/perc), each an ordered list of `pattern` names; tie-in is `channel auto form <f> inst=<i1>|<i2>|<i3>|<i4>` (already parsed, written, and rendered by 002/003). The Song screen edits this.
3. **Classic → structured is explicit, never silent** (117 decision #2). `edit_new_song` stays classic. On a classic song the Song screen shows a "CLASSIC SONG" notice with `SELECT = MAKE SECTIONAL`; that one explicit action folds the four channel sequences into a first section + form + `channel auto`. No automatic conversion on load.
4. **Refusal, not silent simplification** (Constitution IV/VI): a new `edit_song_editable()` (and per-section/form checks) refuses structured songs whose shapes the builder can't represent (non-default role names, form/section modifiers, non-`channel auto` role bindings) with named reasons, mirroring `edit_pattern_editable`.
5. **Cross-page resolution**: add resolver helpers so Pattern/Sequence/Instrument/Mix keep working on structured songs — `edit_channel_inst_index()` and `edit_channel_first_pattern()` learn to resolve `channel auto`/role+form → instrument/pattern; the Sequence page refuses gracefully (`EDIT_CHANNEL_ROLE`) where there is no per-channel `seq` list.
6. **Naming**: rename `SCREEN_CHAIN`/`PG_CHAIN` and the nav/screen-layer `chain_*`/`draw_chain`/`chain_of` identifiers to `SEQUENCE` for consistency with the shared vocabulary (FR-001). Deeper model names `edit_channel_chain`/`edit_channel_bind_seq` stay as-is (they are the channel-binding API).

## Work

- [x] T001 Amend `specs/global/ui.md` and spec 005 D1 to cite the shared vocabulary and the Song → Sequence → Pattern → Instrument → Mix order
- [x] T002 Change `host/composer/nav.c` primary order and update `nav.h` comments
- [x] T003 Rework the Song screen in `host/composer/screens.c` (and related edit code) toward the section/form builder within the supported song-model subset
- [x] T004 Update `host/composer/controls.c` so every control has a job or "unused here" on the amended pages
- [x] T005 Regenerate `docs/ui/controls-matrix.md` and `docs/ui/screens.md`
- [x] T006 Add host composer tests for section/form edit ops and builder navigation
- [x] T007 Validate in `fm1-emu` and capture 240 × 240 LCD snapshots (13 frames from the pinned master in `docs/ui/screenshots/emulator/`; see [tasks.md](tasks.md) and `docs/hardware/checklist-012.md`)
- [x] T008 Hardware checklist before any flashing release ([`docs/hardware/checklist-012.md`](../../../docs/hardware/checklist-012.md) — all 21 rows pass on a real FM-1, 2026-12-10)

## Testing

- `make test` (host suites) and `make controls-matrix` diff review.
- Emulator LCD captures at 240 × 240 for the amended Song screen and page order.
- Real-hardware checklist before flashing.
