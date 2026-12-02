# Controls matrix (feature 005)

Generated from `host/composer/controls.c` by `host/tests/composer/test_composer --matrix`
(`make controls-matrix`). Do not edit by hand: change `controls.c` and regenerate.
`tools/test-composer` checks that every control has a job (or an explicit "unused here")
on every page.

**Hardware status:** only raw ids 0 (OCT-), 1 (OCT+) and 12 (PLAY) are known. The other
button ids are unidentified until task T034 (`docs/hardware/checklist-005.md`), so those
buttons cannot yet be pressed on the device. This table is the design, not a hardware result.

## Raw button ids

| raw id | button |
|---|---|
| 0 | OCT- |
| 1 | OCT+ |
| 2 | unidentified (T034) |
| 3 | unidentified (T034) |
| 4 | unidentified (T034) |
| 5 | unidentified (T034) |
| 6 | unidentified (T034) |
| 7 | unidentified (T034) |
| 8 | unidentified (T034) |
| 9 | unidentified (T034) |
| 10 | unidentified (T034) |
| 11 | unidentified (T034) |
| 12 | PLAY |
| 13 | unidentified (T034) |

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
| PRESETS | INSTRUMENT LIST |
| SELECT | OPEN CHANNEL IN PATTERN |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| PRESETS | INSTRUMENT LIST |
| SELECT | CLEAR STEP |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| PRESETS | INSTRUMENT LIST |
| SELECT | ADD TILE |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| PRESETS | INSTRUMENT LIST |
| SELECT | USE FOR CHANNEL |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| PRESETS | INSTRUMENT LIST |
| SELECT | MUTE (EDIT: SOLO) |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| PRESETS | INSTRUMENT LIST |
| SELECT | USE FOR CHANNEL |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| PRESETS | INSTRUMENT LIST |
| SELECT | NEXT WAVE PRESET (WAVE) |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| K4 | INSTRUMENT |
| CURSOR | WAVE SAMPLE (WAVE) |
| PAGE | UNUSED HERE (unused here) |
| FINE | FINE / COARSE STEP |
| KEYS | AUDITION |
| MASTER | OUTPUT LEVEL |

K1-K4 labels: LEVEL, DIRECTION, PERIOD, INSTRUMENT (pulse voice)

## VIBRATO

| control | job |
|---|---|
| SEQ | NEXT SCREEN |
| HOME | BACK (HOLD: HELP) |
| PRESETS | INSTRUMENT LIST |
| SELECT | NEW VIBRATO |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| PRESETS | INSTRUMENT LIST |
| SELECT | APPLY EFFECT |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| PRESETS | INSTRUMENT LIST |
| SELECT | NEW ARPEGGIO |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| PRESETS | INSTRUMENT LIST |
| SELECT | SCALE ON / OFF |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
| PRESETS | INSTRUMENT LIST |
| SELECT | UNUSED HERE (unused here) |
| ALGORITHM | UNUSED ON GAME BOY (unused here) |
| ENV | ENVELOPE PAGE |
| LFO | VIBRATO PAGE |
| FX | EFFECT PICKER |
| ARP | ARPEGGIO PAGE |
| SCL | SCALE PAGE |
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
