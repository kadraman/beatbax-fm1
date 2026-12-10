# BeatBax FM-1 — Composer Quick Guide

Game Boy chiptune composer · one `.bax` song · fully graphical (no text editor) · 240×240 panel

## The panel

```
  MASTER      SELECT          ┌───────────────┐    KNOB1   KNOB2   KNOB3   KNOB4
  (volume)    = CURSOR        │    SCREEN     │    = K1    = K2    = K3    = K4
              (move)          └───────────────┘
  PRESETS     ALGORITHM
  = FINE      = PAGE
```

- **KNOB1–KNOB4** = the four parameter knobs **K1–K4** (their job is labelled on-screen).
- **SELECT** knob = cursor/select · **ALGORITHM** knob = page/scroll · **PRESETS** knob = fine/coarse step (×5).
- **MASTER** pot = output volume (does not change the song).
- **Buttons (14):** `OCT− OCT+ SEQ HOME EDIT PLAY REC SAVE` — nav/transport
  `FX SEL ENV LFO ARP GLO` — jump to pages
- **Keys (27):** audition; on the Pattern screen they enter notes.

## Navigate

`SEQ` = next screen → **Song → Sequence → Pattern → Instrument → Mix → Song**
`HOME` = back · **hold `HOME`** = help card for the current screen (knob jobs + the page's extra gesture)

## The title bar (top row of every screen)

| Item | Left → right on the blue bar | Meaning |
|------|------------------------------|---------|
| Page name | `SONG`, `PATTERN`, … | which screen you are on |
| `EDIT` | black text on an orange chip, only while held | the modifier is down: knobs and note keys do their secondary job |
| Octave shift | `OCT+0` | note entry / audition is transposed by whole octaves (`OCT+0` = written pitch, `OCT-1` = one down, up to `OCT±3`); not part of the song |
| Transport | ▶ `PLAY` (green) / ■ `STOP` (grey) | the song (or soloed pattern) is running / stopped |

## The 5 screens — what K1–K4 edit

| Screen | K1 (KNOB1) | K2 (KNOB2) | K3 (KNOB3) | K4 (KNOB4) | `SEL` does |
|--------|-----------|------------|------------|------------|------------|
| SONG | Tempo (classic) / Section (structured) | Steps/bar (classic) / Role (structured) | Channel (classic) / Pattern (structured) | Instrument (both) | make sectional / open pattern |
| SEQUENCE | Pattern | Octave | BIND SEQ | Channel | add next pat |
| PATTERN | Note | Length † | Pattern * | Effect † | clear step |
| INSTRUMENT | Duty · WaveVol · Width | Volume | Instrument | Length | use for channel |
| MIX | Level | Mute | Solo | Channel | mute |

† Pattern **Length** and **Effect** apply only to a note's *first* step — on a rest you get "STEP IS NOT A NOTE", inside a held note "INSIDE A LONGER NOTE" (edit the note's first step instead).

\* **Patterns.** `K3` walks the song's patterns. Turning it **past the last pattern asks first** — a `NEW PATTERN?` dialog appears and nothing is created until you press `SEL` (yes); `HOME` cancels, and any other key is ignored, so scrolling through the pattern list never piles up empty patterns. Confirming adds an empty 16-step pattern named `p<N>`, which becomes the one you are editing.

**Naming / renaming a pattern.** A pattern's name is its `.bax` identity (`pat <name> = …`); new ones are `p<N>`. To rename: on the Pattern screen hold `EDIT` and turn `K3` → the `RENAME PATTERN` dialog opens with the current name and a caret on the last character. `K1`/`K3` cycle the character at the caret (letters, digits, `_`), `CURSOR`/`K2` move the caret, `SEL` accepts, `HOME` cancels. A name is refused if it is empty, starts with a digit, contains anything else, or is already used ("NAME ALREADY IN USE"). Every reference follows the rename — sequences, section role parts and `channel N => pat …` lists — so the song keeps playing the same pattern.

**Which instrument sounds.** The Pattern header shows `<CHn> <instrument>` — the instrument the pattern plays with. Hold `EDIT` + `K4` to cycle the note's **own** instrument switch (written as `inst <name>` before the note, marked `(OWN)` in the header and with the white `INST` chip in the cell); keep turning past the last instrument to go back to the channel default. The channel default itself is set on the Song screen (`K4` on a classic song) or by picking an instrument on the Instrument screen and pressing `SEL`. A struck note key always sounds: it uses the note's own switch, else the hit under the cursor, else the channel default, else the first instrument in the song.

