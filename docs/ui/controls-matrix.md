# Controls matrix (feature 005)

Generated from `host/composer/controls.c` by `host/tests/composer/test_composer --matrix`
(`make controls-matrix`). Do not edit by hand: change `controls.c` and regenerate.
`tools/test-composer` checks that every control has a job (or an explicit "unused here")
on every page.

**Hardware status:** all 14 raw ids are identified (T034, verified on a real FM-1).
The spec's PRESETS, ALGORITHM and SCL labels do not exist as buttons on the device.

**EDIT combos** (they change what a knob does, so they are not in the knob table):
Song builder `EDIT+K1` = change/append the tile's pattern; Pattern `EDIT+K3` = rename the
pattern, `EDIT+K4` = the note's own instrument switch; Mix `EDIT+SELECT` = solo,
Sequence `EDIT+SELECT` = remove tile, `EDIT+CURSOR` = move tile.

## Raw button ids

| raw id | button |
|---|---|
| 0 | OCT- |
| 1 | OCT+ |
| 2 | FX |
| 3 | SELECT |
| 4 | ENV |
| 5 | LFO |
| 6 | EDIT |
| 7 | GLO |
| 8 | HOME |
| 9 | SAVE |
| 10 | ARP |
| 11 | SEQ |
| 12 | PLAY |
| 13 | REC |

## Encoders

| id | role |
|---|---|
| 0 | K1 |
| 1 | K2 |
| 2 | K3 |
| 3 | K4 |
| 4 | CURSOR |
| 5 | PAGE |
| 6 | FINE |

## SONG (classic song)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | MAKE SECTIONAL |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | TEMPO |
| K2 | STEPS/BAR |
| K3 | CHANNEL |
| K4 | INSTRUMENT |
| CURSOR | CHANNEL |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: TEMPO, STEPS/BAR, CHANNEL, INSTRUMENT (classic song)

## SONG (structured song)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | OPEN PATTERN / ADD (+) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | PATTERN (+K1) / RENAME (+CURSOR) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | PATTERN |
| K2 | INSTRUMENT |
| K3 | TEMPO |
| K4 | FORM |
| CURSOR | SECTION |
| PAGE | ROLE |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: PATTERN, INSTRUMENT, TEMPO, FORM (structured song)

## SEQUENCE (classic song)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | ADD TILE |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | REMOVE (+SELECT); MOVE (+CURSOR) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | PATTERN |
| K2 | OCTAVE |
| K3 | BIND SEQ |
| K4 | UNUSED HERE (unused here) |
| CURSOR | TILE (EDIT: MOVE) |
| PAGE | CHANNEL |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: PATTERN, OCTAVE, BIND SEQ, UNUSED HERE (classic song)

## SEQUENCE (structured song)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | ADD TILE |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | REMOVE (+SELECT); MOVE (+CURSOR) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | PATTERN |
| K2 | UNUSED HERE (unused here) |
| K3 | UNUSED HERE (unused here) |
| K4 | UNUSED HERE (unused here) |
| CURSOR | TILE (EDIT: MOVE) |
| PAGE | CHANNEL |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: PATTERN, UNUSED HERE, UNUSED HERE, UNUSED HERE (structured song)

## PATTERN

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | CLEAR STEP |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | HOLD (+SELECT); STAY (+KEY) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | NOTE |
| K2 | LENGTH |
| K3 | PATTERN |
| K4 | EFFECT |
| CURSOR | STEP |
| PAGE | PAGE OF 16 STEPS |
| FINE | FINE / COARSE STEP |
| KEYS | ENTER NOTE + AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: NOTE, LENGTH, PATTERN, EFFECT

## INSTRUMENT (pulse 1 voice)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | USE FOR CHANNEL |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | NEW (+SEL) RENAME (+K3) DELETE (+K4) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | DUTY |
| K2 | LEVEL |
| K3 | PERIOD |
| K4 | UNUSED HERE (unused here) |
| CURSOR | INSTRUMENT |
| PAGE | PAGE OF 8 INSTRUMENTS |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: DUTY, LEVEL, PERIOD, UNUSED HERE (pulse 1 voice)

