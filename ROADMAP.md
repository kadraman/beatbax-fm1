# BeatBax FM-1 roadmap

Product direction for turning the M-VAVE FM-1 into a BeatBax-compatible graphical chiptune composer. This file is **not** an engineering spec and **not** a status tracker. The Game Boy delivery (features 001–010 and onward) is tracked in [specs/STATUS.md](specs/STATUS.md), with a human-facing overview in [README.md](README.md#phased-delivery). New work still needs a feature folder under [`specs/features/`](specs/features/).

## Principles

- `.bax` remains the song file BeatBax Desktop and CLI already understand.
- UI is fully graphical; the 240×240 panel does not host a source text editor.
- Game Boy first; later chips follow BeatBax’s plugin order and isolation rules.
- Host song code stays portable (Apache-2.0). Firmware may link Felucca (GPL).

## Later chips (after the Game Boy phases)

Each chip is a new numbered feature spec. Suggested order (aligned with [BeatBax ROADMAP](https://github.com/kadraman/beatbax/blob/main/ROADMAP.md)):

1. NES / Famicom (Ricoh 2A03)
2. Sega Master System / Game Gear (SN76489)
3. ZX Spectrum 128 / Amstrad CPC (AY)

Chip voices MUST NOT change pattern or sequence meaning in the shared song model.

## Explicitly later / non-goals for 001–010

- On-panel text editing of `.bax` source
- Multi-chip songs on one project
- BeatBax Copilot on device
- On-device UGE / WAV / MIDI export (use BeatBax CLI)
- Bluetooth sync or Brothers Link
- Stock DX7 / official FM voice engine
