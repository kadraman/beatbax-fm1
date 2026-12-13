# Implementation Plan: Classic to sectional conversion is lossless or refused

**Spec**: [spec.md](spec.md) | **Date**: 2026-12-13 | **Branch**: `feat/019-lossless-conversion`

## Summary

One function changes shape, plus the tests that pin the two outcomes:

1. `host/composer/edit.c` `edit_song_make_sectional()`:
   - **pre-flight** — walk every channel's bound sequence and refuse (`EDIT_TILE_MODIFIER`-style
     status with the offending sequence name, tile index and modifier in the status text) before any
     allocation, so a refusal cannot leave a half-built section;
   - **body** — unchanged copy of the pattern names into the role parts;
   - **cleanup** — after `edit_auto_form_set()`, remove the sequence definitions and the channel
     `ref_names` that the conversion consumed (the channel refs are already cleared by
     `edit_auto_form_set()`; the definitions need an `edit_seq_discard()` that respects shared use).
2. `host/composer/edit.h`: the new status code and its `edit_status_text()` sentence.
3. `host/composer/composer.c`: the `SEL` handler already routes `edit_status_t` to the toast, so a
   refusal reads as the named reason; keep the success toast as it is.
4. `host/tests/composer/test_composer.c`: refusal cases (each modifier), all-or-nothing (written text
   equality before/after), lossless conversion (blob fingerprint equal, no orphan `seq` in the written
   text), shared-sequence cleanup, idempotence.
5. `docs/beatbax-fm-guide.md` / `docs/beatbax-fm1-tutorial.md`: the `SEL` / conversion sentence.

## Constitution Check

- [x] No invented `.bax` syntax — the writer emits only constructs the oracle already accepts.
- [x] Song model / timing impact — no new field; the refusal is computed from `bax_seq_item_t`, and
      the golden fingerprints stay unchanged for songs that do not convert.
- [x] Chip voices isolated — untouched.
- [x] Determinism / BeatBax compatibility — converted songs keep `beatbax verify` green; the writer is
      unchanged apart from what remains in the model.
- [x] Audio callback rules — N/A (editing only).
- [x] UI graphical, no source editor — the refusal is a drawn toast.
- [x] Licensing — host song/composer code (Apache-2.0), no Felucca link.
- [x] Tests planned — `test_composer` per FR; `tools/test-composer.py` oracle over the produced songs.

**Exceptions**: none. This feature exists to remove a constitution violation, so the plan cannot
ship a "convert anyway" path.

## Testing strategy

- Refusal: one fixture per modifier class (`:oct`, `:inst`, `:vol`, `:rev`, `*n`, named effect); the
  toast names sequence + tile + modifier; written text identical before and after the attempt.
- Lossless: `edit_new_song()` → convert → write; the compiled blob equals the classic song's blob;
  no `seq` line remains; write → parse → write is idempotent.
- Shared sequence: two channels bound to one sequence produce the same part lists and a single
  removal.
- Oracle: `make test-composer` verifies every produced song with `beatbax verify` (no warnings).
- Golden: `make test-engine` (the songs that do not convert must be untouched).

## Migration and compatibility

Songs already converted by an older build keep working (they are structured, so the conversion is not
offered). A classic song that used to convert silently with modifiers will now refuse: that is a
panel-visible behaviour change and must be in the guide and the hardware checklist.

## Open questions

- The exact refusal wording (it must fit the toast lines and the help card width); settle it with the
  drawn frame.
