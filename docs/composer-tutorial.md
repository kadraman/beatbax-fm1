# Making a song — step by step

A walkthrough to create a small 4-channel Game Boy loop from scratch.

## 1. Start fresh

Boot → the composer opens on the Song screen, loaded with a small demo loop.
To start a blank song: press `GLO` → `SEL` (**NEW SONG**) → `SEL` again to confirm.
You get a blank 4-channel song with four default instruments (lead, harmony, bass, hat).

## 2. Set the groove — Song screen

| Knob | What it sets |
|------|-------------|
| K1 (KNOB1) | **Tempo** (BPM) |
| K2 (KNOB2) | **Steps/bar** |
| K3 (KNOB3) | **Channel** (1–4) |
| K4 (KNOB4) | **Instrument** for that channel |

## 3. Shape the instruments — Instrument screen

`SEQ` → **Instrument**. K3 (KNOB3) picks which instrument you edit.

- **Pulse** (channels 1–2): K1 = duty, K2 = volume, K4 = length.
- **Wave** (channel 3): K1 = wave volume, K4 = length.
- **Noise** (channel 4): K1 = width, K2 = volume, K4 = length.
- **Envelope** — press `ENV`: K1 = level, K2 = direction (up/down/flat), K3 = period.
- **Wave draw** — press `ENV` on a wave instrument: K1 = sample value, **SELECT knob** = move the 32-sample column (auto-scrolls), K3 = preset (triangle/saw/square/sine).

## 4. Write the notes — Pattern screen

`SEQ` → **Pattern** (or `SEL` on Song to open the channel's pattern).

- **Keys** enter notes and advance the cursor.
- `OCT−` / `OCT+` set the octave.
- K1 (KNOB1) = **nudge note** (semitone) · K2 = **length** · K3 = **pattern** · K4 = **effect**.
- `SEL` = clear step (rest) · `EDIT`+`SEL` = hold the note.

## 5. Arrange the order — Sequence screen

`SEQ` → **Sequence** — one channel's order list of pattern tiles (what BeatBax calls `seq`).

- `SEL` = **append the next pattern** after the cursor.
- `EDIT`+`SEL` = remove a tile.
- K1 (KNOB1) = change the tile's pattern · K2 = transpose (octave).
- SELECT knob = move the cursor · K4 (KNOB4) = switch channel.

## 6. Add effects

Effects are *named* things a note references. To put one on a note:

1. On Pattern, put the cursor on the note, press `FX`.
2. `SELECT` on **NEW VIBRATO / ARPEGGIO / PORTAMENTO / BEND** (creates it *and* applies it), or on an existing effect to re-use it.
3. Shape vibrato on `LFO` (K1 depth, K2 rate, K3 waveform) and arpeggio on `ARP` (K1–K3 semitones). Port/bend are preset.

Shortcut: K4 (KNOB4) on Pattern cycles the note's effect through the existing ones.

## 7. Mix — Mix screen

`SEQ` → **Mix**. K2 = mute, K3 = solo (transient — never saved).

## 8. Play

`PLAY` compiles and plays · `PLAY` again stops/rewinds.
`MASTER` pot = output volume.

## 9. Save

`SAVE` is a stub until feature 006 (USB store / `.bax` transfer).