## INSTRUMENT (pulse 2 voice)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | USE FOR CHANNEL |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | NEW (+SEL) RENAME (+K3) DELETE (+K4) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | DUTY |
| K2 | LEVEL |
| K3 | PERIOD |
| K4 | UNUSED HERE (unused here) |
| CURSOR | INSTRUMENT |
| PAGE | PAGE OF 8 INSTRUMENTS |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: DUTY, LEVEL, PERIOD, UNUSED HERE (pulse 2 voice)

## INSTRUMENT (noise voice)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | USE FOR CHANNEL |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | NEW (+SEL) RENAME (+K3) DELETE (+K4) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | WIDTH |
| K2 | LEVEL |
| K3 | PERIOD |
| K4 | LENGTH |
| CURSOR | INSTRUMENT |
| PAGE | PAGE OF 8 INSTRUMENTS |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: WIDTH, LEVEL, PERIOD, LENGTH (noise voice)

## INSTRUMENT (wave voice)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | USE FOR CHANNEL |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | NEW (+SEL) RENAME (+K3) DELETE (+K4) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | SAMPLE |
| K2 | WAVE VOL |
| K3 | PRESET |
| K4 | UNUSED HERE (unused here) |
| CURSOR | INSTRUMENT |
| PAGE | PAGE OF 8 INSTRUMENTS |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: SAMPLE, WAVE VOL, PRESET, UNUSED HERE (wave voice)

## MIX

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | MUTE (EDIT: SOLO) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | SOLO (+SELECT) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | LEVEL |
| K2 | MUTE |
| K3 | SOLO |
| K4 | CHANNEL |
| CURSOR | CHANNEL |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: LEVEL, MUTE, SOLO, CHANNEL

## ENVELOPE (pulse 1 envelope)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | SWEEP |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | LEVEL |
| K2 | DIRECTION |
| K3 | PERIOD |
| K4 | UNUSED HERE (unused here) |
| CURSOR | UNUSED HERE (unused here) |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: LEVEL, DIRECTION, PERIOD, UNUSED HERE (pulse 1 envelope)

## ENVELOPE (pulse 1 sweep)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | ENVELOPE |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | TIME |
| K2 | MODE |
| K3 | SHIFT |
| K4 | UNUSED HERE (unused here) |
| CURSOR | UNUSED HERE (unused here) |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: TIME, MODE, SHIFT, UNUSED HERE (pulse 1 sweep)

## ENVELOPE (pulse 2/noise envelope)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | DONE (BACK) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | LEVEL |
| K2 | DIRECTION |
| K3 | PERIOD |
| K4 | UNUSED HERE (unused here) |
| CURSOR | UNUSED HERE (unused here) |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: LEVEL, DIRECTION, PERIOD, UNUSED HERE (pulse 2/noise envelope)

## ENVELOPE (wave voice)

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | WAVE LIST |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | SAMPLE |
| K2 | WAVE VOL |
| K3 | PRESET |
| K4 | UNUSED HERE (unused here) |
| CURSOR | WAVE SAMPLE |
| PAGE | PAGE OF 16 SAMPLES |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: SAMPLE, WAVE VOL, PRESET, UNUSED HERE (wave voice)

## VIBRATO

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | NEW VIBRATO |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | DEPTH |
| K2 | RATE |
| K3 | WAVEFORM |
| K4 | EFFECT |
| CURSOR | EFFECT |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: DEPTH, RATE, WAVEFORM, EFFECT

## EFFECTS

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | APPLY EFFECT |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | EFFECT |
| K2 | STEP |
| K3 | PATTERN |
| K4 | NOTE |
| CURSOR | STEP |
| PAGE | PAGE OF 16 STEPS |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: EFFECT, STEP, PATTERN, NOTE

## ARPEGGIO

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | NEW ARPEGGIO |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | SEMI 1 |
| K2 | SEMI 2 |
| K3 | SEMI 3 |
| K4 | EFFECT |
| CURSOR | EFFECT |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: SEMI 1, SEMI 2, SEMI 3, EFFECT

## SETTINGS

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | NEW SONG |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| GLO | SONG SETTINGS PAGE |
| OCT- | OCTAVE DOWN |
| OCT+ | OCTAVE UP |
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | TEMPO |
| K2 | STEPS/BAR |
| K3 | ROOT |
| K4 | MODE |
| CURSOR | UNUSED HERE (unused here) |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: TEMPO, STEPS/BAR, ROOT, MODE
