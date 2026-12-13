# Spec status index

Next available feature number: **020**

## In flight (`specs/features/`)

| ID | Slug | Status | Area | Issue | Summary |
|----|------|--------|------|-------|---------|
| 006 | [store-usb-transfer](features/006-store-usb-transfer/) | draft | firmware | [#6](https://github.com/kadraman/beatbax-fm1/issues/6) | Flash store + host USB transfer of `.bax` |
| 007 | [live-play-record](features/007-live-play-record/) | draft | firmware | [#7](https://github.com/kadraman/beatbax-fm1/issues/7) | Keys, USB MIDI, REC into patterns |
| 011 | [model-record-slimming](features/011-model-record-slimming/) | draft | song-model | [#24](https://github.com/kadraman/beatbax-fm1/issues/24) | Slim the song-model name/raw buffers (pointerize/interning) without changing output |
| 015 | [panel-fixes](features/015-panel-fixes/) | in-progress | ui | [#32](https://github.com/kadraman/beatbax-fm1/issues/32) | Canvas instrument/wave drawing, legible knob values, Song K4 = form, Sequence PAGE = lane |
| 017 | [song-form-arrangement](features/017-song-form-arrangement/) | draft | ui | [#35](https://github.com/kadraman/beatbax-fm1/issues/35) | Song builder arranges the form: reorder and remove sections; the tile edit moves to Sequence |
| 018 | [classic-song-slimming](features/018-classic-song-slimming/) | draft | ui | [#36](https://github.com/kadraman/beatbax-fm1/issues/36) | Classic Song becomes a landing page: tempo/steps leave K1/K2, only channel/instrument routing stays |
| 019 | [lossless-conversion](features/019-lossless-conversion/) | draft | song-model | [#37](https://github.com/kadraman/beatbax-fm1/issues/37) | Classic -> sectional conversion is lossless or refused with a named reason |

## Complete (`specs/complete/`)

| ID | Slug | Status | Area | Issue | Summary |
|----|------|--------|------|-------|---------|
| 001 | [platform-bring-up](complete/001-platform-bring-up/) | complete | firmware | [#1](https://github.com/kadraman/beatbax-fm1/issues/1) | Pin Felucca; screen, controls, test tone, USB, recovery |
| 002 | [bax-round-trip](complete/002-bax-round-trip/) | complete | song-model | [#2](https://github.com/kadraman/beatbax-fm1/issues/2) | Host Game Boy `.bax` parse/write; CLI verify |
| 003 | [gameboy-renderer](complete/003-gameboy-renderer/) | complete | audio | [#3](https://github.com/kadraman/beatbax-fm1/issues/3) | Fixed-point Game Boy voices; CLI comparison |
| 004 | [device-player](complete/004-device-player/) | complete | firmware | [#4](https://github.com/kadraman/beatbax-fm1/issues/4) | Play fixture from flash on FM-1 |
| 005 | [graphical-composer](complete/005-graphical-composer/) | complete | ui | [#5](https://github.com/kadraman/beatbax-fm1/issues/5) | Song / Pattern / Sequence / Instrument / Mix screens |
| 008 | [effect-parity](complete/008-effect-parity/) | complete | audio | — | Complete vib/arp/port/bend parity; refuse unsupported effect tokens |
| 009 | [device-song-engine](complete/009-device-song-engine/) | complete | song-model | [#15](https://github.com/kadraman/beatbax-fm1/issues/15) | Run the shared song engine (parse, model, compile, write) on the FM-1; prerequisite for 005–007 |
| 010 | [production-memory-budget](complete/010-production-memory-budget/) | complete | song-model | [#16](https://github.com/kadraman/beatbax-fm1/issues/16) | Choose/implement the production on-device song-memory budget (slim model and/or validate SRAM) |
| 012 | [shared-visual-vocabulary](complete/012-shared-visual-vocabulary/) | complete | ui | [#26](https://github.com/kadraman/beatbax-fm1/issues/26) | Adopt BeatBax 117 shared vocabulary: Song → Sequence → Pattern → Instrument → Mix, section/form Song screen, title-bar legend |
| 013 | [song-navigation](complete/013-song-navigation/) | complete | ui | [#30](https://github.com/kadraman/beatbax-fm1/issues/30) | Song builder: CURSOR/PAGE move the grid, K1-K4 edit values, shape-aware labels |
| 014 | [page-knob-coverage](complete/014-page-knob-coverage/) | complete | ui | [#31](https://github.com/kadraman/beatbax-fm1/issues/31) | PAGE pages the instrument list (8) and the wave editor's 16-sample window |
| 016 | [instrument-details](complete/016-instrument-details/) | complete | ui | [#34](https://github.com/kadraman/beatbax-fm1/issues/34) | Envelope preview + rails, header fit, live SWEEP (sweep) view, wave editing + hUGETracker bank/picker/confirm, instrument type picker + rename/delete |

## Archive (`specs/archive/`)

_None yet._

## How to update

1. When creating a feature, add a row here and use the next `NNN`.
2. When status changes, update the row and the folder frontmatter.
3. On `complete`, move the folder to `complete/` and update this table.
4. On `superseded` / `wont-do`, move to `archive/` and note why.
