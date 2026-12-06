# Hardware contract (M-VAVE FM-1)

Facts this project depends on. Cite community measurements (Sidou hardware notes, Felucca, fm1-nes) rather than copying proprietary JieLi manuals.

## MUST

- Target the **M-VAVE FM-1** with JieLi **AC791N / WL82** (typically AC7911B8-class: ~512 KB on-chip SRAM, **1 MiB** in-package flash, **no PSRAM/SDRAM**).
- Use a **pinned Felucca** commit as the device HAL for panel, LCD, USB, and audio. Record the pin in feature 001 and in release notes.
- Treat the display as a **240×240** SPI LCD (ST7789-class). A full RGB565 frame is about **115 KB**; draw dirty regions.
- Drive audio through the device codec at **44117.6 Hz** (24 MHz / 544), matching Felucca-based firmwares.
- Scan the full Felucca panel map: **27 note keys**, labeled buttons (14 ids), **seven encoders** (K1–K4 are four of them; see "Measured facts"), and **MASTER** on the ADC.
- Document **OCT- held at power-on** rescue and a path back to stock firmware before shipping any flashing release.
- Keep hot audio code in **SRAM** (`.ram_text` / equivalent). Calls between XIP flash and SRAM MUST use the platform’s far-call pattern where required.
- Preserve the bootloader when updating; prefer app/package update flows Felucca documents. Do not publish stock images or private flash dumps.

## MUST NOT

- Use the stock `fm1_open` **binary SDK** as the BeatBax synth engine.
- Assume SDRAM, PSRAM, or overlays exist on this part.
- Erase or program flash from inside the audio callback.
- Rely on Wi-Fi or Bluetooth for phases 001–007 unless a later feature specifies them.
- Treat fm1-nes’s experimental flash writer as the default install path.

## Build environment

- Firmware builds use the **JieLi Windows pi32** toolchain family (same family as `fm1_open` / community firmwares). Feature 001 records the exact version and how to set the toolchain path.
- Host tools build and test without the JieLi toolchain.

## Recovery (user-facing minimum)

1. Hold **OCT-** alone while powering on to enter USB rescue / updater mode.
2. Install a known-good package (BeatBax FM-1 or stock) with the documented installer.
3. Switching firmwares does **not** migrate song/project formats from other firmwares; users MUST back up first.

## Measured facts (pinned Felucca BSP, verified 2026-11-29)

Read from `firmware/app/app.ld` and `firmware/third_party/felucca-bsp/boards/fm1/fm1_input.h`.

**Memory (SRAM at `0x01C00000`, 512 KB on-chip):**

| Region | Address | Size | Use today |
|--------|---------|------|-----------|
| `RAMTEXT` | `0x01C00000` | 24 KB (`0x6000`) | `.ram_text` hot audio code |
| `RAM` | `0x01C08000` | **432 KB** | `.data` + `.bss` (feature 010 extended it from 96 KB) |
| user stack / guards | `0x01C74000`..`0x01C7C000` | 32 KB | stacks and guard words |
| `NOINIT` | `0x01C7C000` | `0x3D50` | crash record, boot guard |
| boot info / mailbox / vectors | `0x01C7FD50`..`0x01C7FFFF` | — | write-protected by `fm1_guard_lock_top()` |

The earlier "96 KB SRAM" figure is the **linker allocation** for `.data`/`.bss`. The
hardware has about 512 KB. The span `0x01C20000`..`0x01C74000` (about 336 KB) was not
used by `app.ld` before feature 010. Feature 010 extends `RAM` to 432 KB (through
`0x01C74000`) and validates the span with a self-test write/read stress test; the
hardware sign-off lives in `docs/hardware/checklist-010.md`.

**Flash (1 MiB in-package SPI NOR):** the JEDEC ID is **`0x856014`** on every real FM-1
(confirmed on hardware; the pinned Felucca BSP's `hwtest.c` checks exactly this). The second
ID the app accepts, `0xB36014`, is the **fm1-emu simulator's** flash ID, not a hardware
variant — the firmware accepts it only so the same image also boots under the emulator.

**Controls reported by Felucca's `fm1_input.h`:** 14 buttons (ids 0..13), 27 note keys
(ids 14..40), **7 encoders** (`FM1_NENC = 7`), and MASTER on the ADC. All 14 button ids
are identified (feature 005): 0=OCT-, 1=OCT+, 2=FX, 3=SELECT, 4=ENV, 5=LFO, 6=EDIT,
7=GLO, 8=HOME, 9=SAVE, 10=ARP, 11=SEQ, 12=PLAY, 13=REC. The seven encoders remap in
firmware to K1–K4 (KNOB1–KNOB4), CURSOR (SELECT), PAGE (ALGORITHM) and FINE (PRESETS);
see feature 005 and `docs/ui/controls-matrix.md`.

## Open / deferred

- Exact free flash regions for the song store are decided in feature 006 against the pinned Felucca layout.
- Optional FPU use is deferred; see [audio.md](audio.md).
- Second-core use is out of scope until a measured feature specifies it.
