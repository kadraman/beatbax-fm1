# BeatBax FM-1 — Composer Guide

*Turn an M-VAVE FM-1 into a graphical Game Boy chiptune composer. One `.bax` song, no
text editor, 240 × 240 panel.*

![The Song screen of a structured song](ui/screenshots/song-structured.png)

This is the reference guide: every screen, every knob, every gesture, plus what is and is
not implemented today. If you have never used the device, work through the
[tutorial](beatbax-fm1-tutorial.md) first — it teaches the same material one lesson at a
time. Screenshots below come from `docs/ui/screenshots/` (regenerated with
`make canvas-doc`); the authoritative control table is
[`docs/ui/controls-matrix.md`](ui/controls-matrix.md).

## What the composer is

| Fact | Detail |
|------|--------|
| Song format | BeatBax `.bax` text — the device edits a structured model and writes canonical `.bax` back |
| Chip | Game Boy (DMG-01): 2 pulse, 1 wave, 1 noise channel |
| Display | 240 × 240 LCD, fully graphical, no `.bax` source editor |
| Song memory | 224 KiB pool; a song that does not fit is refused, never truncated |
| Audio | fixed-point renderer at 44118 Hz, streamed from SRAM |
| Boot song | the bundled demo *Grassland Dash* (a `NEW SONG` on `GLO` clears it) |

The same song file opens in BeatBax Desktop and plays with the BeatBax CLI. Unsupported
constructs are refused with a named reason (`unsupported chip: nes`,
`song exceeds device memory`, …) — nothing is silently simplified.

## The panel

```
  MASTER      SELECT          ┌───────────────┐    KNOB1   KNOB2   KNOB3   KNOB4
  (volume)    = CURSOR        │    SCREEN     │    = K1    = K2    = K3    = K4
              (move)          └───────────────┘
  PRESETS     ALGORITHM
  = FINE      = PAGE
```

- **KNOB1–KNOB4** are the four parameter knobs **K1–K4**. Their job changes per screen and
  is always printed in the K1–K4 strip at the bottom of the screen, with its current value.
- **SELECT** knob = cursor / select — on the Song builder it walks the sections.
  **ALGORITHM** knob = page or scroll — on the Song builder it walks the role lanes.
  **PRESETS** knob = fine/coarse step — turn it once and the next K turn steps ×5
  (`STEP: COARSE (X5)`), turn it back for ×1.
- **MASTER** pot = output volume. It is a monitor level, not part of the song.
- **14 buttons:** `SEQ HOME SELECT ENV LFO FX ARP GLO OCT− OCT+ EDIT PLAY REC SAVE`.
- **27 note keys:** audition everywhere; on the Pattern screen they write notes. They cover
  F3–G5 before any octave shift.

`PRESETS`, `ALGORITHM` and `SCL` are not separate buttons on the FM-1 — they are the
hardware labels printed on the three non-K encoders. Ignore the label, read the on-screen
K1–K4 strip.

## Navigate

| Do this | You get |
|---------|---------|
| `SEQ` | next screen: **Song → Sequence → Pattern → Instrument → Mix → Song** |
| `HOME` (tap) | back — detail page → its screen, any screen → Song |
| `HOME` (hold ≥ 0.6 s) | the **help card**: every control on this page and the page's extra gesture |
| `ENV` `LFO` `FX` `ARP` `GLO` | jump straight to that detail page from anywhere |

The help card is the on-device manual; it is generated from the same table as
[`controls-matrix.md`](ui/controls-matrix.md), so it cannot disagree with the device.

![Help card for the Pattern screen](ui/screenshots/help.png)

## The title bar

The blue bar at the top of every screen always carries four things, left to right:

| Item | Looks like | Meaning |
|------|-----------|---------|
| Page name | `SONG`, `PATTERN`, … | which screen you are on |
| `EDIT` chip | black text on an orange chip, only while held | the modifier is down: knobs and note keys do their secondary job |
| Octave shift | `OCT+0` | note entry and audition are transposed by whole octaves (`OCT−1` … `OCT+3`); not part of the song |
| Transport | ▶ `PLAY` (green) / ■ `STOP` (grey) | the song (or a soloed pattern) is running / stopped |

