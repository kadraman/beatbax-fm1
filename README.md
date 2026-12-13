# BeatBax FM-1

**BeatBax FM-1** is custom firmware that turns the [M-VAVE FM-1](https://www.m-vave.com/product?id=fm-1) into a graphical chiptune composer for [BeatBax](https://github.com/kadraman/beatbax) songs.

Songs stay as `.bax` text. Compose on the FM-1’s screens and knobs, then open the same file in BeatBax Desktop or play it with the BeatBax CLI. The first chip is Game Boy (DMG-01). Later chips follow BeatBax’s plugin order.

Feature **001** (platform bring-up) adds the first firmware tree under [`firmware/`](firmware/). Host song tooling lands in later features. Specs remain authoritative under [`specs/`](specs/).

## Why a separate repo

BeatBax is a live-coding language and desktop toolchain. The FM-1 has a 240×240 panel that is too small for source editing, so this project is a fully graphical multi-screen UI that still speaks the same language and file model.

## Compatibility

| Rule | Meaning |
|------|---------|
| `.bax` is the song | Device edits a structured model and writes canonical `.bax` |
| Round-trip | A song saved on the device MUST `beatbax verify`, play via CLI, and open in Desktop |
| Fail loudly | Unsupported constructs are refused with a named reason, never silently simplified |
| No new syntax | Specs quote BeatBax’s Game Boy surface; they do not invent language features |

## Hardware platform

- **Device:** M-VAVE FM-1 (JieLi AC791N / WL82)
- **Display:** 240×240 SPI LCD
- **Audio:** Codec at 44117.6 Hz
- **Controls:** 27 note keys, 14 labeled buttons, seven encoders (K1–K4 parameter knobs plus cursor/page/fine), MASTER pot
- **Base HAL:** [Felucca](https://github.com/hugelton/Felucca) (pinned commit; see feature 001)

Related community firmwares (patterns only, not song formats): [Sidou](https://github.com/dsablic/sidou), [Chipbox](https://github.com/pbarilla/chipbox), [OPN-1](https://github.com/putchdev/opn-1), [fm1-nes](https://github.com/Keitark/fm1-nes). Stock open firmware: [fm1_open](https://github.com/m-vave/fm1_open) (binary SDK — not our app base).

## Project layout

```
beatbax-fm1/
├── firmware/         # Device application + pinned Felucca BSP (GPL when linked)
├── host/             # Portable song model and tools (Apache-2.0, see host/song/README.md)
├── songs/            # Fixture .bax songs (gameboy, unsupported)
├── docs/             # Hardware bring-up and song model specifications
├── specs/            # Spec-driven development (constitution, global, features)
├── tools/            # Host verification scripts (verify-bax.py)
├── .github/          # Issue and pull request templates
├── AGENTS.md         # Instructions for coding agents
├── CONTRIBUTING.md
├── ROADMAP.md
└── LICENSING.md
```

Song model reference: [`docs/song-model.md`](docs/song-model.md).  
Renderer reference: [`docs/renderer.md`](docs/renderer.md).  
Composer guide: [`docs/beatbax-fm-guide.md`](docs/beatbax-fm-guide.md) ([PDF](docs/beatbax-fm-guide.pdf)).  
Tutorial (twelve lessons): [`docs/beatbax-fm1-tutorial.md`](docs/beatbax-fm1-tutorial.md) ([PDF](docs/beatbax-fm1-tutorial.pdf)).  
Build and flash: [`firmware/README.md`](firmware/README.md). Recovery: [`docs/hardware/recovery.md`](docs/hardware/recovery.md).

## Spec-driven development

Engineering behavior is specified under [`specs/`](specs/). Process matches BeatBax:

1. Open a feature or spec issue
2. Create `specs/features/NNN-slug/` with `spec.md` → `plan.md` → `tasks.md`
3. Implement from `tasks.md` with tests
4. Move the folder to `specs/complete/` when shipped

Start with [specs/README.md](specs/README.md) and [specs/constitution.md](specs/constitution.md). Agents: [AGENTS.md](AGENTS.md).

## Phased delivery

| ID | Feature | Issue | Status |
|----|---------|-------|--------|
| 001 | Platform bring-up (Felucca, screen, controls, tone, USB) | [#1](https://github.com/kadraman/beatbax-fm1/issues/1) | complete |
| 002 | `.bax` round-trip on the host | [#2](https://github.com/kadraman/beatbax-fm1/issues/2) | complete |
| 003 | Game Boy renderer on the host | [#3](https://github.com/kadraman/beatbax-fm1/issues/3) | complete |
| 004 | Device player | [#4](https://github.com/kadraman/beatbax-fm1/issues/4) | complete |
| 005 | Graphical composer screens | [#5](https://github.com/kadraman/beatbax-fm1/issues/5) | complete |
| 006 | Store and USB transfer | [#6](https://github.com/kadraman/beatbax-fm1/issues/6) | draft |
| 007 | Live play and record | [#7](https://github.com/kadraman/beatbax-fm1/issues/7) | draft |
| 008 | Named-effect parity (vib / arp / port / bend) | — | complete |
| 009 | On-device song engine (parser, compiler, writer in fixed memory) | [#15](https://github.com/kadraman/beatbax-fm1/issues/15) | complete |
| 010 | Production on-device song-memory budget | [#16](https://github.com/kadraman/beatbax-fm1/issues/16) | complete |
| 011 | Slim the song-model name/raw buffers | [#24](https://github.com/kadraman/beatbax-fm1/issues/24) | draft |
| 012 | Shared visual vocabulary (page order, Song builder, title bar) | [#26](https://github.com/kadraman/beatbax-fm1/issues/26) | complete |
| 013 | Song navigation (CURSOR/PAGE grid, K1–K4 values, shape-aware labels) | [#30](https://github.com/kadraman/beatbax-fm1/issues/30) | complete |
| 014 | PAGE knob coverage (instrument list, wave editor) | [#31](https://github.com/kadraman/beatbax-fm1/issues/31) | complete |
| 015 | Panel fixes (real graphics, legible values, form/lane maps) | [#32](https://github.com/kadraman/beatbax-fm1/issues/32) | in-progress |
| 016 | Instrument details (envelope preview, SWEEP view, wave editing/bank, instrument type + rename/delete) | [#34](https://github.com/kadraman/beatbax-fm1/issues/34) | complete |

See [ROADMAP.md](ROADMAP.md) and [specs/STATUS.md](specs/STATUS.md).

## Composer screens (features 005, 012)

The composer is a fully graphical, multi-screen UI on the 240 x 240 panel. There is no text editor for `.bax` on the device. Press SEQ to cycle the main screens, HOME to go back, and hold HOME for a help card that lists every control on the current page.

Feature 012 aligned the page order and the Song screen with BeatBax's shared visual vocabulary ([specs/complete/012-shared-visual-vocabulary/](specs/complete/012-shared-visual-vocabulary/)): the main screens cycle **Song → Sequence → Pattern → Instrument → Mix**, and Song is the **section/form builder** (form + role lanes) rather than a lane overview. The old Chain screen is the Sequence screen. Every screen draws through the pixel canvas renderer, and its title bar reads: page name, the `EDIT` chip while the modifier is held, the octave shift as `OCT±n`, and the transport as a ▶/■ icon followed by `PLAY` or `STOP`.

| Screen | How to reach it | What it does |
|---|---|---|
| Song | start screen; SEQ cycles back to it | section/form builder (form + role lanes, classic-song notice) |
| Sequence | SEQ | per-channel sequence tiles |
| Pattern | SEQ, or SELECT on a lane | step cells; note keys write notes |
| Instrument | SEQ | instrument list (SELECT/PAGE), envelope preview + rail; wave sample editing (K1, EDIT+CURSOR) and preset picker; `EDIT`+SEL = new (pick type), `EDIT`+K3 = rename, `EDIT`+K4 = delete |
| Mix | SEQ | transient mute and solo (never saved), instrument volume |
| Envelope | ENV | envelope editor (pulse/noise level = the hardware envelope start); Pulse 1 `SEL` = live SWEEP; wave editor (sample, volume, preset picker + replace confirm) |
| Vibrato | LFO | vibrato effect parameters |
| Arpeggio | ARP | arpeggio effect parameters |
| Effects | FX | named-effect picker |
| Settings | GLO | tempo, steps per bar, scale root and mode |

Every control has a job on every screen, or an on-screen *unused here* message; the full table is [docs/ui/controls-matrix.md](docs/ui/controls-matrix.md) and text snapshots of every screen are in [docs/ui/screens.md](docs/ui/screens.md). SAVE and REC are labelled stubs until features 006 and 007.

The reference for the whole UI is [docs/beatbax-fm-guide.md](docs/beatbax-fm-guide.md); the step-by-step course with screenshots is [docs/beatbax-fm1-tutorial.md](docs/beatbax-fm1-tutorial.md). Both are committed as PDFs too — `make docs-pdf` reprints them from the Markdown.

The composer is verified on a real FM-1 ([docs/hardware/checklist-005.md](docs/hardware/checklist-005.md)): all 14 button ids are identified, every control is mapped per screen, and the image builds, boots, edits and plays within the audio budget. PRESETS, ALGORITHM and SCL do not exist as buttons on the device, so the instrument-list and scale pages were dropped; the instrument screen selects instruments and GLO exposes the song root and mode. Compile latency for a large pattern set is still unmeasured. The feature-012 UI is host-verified (frame and control tests); its emulator and hardware pass is tracked in [docs/hardware/checklist-012.md](docs/hardware/checklist-012.md) (spec tasks T007 / T008).

## Emulator testing

Before flashing, boot the firmware unchanged in [fm1-emu](https://github.com/joakimeriksson/fm1-emu) to iterate on UI and audio: `make emu-run`, `make emu-test`, `make emu-correlate`. This is a pre-hardware gate, not a substitute for the hardware checklist (Constitution VII). See [`docs/emulator.md`](docs/emulator.md).

## Disclaimer

Installing custom firmware on an M-VAVE FM-1 is at your own risk. It may void the warranty. An interrupted install can leave the device unusable until recovery (hold **OCT-** at power-on). This project is independent and is not affiliated with M-VAVE, Nintendo, or JieLi.

## License

Host song code and project-authored specs/docs: **Apache-2.0** (see [LICENSE](LICENSE)).  
Firmware linked with Felucca: **GPL-3.0-or-later**. Details: [LICENSING.md](LICENSING.md).