**Auditioning.** Note keys sound the note you are placing. `PLAY` on the Pattern screen toggles **pattern solo**: the screen shows `SOLO` in the header and plays only that pattern, looping until you press `PLAY` again; on any other screen `PLAY` plays the whole song.

**Pattern cell legend** (canvas screen):

| Cell | Looks like |
|------|------------|
| Note | green, note name (`C4`), a black **length bar** along the bottom edge whose width grows with `LEN` |
| Held step | teal, black continuation bar — the note's length spans these cells |
| Hit | magenta, the instrument name (`HAT`) |
| Hold `-` | grey with a short line |
| Rest | dim with a dot |
| Append slot | outlined `+` (one past the last step) |

Note/hit cells can show up to **three badge chips** in fixed slots, left to right — each a colour core in a black ring so it stays readable on green:

| Slot | Chip | Means |
|------|------|-------|
| 1 | red | effect on the note (`C4<vib1>`) |
| 2 | white | instrument switch (`inst lead` before the note) |
| 3 | yellow | volume override (`vol:9` before the note) |

The same chips are repeated as a legend under the grid. The selected step is boxed in yellow and its note / length / effect are echoed under the grid.

**Sequence** = one channel's order list (`channel N => inst X seq Y`): a list of pattern tiles, each optionally transposed (`:oct(n)`). `SEL` appends the *next* pattern after the cursor; `EDIT`+`SEL` removes a tile; the SELECT knob moves the cursor. K3 **BIND SEQ** re-binds the channel to a different sequence (advanced — normally leave it alone).

**Song screen** (feature 012): on a **classic** song (channels → seq), shows a notice and the lane overview. `SEL` converts to **structured** (sections + form + channel auto), where the Song screen shows the form (section tiles) and the selected section's four role lanes (mel/harm/bass/perc). K1 cycles sections, K2 picks a role, K3 moves the pattern cursor across the lane's tiles and its trailing `+` slot (navigation only), `EDIT`+`K3` changes the selected tile's pattern — or appends a tile when the `+` slot is selected — and K4 picks that role's **channel instrument** (the `channel auto form … inst=a|b|c|d` list). `SEL` opens the selected pattern in the Pattern screen.

## Detail pages (jump buttons)

| Button | Page | K1 / K2 / K3 / K4 |
|--------|------|-------------------|
| `ENV` | Envelope | Level / Direction / Period / — |
| `ENV` (wave) | Wave draw | Sample / Wave vol / Preset / — |
| `LFO` | Vibrato | Depth / Rate / Waveform / Effect |
| `FX` | Effects | Effect / Step / Pattern / Note |
| `ARP` | Arpeggio | Semi1 / Semi2 / Semi3 / Effect |
| `GLO` | Song settings | Tempo / Steps-bar / Root / Mode · **`SEL` = NEW SONG** |

**Effects:** `FX` lists all named effects plus **NEW VIBRATO / ARPEGGIO / PORTAMENTO / BEND** — `SELECT` applies (or creates-and-applies) to the note at the cursor. Shape vibrato on `LFO` and arpeggio on `ARP` (port/bend are preset, not editable). On Pattern, K4 (KNOB4) cycles a note's effect.

## Buttons, combos & sequences

- `PLAY` play / stop · `OCT−`/`OCT+` octave · `EDIT` hold = modifier · `SAVE`/`REC` = stubs (006/007)
- **`EDIT` + `SEL`** = context action (hold note / remove tile / solo)
- **`EDIT` + SELECT knob** = move tile (Sequence)
- **`SEL` on GLO** = **NEW SONG** (press `SEL` twice to confirm)

## Tips

- Keys audition on every screen; on **Pattern** they enter a note and advance the cursor.
- K3 (KNOB3) picks the channel on Song; the **SELECT** knob moves the cursor everywhere.
- **PRESETS** knob toggles coarse/fine step — turn it, then a K knob to step ×5.
- The **wave editor is 32 samples** and scrolls: SELECT knob moves the sample, the window auto-scrolls.
- Names on the panel (SELECT, ALGORITHM, PRESETS) are the hardware labels — ignore them and use the on-screen K1–K4 strip.