Canonical frames of the bar are in
[`docs/ui/screenshots/emulator/`](ui/screenshots/emulator/): `titlebar-edit-held.png`,
`titlebar-oct-minus-1.png`, `titlebar-oct-plus-3.png`, `pattern-solo-playing.png`,
`pattern-solo-stopped.png`.

## Buttons and knobs at a glance

| Control | Everywhere | On a screen it does something extra |
|---------|-----------|-----------------------------------|
| `SEQ` | next main screen | — |
| `HOME` | back; hold = help card | `HOME` cancels a dialog |
| `SELECT` | confirm | the screen's action: clear step, add tile, use instrument, mute, new song … |
| `ENV` | envelope page | wave-instrument page = **wave draw** |
| `LFO` | vibrato page | — |
| `FX` | effect picker | — |
| `ARP` | arpeggio page | — |
| `GLO` | song settings page | `SEL` = **NEW SONG** |
| `OCT−` `OCT+` | octave shift, `OCT±3` | — |
| `EDIT` | modifier while held | Song builder: rename the section (`EDIT`+SELECT knob) · Pattern: hold-step / stay · Sequence: remove tile | 
| `PLAY` | play / stop | Pattern: solo just this pattern (loops) |
| `REC` | **stub** — `REC: COMING IN 007` | — |
| `SAVE` | **stub** — `SAVE: NEEDS STORE (006)` | — |
| K1–K4 | the screen's parameters | with `EDIT`: secondary job (see the screen) |
| CURSOR knob | cursor / selection | Song builder: the section · Sequence `EDIT`+cursor = move tile |
| PAGE knob | 16 steps · Sequence channel lane · 8 instruments · 16 wave samples | Song builder: the role lane |
| FINE knob | fine / coarse (×5) step | — |
| MASTER pot | output volume | — |
| note keys | audition | Pattern: write a note and advance |

Every control has a job on every page or an explicit on-screen "unused here" message —
`make test-composer` enforces that the table is total.

## The five main screens

`SEQ` cycles them. The table shows what the four knobs, `SEL` and `EDIT` do on each.

| Screen | K1 · K2 · K3 · K4 | `SEL` · `EDIT` combos |
|--------|-------------------|-----------------------|
| SONG, classic | Tempo · Steps/bar · Channel · Instrument | make sectional (`SEL`) |
| SONG, structured | Pattern tile · Role instrument · Tempo · Form | open pattern (`SEL`) · tile = `EDIT`+K1 · `+` tile = `SEL` adds a section (asks first) · section = SELECT knob, rename = `EDIT`+SELECT knob, role = ALGORITHM knob |
| SEQUENCE, classic | Tile pattern · Octave · Bind seq · — | add next pattern (`SEL`) · remove `EDIT`+`SEL`, move `EDIT`+cursor · PAGE = channel lane |
| SEQUENCE, structured | Tile pattern · — · — · — | add pattern (`SEL`, asks which) · remove `EDIT`+`SEL`, move `EDIT`+cursor · PAGE = channel lane |
| PATTERN | Note · Length · Pattern · Effect | clear step (`SEL`) · rename `EDIT`+K3, note's instrument `EDIT`+K4, hold `EDIT`+`SEL`, stay `EDIT`+key |
| INSTRUMENT | Duty / Level / Period · Sample / Wave vol / Preset · Width / Level / Period / Length · — | use for channel (`SEL`); `EDIT`+cursor = wave sample; `EDIT`+SEL = new, `EDIT`+K3 = rename, `EDIT`+K4 = delete |
| MIX | Level · Mute · Solo · Channel | mute (`SEL`) · solo `EDIT`+`SEL` |

Detail pages (`ENV`, `LFO`, `FX`, `ARP`, `GLO`) are listed further down.

![Sequence screen, classic song](ui/screenshots/sequence.png)

## Song screen — the song's structure

