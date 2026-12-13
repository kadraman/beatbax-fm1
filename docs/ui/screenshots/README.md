# Screenshots — 240 × 240 LCD frames

Rendered by the pixel canvas renderer (`host/composer/canvas.c`) through
`host/tests/composer/test_canvas.c`. Each PNG is the 240×240 RGB565 frame
upscaled ×3 with nearest-neighbour, so the source pixels stay exact.

| File | Screen | Notes |
|------|--------|-------|
| `song-classic.png` | Song — classic song | Classic notice + 4 channel lanes |
| `song-structured.png` | Song — structured song | Form (section tiles) + 4 role lanes (mel/harm/bass/perc) |
| `sequence.png` | Sequence | Per-channel sequence tiles |
| `sequence-structured.png` | Sequence — structured song | The current section's role-part pattern tiles |
| `pattern.png` | Pattern | 8×2 step cells: note names, teal sustain cells, length bars, hit names, and the red/white/yellow FX / INST / VOL badge chips (step 4 carries all three) |
| `dialog-new-pattern.png` | Pattern — new-pattern confirm | `K3` turned past the last pattern asks before creating one: `SEL` = yes, `HOME` = no |
| `dialog-rename.png` | Pattern — rename dialog | `EDIT`+`K3`: cycle characters with `K1`/`K3`, move the caret with `CURSOR`, `SEL` accepts |
| `dialog-pick-wave.png` | Wave — preset picker | `K2`/`K3` (`PRESET`) or `SEL` (`WAVE LIST`): 11 hUGETracker default waves with a shape preview; `CURSOR`/`PAGE` pick, `SEL` chooses, `HOME` cancels |
| `dialog-confirm-wave.png` | Wave — replace confirm | A different preset asks `REPLACE WAVE?`; `SEL` replaces, `HOME` keeps the edits |
| `sweep-view.png` | ENV — Pulse 1 SWEEP view | `SEL` on the envelope switches to the SWEEP page (two-tab ENVELOPE / SWEEP indicator): K1 time, K2 mode (OFF/UP/DOWN), K3 shift; edits are live and notes audition; `SEL` returns to ENVELOPE |
| `dialog-new-instrument.png` | Instrument — new instrument picker | `CURSOR` past the last instrument (or `EDIT`+`SEL`) opens a type picker (PULSE1 / PULSE2 / WAVE / NOISE); `CURSOR`/`K1`/`K2`/`PAGE` pick, `SEL` creates, `HOME` cancels |
| `dialog-delete-instrument.png` | Instrument — delete confirm | `EDIT`+`K4` asks before deleting an unreferenced instrument (`SEL` deletes, `HOME` keeps); an instrument still in use is refused |
| `instrument.png` | Instrument — pulse voice | Envelope preview + duty rail; K1 duty, K2 level (envelope start), K3 period, K4 unused; values only in the K strip |
| `instrument-wave.png` | Instrument — wave voice | Wave with a **dim sample cursor**; K1 sample, `EDIT`+CURSOR moves, K2 wave vol, K3 preset picker, K4 unused |
| `instrument-noise.png` | Instrument — noise voice | Envelope preview + width rail (7 / 15); K1 width, K2 level, K3 period, K4 length (NR41) |
| `instrument-long-name.png` | Instrument — long name | The header fits the position/page/name and right-aligns the voice label instead of overwriting it |
| `mix.png` | Mix | Channel levels, mute/solo |
| `envelope.png` | Envelope | Envelope graph of a pulse/noise instrument |
| `envelope-wave.png` | Envelope — wave voice | Wave editor at sample 16: the header names the current block, `WAVE 32 (16-31)` |
| `vibrato.png` | Vibrato (LFO) | Vibrato effect parameters |
| `effects.png` | Effects (FX) | Named-effect picker |
| `arpeggio.png` | Arpeggio (ARP) | Arpeggio effect parameters |
| `settings.png` | Settings (GLO) | Tempo, steps/bar, scale root/mode |
| `help.png` | Help card | Knob jobs first, then buttons, plus the page's extra gesture |

Every frame carries the same title bar: page name on the left, then (right-aligned)
the `EDIT` chip while the modifier is held, the octave shift `OCT±n`, and the
transport — a play triangle (`▶`) or a stop square (`■`) drawn from
rectangles, followed by the word `PLAY` or `STOP` in green / grey. The icon is a
shape, so it cannot appear in the text preview in `docs/ui/screens.md`.

## Emulator captures (feature 012, T007)

Device-side frames from `fm1-emu` running the packaged composer image
(`firmware/app/build/beatbax-fm1.fwsc`), in [`emulator/`](emulator/):

