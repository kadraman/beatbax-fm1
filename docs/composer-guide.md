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

`SEQ` = next screen → **Song → Pattern → Sequence → Instrument → Mix → Song**
`HOME` = back · **hold `HOME`** = help card (cycles every 2 s)

## The 5 screens — what K1–K4 edit

| Screen | K1 (KNOB1) | K2 (KNOB2) | K3 (KNOB3) | K4 (KNOB4) | `SEL` does |
|--------|-----------|------------|------------|------------|------------|
| SONG | Tempo | Steps/bar | Channel | Instrument | open channel |
| PATTERN | Note | Length † | Pattern | Effect † | clear step |
| SEQUENCE | Pattern | Octave | BIND SEQ | Channel | add next pat |
| INSTRUMENT | Duty · WaveVol · Width | Volume | Instrument | Length | use for channel |
| MIX | Level | Mute | Solo | Channel | mute |

† Pattern **Length** and **Effect** apply only to a note's *first* step — on a rest you get "STEP IS NOT A NOTE", inside a held note "INSIDE A LONGER NOTE" (edit the note's first step instead).

**Sequence** = one channel's order list (`channel N => inst X seq Y`): a list of pattern tiles, each optionally transposed (`:oct(n)`). `SEL` appends the *next* pattern after the cursor; `EDIT`+`SEL` removes a tile; the SELECT knob moves the cursor. K3 **BIND SEQ** re-binds the channel to a different sequence (advanced — normally leave it alone).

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