The Song screen has two faces. A **classic** song (`channel N => inst X seq Y`) shows a
notice plus the four channel lanes; a **structured** song (`section`, `form`,
`channel auto`) shows the form and the four role lanes.

| Song type | Displayed as | What you edit |
|-----------|--------------|---------------|
| classic | `CLASSIC SONG` + `SEL = BUILD` + 4 lanes (`1 LEAD`, …) | tempo, steps/bar, channel, channel instrument |
| structured | `FORM F1` tiles + `MEL` / `HARM` / `BASS` / `PERC` lanes | sections, roles, pattern tiles, role instruments |

![Classic song — the Song screen before conversion](ui/screenshots/song-classic.png)

**Converting.** On a classic song press `SEL`: the composer builds one section with a part per
channel role (`mel`/`harm`/`bass`/`perc`), a one-section form, and the `channel auto` binding —
then switches the screen to the builder (`STRUCTURED: SECTIONS = CURSOR KNOB`). Everything you
wrote keeps playing.

**The builder (structured songs).** The two movement knobs move the grid; the four K-knobs
edit the cell under the cursor.

- **SELECT knob (CURSOR)** — walk the form's section tiles, including the trailing `+`. The `+` is
  a real stop: turning onto it changes nothing, and `SEL` there asks `NEW SECTION?` (the same
  confirm card as a new pattern) before a section is added.
- **ALGORITHM knob (PAGE)** — pick `MEL`, `HARM`, `BASS` or `PERC` (the Game Boy Beginner-Mode
  roles).
- **K1 Pattern** — a plain turn only *moves* the tile cursor across the lane's tiles and the
  trailing `+` slot. `EDIT`+K1 changes the selected tile's pattern, or appends a tile when
  the `+` slot is selected. Navigation never edits and editing never navigates, so every
  tile of a multi-tile role stays reachable.
- **`EDIT` + the SELECT knob** renames the section under the cursor (`RENAME SECTION`, the same
  character wheel as a pattern rename); every form that lists it follows the new name.
- **K2 Instrument** — the instrument the role's channel plays (the
  `channel auto form … inst=…` list). Songs without `channel auto` answer
  `K2: UNUSED HERE`.
- **K3 Tempo** — the song's tempo, right where you need it while arranging. **K4 Form** switches
  the form the builder shows when the song has more than one (`form f1 …`, `form f2 …`); a
  single-form song has nothing to switch. Steps per bar lives on the `GLO` page.
- **`SEL`** opens the selected pattern on the Pattern screen; on the `+` tile it adds a section.

![Structured song — form tiles and role lanes](ui/screenshots/song-structured.png)

## Sequence screen — the order of patterns

A sequence is one channel's order list (`channel N => inst X seq Y`): pattern tiles, each
optionally transposed (`:oct(n)`). This is the **classic** face of the screen:

| Control | Job |
|---------|-----|
| `SEL` | ask which pattern to add (`ADD WHICH PATTERN?`, existing or `NEW PATTERN`) |
| `EDIT`+`SEL` | remove the tile at the cursor |
| `EDIT`+cursor | move the tile up/down the list |
| K1 | change the tile's pattern |
| K2 | transpose the tile by whole octaves (−3 … +3) |
| K3 | bind the channel to a different sequence (advanced — normally leave it alone) |
| cursor | the tile within the lane (the row scrolls to follow) |
| PAGE | the channel lane (moves down the four lanes) |
| K4 | `UNUSED HERE` — the lane is moved with PAGE |

On a **structured** song the Sequence screen shows the current section's role part instead, and
the strip says so: `K1` changes the tile's pattern, while `K2`, `K3` and `K4` read
`UNUSED HERE` — a section part carries no per-tile transposition and is not bound by hand.
`SEL`, `EDIT`+`SEL` and `EDIT`+cursor work as above.

![Sequence screen of a structured song](ui/screenshots/sequence-structured.png)


## Pattern screen — the notes

The header shows the pattern name, `<CHn> <instrument>` (the instrument the pattern plays
with) and the page. The grid is eight cells per row; the trailing outlined `+` cell is the
append slot one past the last step.