| File | Shows |
|------|-------|
| `emulator/song.png` | boot: the Song screen (form tiles + role lanes) with the title bar |
| `emulator/sequence.png` | one `SEQ` press → Sequence |
| `emulator/pattern.png` | two `SEQ` presses → Pattern |
| `emulator/instrument.png` | three `SEQ` presses → Instrument |
| `emulator/mix.png` | four `SEQ` presses → Mix |
| `emulator/song-return.png` | five `SEQ` presses → back to Song |
| `emulator/song-after-home.png` | `HOME` from Pattern → Song |
| `emulator/help-card.png` | `HOME` held ≥ 600 ms → the page's control card |
| `emulator/titlebar-oct-minus-1.png` | one `OCT-` press → `OCT-1` |
| `emulator/titlebar-oct-plus-3.png` | six `OCT+` presses → clamped at `OCT+3` |
| `emulator/titlebar-edit-held.png` | `EDIT` held → the orange chip in the bar |
| `emulator/pattern-solo-playing.png` | `PLAY` on Pattern → green ▶`PLAY` (soloing that pattern) |
| `emulator/pattern-solo-stopped.png` | second `PLAY` → `■ STOP` again |

How they were made (Windows, with `FM1_EMU_DIR` set to the fm1-emu binaries; the emulator writes
`work/lcd_<ms>.bmp`, so create `work/` in the current directory first):

```powershell
# page order (fast: no transport)
fm1-emu --fwsc firmware/app/build/beatbax-fm1.fwsc --ms 6000 `
  --keys '1200:SEQ,2200:SEQ,3200:SEQ,4200:SEQ,5200:SEQ' `
  --snap 1000,2000,3000,4000,5000,5800 --quiet

# pattern solo (slow: allow ~3 minutes for 8 s emulated)
fm1-emu --fwsc firmware/app/build/beatbax-fm1.fwsc --ms 8000 `
  --keys '600:SEQ,900:SEQ,1600:PLAY,4500:PLAY' --snap 4000,7000 --quiet
```

The composer's 14 buttons take these `--keys` tokens: `SEQ`, `HOME`, `EDIT`, `PLAY`, `REC`, `SAVE`,
`GLO`, `ENV`, `LFO`, `FX`, `ARP`, `OCTUP`, `OCTDN` (or `k0`), and `SCL` for raw id 3 = SELECT.
Repeated tokens need ~400 ms between them (a closer pair is treated as one press), and a `--snap`
inside the 600 ms `HOME` hold shows the plain page, not the help card.

⚠️ All of the above came from the **pinned master** of fm1-emu (`badaa0127`, 2026-12-05), which is
what [`docs/emulator.md`](../../emulator.md) requires. Two things worth knowing:

- The 0.5.1 release draws every screen correctly but **never returns once `PLAY` starts** (no
  snapshot after the transport), so it cannot produce the solo frames. Build the pinned master:

  ```powershell
  # Rust via rustup; the gnu host needs no Visual Studio. w64devkit's gcc cannot link rust's
  # build scripts (-lgcc_eh missing), so link with the bundled lld + self-contained mingw libs.
  rustup-init -y --profile minimal --default-host x86_64-pc-windows-gnu --default-toolchain stable
  git clone https://github.com/joakimeriksson/fm1-emu; cd fm1-emu
  git checkout badaa012777a7d395c7af4a254abedffe622556c
  $env:RUSTFLAGS = '-C linker=rust-lld -C link-self-contained=yes'
  cargo build --release -p fm1-emu        # → target\release\fm1-emu.exe, ~20 s
  ```
- On this host the composer image emulates at roughly **1/20 real time without transport and
  ~1/45 with it** (6 s emulated took 129 s; 8 s with streaming took 174 s). Keep `--keys` scripts
  short, give the process minutes, and never conclude "hung" from a 30 s wait.




## Regenerating

```sh
make canvas-doc            # writes PPM frames into docs/ui/screenshots/
python -c "import glob,os;from PIL import Image;[ (lambda p: (Image.open(p).convert('RGB').resize((720,720), Image.NEAREST).save(p[:-4]+'.png'), os.remove(p)))(p) for p in sorted(glob.glob('docs/ui/screenshots/*.ppm')) ]"
make docs-pdf              # reprints docs/beatbax-fm-guide.pdf + docs/beatbax-fm1-tutorial.pdf
```

`make docs-pdf` runs [`tools/md-to-pdf.py`](../../tools/md-to-pdf.py), which converts the two
guides to print-styled HTML and prints them with a headless Edge/Chrome, so the PDFs always
match the Markdown and these frames.

`test_canvas` also asserts the frame invariants (blue title bar, non-empty dirty
rects) and the pattern cell vocabulary (badge chip colours, sustain colour,
length bar, append slot), so a rendering regression fails the target.

On-device captures from `fm1-emu` (`make emu-test`) are the hardware-side
counterpart (feature 012 T007); these host frames are the deterministic source
for the docs.
