# Implementation Plan: Graphical composer

**Spec**: [spec.md](spec.md) | **Date**: 2026-11-11 | **Branch**: `feat/005-graphical-composer`

## Summary

Build a screen stack on the device player base: navigation (SEQ/HOME/help), five editor screens mutating the song model, and a control-map table ensuring every panel control is handled.

## Technical context

- **Packages / surfaces**: `firmware/app/ui/`, `docs/ui/`
- **Languages**: C
- **Testing**: host UI logic tests where extracted; hardware checklist for navigation and editing
- **Client profile**: firmware UI
- **Performance / constraints**: dirty rect drawing; no draw in audio callback

## Constitution Check

- [x] No invented `.bax` syntax — model edits only expressible constructs
- [x] Song model — mutates 002 structures
- [x] Chip isolation — Game Boy params only
- [x] Determinism — N/A for UI; model write still deterministic later
- [x] Audio callback rules — UI on main loop only
- [x] UI graphical multi-screen — yes
- [x] Licensing — firmware
- [x] Tests planned

**Exceptions**: none

## Project structure

```
host/composer/                      # portable core (no LCD/Felucca); host-tested
  nav.{h,c}                         # screen stack, SEQ/HOME/hold-HOME
  controls.{h,c}                    # control ids, id->label table, per-screen dispatch
  edit.{h,c}                        # model edit ops (tempo, notes, chain, instrument, mix state)
  steps.{h,c}                       # step/page index math
firmware/app/ui/
  gfx.{h,c}                         # text, rect, dirty-rect list, widgets (replaces 2x2-rect glyphs in player.c)
  screens/{song,pattern,chain,instrument,mix}.c
  help.c
host/tests/composer/                # unit + canonical round-trip tests
docs/ui/controls-matrix.md
docs/hardware/checklist-005.md
```

The portable core lives under `host/composer/` (Apache, no Felucca link). Firmware screens are thin renderers over it.

## Implementation

### UI screens

- Implement five screens with shared widgets (step grid, tiles, envelope polyline, wave editor).
- Navigation and help card overlays.
- Control map: function table per screen × control.

### Host / song model

- Optional host preview of screen layouts later; not required for 005.

### Audio

- Reuse player; live-audition instrument on note keys.

### Documentation updates

- Controls matrix; screen map screenshots placeholders.

## Testing strategy

### Unit tests

- Host tests (`make test-composer`): nav state machine, control dispatch (every known control has a job or unused response on every screen), step math, and each edit op followed by canonical write → parse → write idempotence.

### Integration / CLI comparison

- After 006: exported `.bax` from edited song verifies — foreshadow tests.

### Hardware / QA

- checklist-005: navigate all screens, edit each, play, control matrix spot-check.

## Migration and compatibility

- N/A

## Open implementation questions

- Widget toolkit vs immediate-mode draw helpers — decide in T004 (default: immediate-mode helpers plus a dirty-rect list).
- Mix: resolved by spec D5 (transient mute/solo; levels edit the existing instrument volume only: `vol=` on pulse/noise, wave volume 0/25/50/100 on a wave instrument; sequence `:vol(n)` is unsupported by the oracle and not written).
- Composer memory on top of 009's measured pool and stack (spec open question).