![Pattern screen](ui/screenshots/pattern.png)

| Cell | Looks like |
|------|------------|
| Note | green, note name (`C4`), a black **length bar** along the bottom edge that grows with `LEN` |
| Held step | teal, black continuation bar — the note's length spans these cells |
| Hit | magenta, the instrument name (`HAT`) |
| Hold `-` | grey with a short line |
| Rest | dim with a dot |
| Append slot | outlined `+` |

Note and hit cells can carry up to **three badge chips**, each a colour core in a black
ring so it stays readable on green:

| Slot | Chip | Means |
|------|------|-------|
| 1 | red | effect on the note (`C4<vib1>`) |
| 2 | white | instrument switch (`inst lead` before the note) |
| 3 | yellow | volume override (`vol:9` before the note) |

The same chips repeat as a legend under the grid; the selected step is boxed in yellow and
its note / length / effect are echoed below.

**Editing.** Note keys write a note and advance the cursor by the note's length (hold
`EDIT` while striking a key to stay in place). K1 nudges the note by a semitone — on an
empty step it writes a note instead. K2 sets the length (1–64 steps), K4 the effect, K3
walks the song's patterns. `SEL` clears the step to a rest, `EDIT`+`SEL` makes it a held
step.

`LENGTH` and `EFFECT` apply only to a note's **first** step: on a rest you get
`STEP IS NOT A NOTE`, inside a held note `INSIDE A LONGER NOTE` — edit the note's first
step instead.

**Patterns.** New patterns are `p<N>`. Turning K3 **past the last pattern asks first**:
a `NEW PATTERN?` card appears and nothing is created until you press `SEL` (yes);
`HOME` cancels and other keys are ignored, so scrolling through the list never piles up
empty patterns.

![The NEW PATTERN? confirmation](ui/screenshots/dialog-new-pattern.png)

**Renaming.** A pattern's name is its `.bax` identity (`pat <name> = …`). Hold `EDIT` and
turn K3: the `RENAME PATTERN` card opens with the current name and a caret on the last
character. K1/K3 cycle the character (letters, digits, `_`), cursor/K2 move the caret,
`SEL` accepts, `HOME` cancels. Names are refused when empty, starting with a digit,
containing anything else, or already used (`NAME ALREADY IN USE`). Every reference follows
the rename — sequences, section role parts and `channel N => pat …` — so the song keeps
playing the same pattern.

![The RENAME PATTERN dialog](ui/screenshots/dialog-rename.png)

**Which instrument sounds.** The channel default is set on the Song screen (classic, K4) or
by picking an instrument on the Instrument screen and pressing `SEL`. `EDIT`+K4 on a note
cycles that note's **own** switch (written `inst <name>`; marked `(OWN)` in the header and
with the white chip in the cell); keep turning past the last instrument to go back to the
channel default. A struck key always sounds: the note's own switch, else the hit under the
cursor, else the channel default, else the first instrument in the song.

**Auditioning.** `PLAY` on the Pattern screen toggles **pattern solo** — the header shows
`SOLO` and that pattern loops until you press `PLAY` again. Anywhere else `PLAY` plays the
whole song.

## Instrument screen

The same page for every voice: the **SELECT knob (`CURSOR`)** picks the instrument one at a
time and the **ALGORITHM knob (`PAGE`)** jumps 8 through the list, clamped; the header shows
the position and the page block when the song has more than eight instruments (e.g.
`9/10 P2/2`), and the voice label is right-aligned so long names cannot overwrite it.
`SEL` assigns the selected instrument to the channel.

| Voice | K1 | K2 | K3 | K4 |
|-------|----|----|----|----|
| Pulse 1 / 2 | Duty (12.5 / 25 / 50 / 75 %) | Level (envelope start 0–15) | Period (0–7) | `UNUSED HERE` |
| Wave | Sample under the cursor | Wave vol (0 / 25 / 50 / 100 %) | Preset picker (11 default waves) | `UNUSED HERE` |
| Noise | Width (7 = metallic, 15 = white) | Level (envelope start 0–15) | Period (0–7) | Length (NR41, `OFF` / 0–63) |

