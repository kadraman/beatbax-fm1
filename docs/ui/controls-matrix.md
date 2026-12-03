# Controls matrix (feature 005)

Generated from `host/composer/controls.c` by `host/tests/composer/test_composer --matrix`
(`make controls-matrix`). Do not edit by hand: change `controls.c` and regenerate.
`tools/test-composer` checks that every control has a job (or an explicit "unused here")
on every page.

**Hardware status:** all 14 raw ids are identified (T034, verified on a real FM-1).
The spec's PRESETS, ALGORITHM and SCL labels do not exist as buttons on the device.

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

## SONG

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | OPEN CHANNEL IN PATTERN |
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

K1-K4 labels: TEMPO, STEPS/BAR, CHANNEL, INSTRUMENT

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

## CHAIN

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
| K3 | SEQUENCE |
| K4 | CHANNEL |
| CURSOR | TILE (EDIT: MOVE) |
| PAGE | PAGE OF 8 TILES |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: PATTERN, OCTAVE, SEQUENCE, CHANNEL

## INSTRUMENT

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
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | DUTY |
| K2 | VOLUME |
| K3 | INSTRUMENT |
| K4 | LENGTH |
| CURSOR | INSTRUMENT |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: DUTY, VOLUME, INSTRUMENT, LENGTH (pulse voice)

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

## INSTRUMENTS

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
| EDIT | UNUSED HERE (unused here) |
| PLAY | PLAY / STOP |
| REC | REC (NOT YET: 007) |
| SAVE | SAVE (NOT YET: 006) |
| K1 | INSTRUMENT |
| K2 | DUTY |
| K3 | VOLUME |
| K4 | CHANNEL |
| CURSOR | HIGHLIGHT |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: INSTRUMENT, DUTY, VOLUME, CHANNEL

## ENVELOPE

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | NEXT WAVE PRESET (WAVE) |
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
| K4 | UNUSED HERE |
| CURSOR | WAVE SAMPLE (WAVE) |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: LEVEL, DIRECTION, PERIOD, UNUSED HERE (pulse voice)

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

## SCALE

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | SCALE ON / OFF |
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
| K1 | ROOT |
| K2 | MODE |
| K3 | TEMPO |
| K4 | STEPS/BAR |
| CURSOR | UNUSED HERE (unused here) |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: ROOT, MODE, TEMPO, STEPS/BAR

## SETTINGS

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| SELECT | UNUSED HERE (unused here) |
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