Values appear **once**, in the K1–K4 strip; the graph above is the visual. It previews the
**envelope** (level → direction → period) for pulse and noise, with a small rail for the four
duty stops (pulse) or the two widths (noise). **K2** is that envelope's start level and **K3**
its period, because on a Game Boy pulse/noise channel the volume IS the hardware envelope —
BeatBax does not render a separate constant `vol=` on these voices (it is kept for round-trip
only, but not re-synthesised). **LENGTH** is only shown on noise (`K4`, the NR41 counter); a
pulse or wave `length=` is also preserved but not rendered. On a wave instrument the graph is
the wave with a **dim sample cursor**: `K1` edits that sample and `EDIT`+`CURSOR` moves it;
`ENV` is the full editor with a bright cursor.

![Instrument screen — pulse](ui/screenshots/instrument.png)
![Instrument screen — wave](ui/screenshots/instrument-wave.png)
![Instrument screen — noise](ui/screenshots/instrument-noise.png)

**Sweep (Pulse 1).** Press `ENV` on a Pulse 1 instrument: the graph has two tabs,
**ENVELOPE** and **SWEEP**, with the active one filled. `SEL` switches between them (and the title
bar changes too, so the page never reads as an envelope while you are editing the sweep):
`K1` time (0–7), `K2` mode (`OFF` / `UP` / `DOWN`), `K3` shift (0–7). The graph is a stepped
sweep ladder, not an amplitude envelope. Edits are **live** and the note keys audition the
change; `SEL` switches back to `ENVELOPE`, `HOME` returns to the Instrument screen. Pulse 2 has
no hardware sweep.

**Wave presets.** `K3` on the wave Instrument page (or `K3`/`SEL = WAVE LIST` on `ENV`) opens
**PICK WAVE**: the 11 default waves of hUGETracker (public domain), each with a shape preview —
`PULSE 12`, `PULSE 25`, `SQUARE`, `PULSE 75`, `SAW`, `TRIANGLE`, `SINE`, `BUZZ`, `ORGAN`,
`HARMONIC`, `METAL`. Choosing a different shape asks `REPLACE WAVE?` because hand edits will be
lost (`SEL` = replace, `HOME` = keep). A wave that does not match a preset shows `CUSTOM`.

![PICK WAVE](ui/screenshots/dialog-pick-wave.png)
![REPLACE WAVE?](ui/screenshots/dialog-confirm-wave.png)

**New / rename / delete.** Turn `CURSOR` past the last instrument (or hold `EDIT` and press
`SEL`) and the card asks for a **type**: `PULSE1`, `PULSE2`, `WAVE` or `NOISE`. `CURSOR`/`K1`/
`K2`/`PAGE` pick the type, `SEL` creates, `HOME` cancels. It adds `INST1`, `INST2`, … (pulse
duty 50 ; wave default triangle ; noise width 15) and selects it. `PAGE` only clamps. On the
Instrument page `EDIT`+`K3` renames the instrument (every reference follows the new name) and
`EDIT`+`K4` asks before deleting — an instrument still referenced by a channel, a pattern or a
seq override is refused with `INSTRUMENT IS IN USE`.

The envelope graph (`ENV`) shows the hardware envelope of a pulse/noise instrument; on a wave
instrument `ENV` is the wave editor (`K1` sample, `K2` wave vol, `K3` preset picker, `CURSOR`/`PAGE`
move the samples). A long instrument name is truncated with `..` and never reaches the voice
label:

![Long instrument name](ui/screenshots/instrument-long-name.png)
![SWEEP view](ui/screenshots/sweep-view.png)
![Instrument type picker](ui/screenshots/dialog-new-instrument.png)

## Mix screen

Level, mute and solo per channel. Mute and solo are **transient**: they are never written
to the song (`MUTE/SOLO: NOT SAVED` on the screen), so the file always keeps every channel.

| Control | Job |
|---------|-----|
| K1 | channel level: a **wave** channel's level is its wave volume; pulse/noise use the hardware envelope's start level (`env.level`), since a plain `vol=` is not rendered on those voices |
| K2 | mute / unmute |
| K3 | solo / unsolo (exclusive — one channel at a time, overrides mute) |
| K4 / cursor | channel |
| `SEL` | mute |

![Mix screen](ui/screenshots/mix.png)


## Detail pages

Jump buttons open these from any screen; `HOME` returns to the screen you came from.

| Button | Page | K1 / K2 / K3 / K4 | `SEL` |
|--------|------|-------------------|-------|
| `ENV` | Envelope | Level / Direction / Period / `UNUSED HERE` | `SWEEP` (Pulse 1) / `DONE` |
| `ENV` (sweep) | Sweep | Time / Mode / Shift / `UNUSED HERE` | `ENVELOPE` |
| `ENV` (wave) | Wave draw | Sample / Wave vol / Preset picker / `UNUSED HERE` | `WAVE LIST` |
| `LFO` | Vibrato | Depth / Rate / Waveform / Effect | new vibrato |
| `FX` | Effects | Effect / Step / Pattern / Note | apply the effect to the note |
| `ARP` | Arpeggio | Semi 1 / Semi 2 / Semi 3 / Effect | new arpeggio |
| `GLO` | Song settings | Tempo / Steps-bar / Root / Mode | **NEW SONG** |

**Envelope.** `Level` 0–15, `Direction` up / down / flat, `Period` 0–7 — the Game Boy
hardware envelope. The graph on the instrument page redraws as you turn.

![Envelope page](ui/screenshots/envelope.png)
![Wave draw page — PAGE walks 16 samples](ui/screenshots/envelope-wave.png)

**Wave draw** (the `ENV` page of a wave instrument). The wave channel plays 16 or 32 4-bit
samples and the page draws them **all**, with the selected one outlined. K1 sets that sample,
the **cursor knob** walks them one at a time and the **PAGE knob jumps 16**, K2 the wave
volume. K3 opens **PICK WAVE** (the 11 hUGETracker defaults), and `SEL` = `WAVE LIST`; choosing
a different shape asks `REPLACE WAVE?` so hand edits are not lost. Selecting the page jumps the
cursor back to sample 0. A pulse or noise instrument has no wave list there, so `CURSOR`/`PAGE`
answer `UNUSED HERE` (the envelope/sweep page uses `SEL` instead).

**Vibrato / Arpeggio.** `LFO` shapes the selected vibrato (`Depth`, `Rate`,
`Waveform`), `ARP` the selected arpeggio (three semitone offsets, `OFF` = unused);
portamento and bend are preset and not editable on the device. `SEL` on those pages creates
a new effect of that kind.

**Effects.** `FX` lists every named effect in the song plus `(NONE)` and
`NEW VIBRATO / ARPEGGIO / PORTAMENTO / BEND`. `SEL` applies the selection to the note at the
cursor and returns to the Pattern screen; picking a `NEW …` entry creates the effect *and*
applies it in one press. On the Pattern screen, K4 cycles a note's effect through the ones
that already exist.

![Effects picker](ui/screenshots/effects.png)

```bax
effect wobble = vib:6,4        # LFO: rate 6, depth 4
effect spark  = arp:4,7        # ARP: root, +4, +7
effect slide  = port:16        # portamento, preset
effect riser  = bend:12,linear # bend, preset
```

**Song settings** (`GLO`). `Tempo` 30–300 BPM, `Steps-bar` 1–64, `Root` (12 note names,
`OFF`), `Mode` (major, minor, dorian, phrygian, lydian, mixolydian, locrian, blues,
chromatic). `SEL` twice within four seconds starts a **NEW SONG**: four instruments
(`lead`, `harmony`, `bass`, `hat`), four empty patterns `p1`–`p4`, four sequences `s1`–`s4`,
and the demo song is gone.

![Song settings](ui/screenshots/settings.png)

## How the screens map to `.bax`

Everything you do on the device is a `.bax` construct. Nothing exists only in the UI.

| On the device | In the file |
|---------------|-------------|
| Song screen, K1/K2 | `bpm`, `stepsPerBar` |
| Song screen, K4 (classic) | `channel N => inst <name> …` |
| Song builder, K1/K2/K3 | `form` + `section { mel = … harm = … bass = … perc = … }` |
| Song builder, K4 | `channel auto form <f> inst=…` |
| Sequence tiles | `seq <name> = <pat>[:oct(n)] …`, `channel N => seq <name>` |
| Pattern cells | `pat <name> = C4:2 . - …`, `inst <name>`, `vol:<n>`, `C4<effect>` |
| Pattern K2 length | `<note>:<duration>` |
| `EDIT`+K4 switch | `inst <name>` before the note |
| Instrument screen | `inst <name> type=… duty=… env=… vol=… length=…` |
| Envelope / wave page | `env=gb:<level>,<dir>,<period>`, `wave=[…]`, `volume=` |
| Vibrato / arpeggio pages | `effect <name> = vib:<rate>,<depth>`, `arp:<a>,<b>[,<c>]` |
| Mix K1 | the channel instrument's `vol` |

Reference for the whole language surface: [`docs/song-model.md`](song-model.md).

## Limits and current state

| Topic | Today |
|-------|-------|
| Status | features 001–005, 008, 009, 010, 012 complete; 006 (store/USB) and 007 (live record) are drafts |
| `SAVE` | stub — `SAVE: NEEDS STORE (006)`; nothing is written to flash yet |
| `REC` | stub — `REC: COMING IN 007` |
| Song size | 224 KiB pool; larger songs are refused (`song exceeds device memory`) |
| Instrument / effect count | up to 255 each (one-byte indices in the song blob) |
| Chips | Game Boy only; `chip nes` and friends are refused by name |
| Tempo / steps | BPM 30–300, 1–64 steps per bar, up to 256 steps in a pattern |
| Not saved | mute / solo, master volume, octave shift, the coarse/fine step setting |
| Compile time | a large pattern set is compiled on `PLAY`; the full-song latency is still unmeasured on hardware |

## Every page, one screenshot each

| Page | Frame |
|------|-------|
| Song (classic / structured) | `song-classic.png`, `song-structured.png` |
| Sequence (classic / structured) | `sequence.png`, `sequence-structured.png` |
| Pattern | `pattern.png` (all three badge chips on step 4) |
| Pattern dialogs | `dialog-new-pattern.png`, `dialog-rename.png` |
| Instrument | `instrument.png`, `instrument-wave.png`, `instrument-noise.png`, `instrument-long-name.png`, `instrument-structured.png` |
| Wave picker / SWEEP / new & delete | `dialog-pick-wave.png`, `dialog-confirm-wave.png`, `sweep-view.png`, `dialog-new-instrument.png`, `dialog-delete-instrument.png` |
| Mix | `mix.png`, `mix-structured.png` |
| Envelope / wave draw | `envelope.png`, `envelope-wave.png` |
| Vibrato / Arpeggio | `vibrato.png`, `arpeggio.png` |
| Effects | `effects.png` |
| Song settings | `settings.png` |
| Help card | `help.png` |

All in [`docs/ui/screenshots/`](ui/screenshots/README.md), with device-side captures from
`fm1-emu` in [`emulator/`](ui/screenshots/emulator/). Text previews of the same pages are in
[`docs/ui/screens.md`](ui/screens.md).

## Related documents

- [BeatBax FM-1 tutorial](beatbax-fm1-tutorial.md) — the same material as a course
- [`docs/ui/controls-matrix.md`](ui/controls-matrix.md) — every control × every page (generated)
- [`docs/song-model.md`](song-model.md) — the supported `.bax` surface
- [`docs/engine.md`](engine.md) — the on-device engine and its memory budget
- [`docs/renderer.md`](renderer.md) — the fixed-point Game Boy renderer
- [`docs/emulator.md`](emulator.md) — running the image before you flash it
- [`docs/hardware/recovery.md`](hardware/recovery.md) — if something goes wrong
- BeatBax itself: [github.com/kadraman/beatbax](https://github.com/kadraman/beatbax)

