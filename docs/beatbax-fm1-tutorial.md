# BeatBax FM-1 Tutorial — build your first song

*A hands-on course in twelve short lessons. No music theory needed, no computer needed —
just the FM-1, a pair of headphones and about an hour.*

By the end you will have written a four-channel Game Boy loop: a melody, a harmony, a bass
line and drums, all in order, with an effect on one note. You will know every screen of the
composer and how each thing you did on the device appears in the `.bax` song file.

If you would rather look things up than be taught, use the
[Composer Guide](beatbax-fm-guide.md) instead — it is the reference for the same material.

## Before you start

- An M-VAVE FM-1 with the BeatBax FM-1 composer firmware installed
  ([build and flash instructions](../firmware/README.md)).
- Headphones or a speaker connected to the FM-1, with the volume down at first.
- Forty-five to sixty minutes. Lessons 1–5 are one sitting; 6–12 are another.
- Nothing to write down: the device keeps the song in memory while it is on.

**Read this once:** the composer boots with a demo song (*Grassland Dash*). Lesson 2
replaces it with a blank song. `SAVE` does not work yet (feature 006), so the only way back
to the demo is to switch the FM-1 off and on again. Nothing you type can break the device.

## How to read a lesson

Each lesson has the same shape:

| Part | Meaning |
|------|---------|
| **Goal** | what you will have when the lesson is done |
| **Do this** | numbered steps, in order |
| **You should see** | the screen that proves it worked (with a screenshot) |
| **If it does not work** | the two or three usual causes |
| **Checkpoint** | the state you should be in before starting the next lesson |

Three words recur, so here they are in plain English:

- An **instrument** is a sound recipe: waveform, volume, envelope, length.
- A **pattern** is a short grid of steps — the notes or hits one channel plays.
- A **sequence** is a list of patterns in the order a channel plays them.

The composer draws one thing per screen, and every screen prints **K1 K2 K3 K4** and what
those four knobs (the `KNOB1`–`KNOB4` knobs) do there, with the current value on the right.
That strip is your map: read it whenever you are lost. Hold `HOME` for the full help card.

## Lesson 1 — Meet the instrument

**Goal:** find every control by touch and hear the demo song.

1. Switch the FM-1 on and wait for the screen (a second or so). The composer always starts
   on the **Song** screen.
2. Press `PLAY`. The demo song plays. Press `PLAY` again to stop.
3. Look along the blue bar at the top: the page name on the left (`SONG`), `OCT+0`, and the
   transport on the right — `■ STOP` while silent, `▶ PLAY` (green) while running.
4. Press `SEQ` five times and watch the page name change each time:
   **Song → Sequence → Pattern → Instrument → Mix →** back to **Song**.
5. Hold `HOME` for about a second. A card appears listing every control on this page.
   Let go of `HOME`.
6. Turn each knob a little while watching the bottom of the screen — `K1`–`K4` change the
   value printed on their line. Turn the `PRESETS` knob and try `K1` again: values now move
   in bigger steps (`STEP: COARSE (X5)`). Turn `PRESETS` back.
7. Turn the `MASTER` pot up and down: output volume only — the song does not change.

![The boot screen: the Song page with the title bar](ui/screenshots/emulator/song.png)

*Boot screen. Blue bar = page name, octave shift and transport; bottom strip = the four
knobs and their current values.*

![The help card, held HOME](ui/screenshots/help.png)

*Holding `HOME` shows the page's control card: knobs first, then buttons, then the page's
own extra gesture.*

**If it does not work**

- No sound: check `MASTER`, then the headphones, then press `PLAY` once more.
- `SEQ` seems to skip a screen: it does not — `HOME` from a detail page returns to the
  screen you left, while `SEQ` always moves to the next *main* screen.

**Checkpoint:** you are on the Song screen, the transport reads `■ STOP`.

## Lesson 2 — Start a blank song and set the groove

**Goal:** an empty song at 140 BPM with 16 steps per bar.

1. Press `GLO`. The **Settings** page opens: tempo, steps per bar, scale root and mode.
2. Press `SEL` once. The message row says `NEW SONG? PRESS SELECT AGAIN`.
3. Press `SEL` again within four seconds. The song is replaced and the composer returns to
   the **Song** screen.
4. On the Song screen, `K1` is `TEMPO` as well: turn it until the value reads `140`. (The
   coarse step from lesson 1 moves in fives if you are in a hurry.)
5. `K2` is `STEPS/BAR`: leave it at `16`. Sixteen steps is one bar of 4/4 sixteenth notes,
   and it is what the rest of this course assumes.
6. Look at the four channel lanes: `1 LEAD`, `2 HARMONY`, `3 BASS`, `4 HAT`.

![Settings page — where NEW SONG lives](ui/screenshots/settings.png)

*`GLO` page. `K1` tempo (30–300), `K2` steps per bar (1–64), `K3` scale root, `K4` mode,
`SEL` = NEW SONG.*

![The blank song on the Song screen](ui/screenshots/song-classic.png)

*A new song is `CLASSIC SONG`: four channels, each already pointing at an instrument
(`LEAD`, `HARM`, `BASS`, `HAT`) and at its own empty pattern list.*

**What you just made.** The composer created four instruments (`lead`, `harmony`, `bass`,
`hat`), four empty patterns `p1`–`p4` and four sequences `s1`–`s4`, one per channel. In
`.bax` that is `inst …`, `pat …`, `seq …` and `channel N => inst … seq …`.

**If it does not work**

- The second `SEL` did nothing: more than four seconds passed. Press `SEL` twice again,
  more quickly.
- The tempo jumped past 140: turn the `PRESETS` knob back to fine, or turn `K1` the other
  way a click or two.

**Checkpoint:** Song screen, `K1 TEMPO 140`, `K2 STEPS/BAR 16`, four channels listed.

## Lesson 3 — Your first notes

**Goal:** the first bar of a melody on channel 1.

1. Press `SEQ` twice to reach the **Pattern** screen. The header reads `P1` on the left and
   `CH1 LEAD` under it: you are editing pattern `p1` with the `lead` instrument on channel 1.
2. Press a few of the 27 note keys. Each one sounds *and* writes a note into the cell under
   the yellow cursor, then the cursor moves on. That is the Pattern screen's speciality —
   everywhere else the keys only audition.
3. Write a bar you like, one key at a time. If a note is not the one you wanted, leave the
   cursor on it and turn `K1` to nudge it a semitone at a time.
4. To jump a whole octave while writing, press `OCT+` (the title bar shows `OCT+1`) or
   `OCT−` (`OCT-1`). Note keys then write an octave higher or lower. Return to `OCT+0` when
   you are done — the shift is a writing aid, not part of the song.
5. Press `PLAY`. You hear this pattern alone, looping, and the header gains `SOLO`.
6. Press `PLAY` again to stop.

![The Pattern screen with notes, a held note and a drum hit](ui/screenshots/pattern.png)

*Cell vocabulary: green = a note (with its length bar), teal = a held step, magenta = a hit,
grey dash = hold, dim dot = rest, outlined `+` = the next free step. The badges on step 4
are effect / instrument switch / volume.*

![The title bar after one OCT− press](ui/screenshots/emulator/titlebar-oct-minus-1.png)

*The octave field is not decoration: `OCT-1` means every key you strike writes an octave
lower. It is never written to the song.*

**If it does not work**

- Nothing is written: you are not on the Pattern screen, or the song has no pattern
  (`NO PATTERN`). Get back with `SEQ`/`HOME` and check the header shows `P1`.
- The keys write but there is no sound: the channel has no instrument — set one on the
  Instrument screen with `SEL`, or on the Song screen with `K4`.
- `STEP IS NOT A NOTE` appears when you turn `K2`/`K4` on an empty step: those two only
  shape a note (see lesson 4).

**Checkpoint:** `p1` holds about a bar of notes you like, and `PLAY` loops it.

## Lesson 4 — Lengths, holds and rests

**Goal:** one long note, one held note and one deliberate silence.

1. Put the cursor on the first note. Turn `K2` (`LENGTH`). The note's black bottom bar grows
   and the cells it covers turn teal — those steps now belong to that note.
2. Try to turn `K2` while the cursor is on a teal step: the device answers
   `INSIDE A LONGER NOTE`. Length belongs to the note's first step. Move back to it.
3. Put the cursor on a step you want silent and press `SEL`: the cell becomes a dim dot —
   a rest. Nothing is lost, because a note key writes a new note over it.
4. To make a note *hold* rather than re-strike, put the cursor on its first step and press
   `EDIT`+`SEL`: the following steps show a grey `-`. (A rest and a hold sound different:
   a rest stops the note, a hold keeps the previous one running.)
5. Hold `EDIT` while striking a note key: the note is written but the cursor stays put, so
   you can fill steps without chasing the cursor.

**If it does not work**

- `K2` does nothing: the cursor is on a rest (`STEP IS NOT A NOTE`) or inside a long note
  (`INSIDE A LONGER NOTE`).
- A note keeps sounding under the next one: that is the hold `-` doing its job. Use `SEL`
  to put a rest where you want silence.

**Checkpoint:** your bar has at least one note longer than one step and one rest.


## Lesson 5 — A second pattern (and a better name)

**Goal:** a variation of the melody in its own pattern, named `lead_b`.

1. On the Pattern screen, turn `K3` (`PATTERN`) past the last pattern. A card appears:
   `NEW PATTERN?` — `SEL = YES`, `HOME = NO`. Nothing has been created yet; this is the
   guard that stops the pattern list filling up while you scroll.
2. Press `SEL`. A new empty pattern `p5` appears and becomes the one you are editing.
3. Write a variation of your first bar (same rhythm, different notes, or the other way
   round).
4. Hold `EDIT` and turn `K3`. The `RENAME PATTERN` card opens. `K1`/`K3` change the
   character under the caret, the cursor knob or `K2` moves the caret, `SEL` accepts,
   `HOME` cancels.
5. Name it `lead_b` — letters, digits and `_` only, no leading digit, and each name must be
   unique (otherwise the card answers `NAME ALREADY IN USE`).
6. Turn `K3` back to `P1` and play each pattern with `PLAY`.

![The NEW PATTERN? guard](ui/screenshots/dialog-new-pattern.png)

*Turning `K3` past the last pattern asks before it creates one: `SEL` = yes, `HOME` = no.*

![Renaming a pattern with EDIT+K3](ui/screenshots/dialog-rename.png)

*A pattern's name is its `.bax` identity, so every reference — sequences, sections, channel
lists — follows the rename.*

**If it does not work**

- `EDIT`+`K3` does nothing: there is no pattern on screen (`NO PATTERN`).
- The name is refused: start with a letter; only `A–Z`, `0–9` and `_` are allowed, up to 24
  characters.

**Checkpoint:** two patterns exist — `p1` (your first bar) and `lead_b` — and the Pattern
header shows the one you are editing.

## Lesson 6 — Shape the sound

**Goal:** a lead that sounds like *yours*.

1. Press `SEQ` once from Pattern: the **Instrument** screen. The header reads `1/4 LEAD
   PULSE1` — instrument 1 of 4, named `lead`, on the pulse channel.
2. Turn `K1` (`DUTY`) through 12.5 / 25 / 50 / 75 %. Duty is the pulse's edge: 12.5 % is
   thin and nasal, 50 % is hollow and round. Strike a note key between turns to hear it.
3. Turn `K2` (`LEVEL`). This is the hardware envelope's start level (0–15) — on a Game Boy
   pulse there is no separate constant-volume register, so this is the real volume; on a new
   instrument it is 15. `K3` (`PERIOD`) 0–7 is the envelope speed (0 = constant).
4. Press `ENV`. `K1` (`LEVEL`) 0–15, `K2` (`DIRECTION`) up / down / flat, `K3` (`PERIOD`)
   0–7. `down` with a level around 13 gives the classic chiptune fade. The graph redraws as
   you turn.

![Instrument screen: duty, level, period and the envelope graph](ui/screenshots/instrument.png)

![Envelope page: level, direction, period](ui/screenshots/envelope.png)

**If it does not work**

- A different instrument is shown: `K3` or the cursor knob picks which instrument you are
  editing; `SEL` is what assigns it to the channel.
- `K4` says `UNUSED HERE`: a pulse/wave has no renderable hardware `length`; only noise shows a
  `LENGTH` knob (the NR41 counter).

**Checkpoint:** `lead` has a duty, an envelope direction and a period you chose, and the
pattern sounds different when you `PLAY` it.


## Lesson 7 — A bass on the wave channel

**Goal:** channel 3 playing a bass line on a waveform you drew yourself.

1. Get to channel 3: press `HOME` until the header reads `SONG`, turn `K3` (`CHANNEL`) until
   it shows `CH 3`, then press `SEQ` three times (Sequence → Pattern → Instrument). The
   header should read `3/4 BASS WAVE`.
2. `K2` (`WAVE VOL`) sets the wave channel's output level: 0 / 25 / 50 / 100 %; `K1`
   (`SAMPLE`) edits the sample under the dim cursor and `EDIT`+`CURSOR` moves that cursor.
3. Press `ENV`. On a wave instrument this page becomes the **wave draw** editor.
4. Turn `K3` (`PRESET`) to open **PICK WAVE**: 11 default shapes (`PULSE 12`, `PULSE 25`,
   `SQUARE`, `PULSE 75`, `SAW`, `TRIANGLE`, `SINE`, `BUZZ`, `ORGAN`, `HARMONIC`, `METAL`).
   `CURSOR`/`PAGE` pick, `SEL` chooses; a different shape asks `REPLACE WAVE?` (`SEL` = replace,
   `HOME` = keep your edits). `SEL` on the ENV page is `WAVE LIST`, the same picker.
5. Now make it yours: the graph shows **all 16 or 32 samples**; the cursor knob walks them one
   at a time, the `ALGORITHM` knob jumps 16, and `K1` (`SAMPLE`) sets the height of the sample
   under the bar, 0–15. Flatten the middle of a triangle and it turns hollow; push the middle up
   and it turns square-ish.
6. Go to **Pattern** and write a bass line — long notes work best, so set `K2` (`LENGTH`)
   to 2 or 4 on the first note of each phrase.

![The wave-draw page (ENV on a wave instrument)](ui/screenshots/envelope-wave.png)

*On a wave instrument the envelope page is the wave editor: `K1` sample value,
`K2` wave volume, `K3` preset picker (`SEL` = wave list); all 16 or 32 samples are drawn, the
cursor knob walks them and the `ALGORITHM` knob jumps 16.*

**If it does not work**

- `SEL` answers `NOT A WAVE INSTRUMENT`: the envelope page only draws waves for a `wave`
  instrument — pick `bass` on the Instrument screen (SELECT/PAGE move the list).
- The bass is silent: `WAVE VOL` may be 0 %, or the channel's instrument is not `bass`.
- `K2` on the envelope page is the *wave* volume, not the instrument volume — that is the
  same value `K1` shows on the Instrument screen.

**Checkpoint:** channel 3 plays a bass line with a waveform you altered.

## Lesson 8 — Drums on the noise channel

**Goal:** a hat/snare pattern on channel 4.

1. Get to the **Pattern** screen on channel 4: press `HOME` to the Song screen, turn `K3`
   until it shows `CH 4`, then press `SEQ` twice (Sequence → Pattern). The header should
   read `CH4 HAT`.
2. Strike a note key. Instead of a green note you get a **magenta hit cell** showing the
   instrument name (`HAT`): on the noise channel a key means "trigger this drum".
3. Turn `K1` while on a hit: it cycles the song's instruments. A blank song ships `lead`,
   `harmony`, `bass` and `hat`, so a `lead` hit becomes a short click — handy as a
   stand-in kick — while `hat` stays a hiss. (The committed
   `songs/gameboy/tutorial_groove.bax` adds `kick` and `snare` noise instruments, so in that
   song this list grows.)
4. Fill a bar: hats on the off-beats, one `lead` click at the start of the bar, one hit in
   the middle of the bar to mark the backbeat.
5. Press `SEQ` once to reach the Instrument screen and pick `hat` with `K3`. `K1` (`WIDTH`)
   switches the noise colour: `15` = white (hiss, hi-hat), `7` = metallic (snare-ish).
   `ENV` shapes how fast it decays.
6. `PLAY` the pattern and adjust the envelope until the hits sit nicely.

**If it does not work**

- Notes instead of hits: you are on a pulse or wave channel. Only the noise channel
  triggers hits by name.
- Hats vanish under the melody: raise the channel's level on the Mix screen (`K1`), or give
  the noise instrument a lower `LENGTH` so it gets out of the way.

**Checkpoint:** pattern `p4` contains hits on several steps, and the hats and the clicks
sound different from each other.

## Lesson 9 — Put the patterns in order

**Goal:** channel 1 plays `p1`, then `lead_b`, then `p1` again.

1. Press `HOME` to return to the **Song** screen, then `SEQ` once: the **Sequence** screen,
   showing channel 1's tile list. It holds one tile now (the pattern the new song gave the
   channel).
2. Press `SEL`. The *next* pattern is appended after the cursor and the cursor follows it.
3. Press `SEL` again: the next one after that. Now play the song (`PLAY` on this screen) and
   listen to the order.
4. Turn `K1` (`PATTERN`) with a tile selected to change which pattern that tile plays.
5. Turn `K2` (`OCTAVE`) to transpose the whole tile up or down by octaves — a cheap way to
   get a variation without writing a new pattern.
6. `EDIT`+`SEL` removes the tile at the cursor; `EDIT`+cursor moves a tile up or down the
   list; `PAGE` moves down the four channel lanes (the cursor knob scrolls the row).

![Sequence screen: the channel's order list](ui/screenshots/sequence.png)

*Each tile is one pattern; `:oct(n)` transposition is what `K2` writes. `SEL` appends,
`EDIT`+`SEL` removes.*

7. Repeat for channels 2, 3 and 4 with `PAGE` — a second pattern for the harmony, the bass
   and the drums.

**If it does not work**

- `SEL` answers `NO PATTERN`: the song has no patterns at all (start again from lesson 5).
- `EDIT`+`SEL` answers `EMPTY: NOTHING TO REMOVE`: the list is already empty.

**Checkpoint:** all four channels have a tile list that plays more than one pattern.


## Lesson 10 — Sections and the form

**Goal:** the same four parts arranged as a song with a beginning, a middle and a return —
using the section/form builder instead of four independent channel lists.

1. Press `HOME` to get back to the **Song** screen. It still says `CLASSIC SONG  SEL = BUILD`.
2. Press `SEL`. The composer turns the song into one section with a part per channel role
   (`mel`, `harm`, `bass`, `perc`) plus a one-section form, and the screen switches to the
   builder: `FORM F1` across the top, then the `MEL`, `HARM`, `BASS` and `PERC` lanes.
   Nothing you heard has changed.
3. The `SELECT` knob (`CURSOR`) walks the form's tiles. Turn it onto the trailing `+` tile and press
   `SEL`: the composer asks `NEW SECTION?` — `SEL` adds it, `HOME` cancels. Do that twice, so you
   have three sections. Turning onto `+` never creates anything by itself.
4. The `ALGORITHM` knob (`PAGE`) picks a lane. `K1` (`PATTERN`) only *moves* the tile cursor
   along that lane and past the trailing `+`; hold `EDIT` and turn `K1` to change the selected
   tile's pattern, or to append a new tile when `+` is selected. Navigation and editing never
   happen by accident.
5. Build a shape: section 1 = your A patterns, section 2 = the B patterns, section 3 = the
   A patterns again. `SEL` opens the selected pattern on the Pattern screen.
6. `K2` sets which instrument the role's channel plays; `K3` is the tempo and `K4` switches the
   form (when the song has more than one).
7. `PLAY` and listen to the form: sections play in the order the form lists them.

![The Song builder: form tiles and four role lanes](ui/screenshots/song-structured.png)

*`FORM F1` with four section tiles and the `+` append slot; below it the four role lanes,
one per Game Boy voice. The bottom strip shows the tile, the role's instrument, the tempo and
the steps per bar.*

![The Sequence screen in a structured song](ui/screenshots/sequence-structured.png)

*Once a song is structured, the Sequence screen shows the current section's role part
instead of a channel list: `K1` picks the tile's pattern and `K2`–`K4` read `UNUSED HERE`,
because section parts are not transposed per tile and are not bound to a sequence by hand.*

**If it does not work**

- `K2` answers `K2: UNUSED HERE`: the song has no `channel auto` binding, so the roles are
  not routed to instruments. Use the Song screen's classic face or open the file in BeatBax
  Desktop to add `channel auto form …`.
- `K1` edits instead of navigating (or the reverse): navigation is a plain turn, editing is
  `EDIT`+turn.
- A lane shows `(EMPTY)`: that role has no tile in this section yet — select `+` and
  `EDIT`+`K1`.

**Checkpoint:** the Song screen shows a form of three sections and each role lane has tiles
in at least two of them.

## Lesson 11 — Add an effect

**Goal:** a vibrato on one held note, and an arpeggio somewhere else.

1. From the Song builder, press `SEL` on the selected tile: the **Pattern** screen opens on
   that pattern. Put the cursor on a note you want to wobble.
2. Press `FX`. The **Effects** page lists `(NONE)`, the effects the song already has, and
   `NEW VIBRATO`, `NEW ARPEGGIO`, `NEW PORTAMENTO`, `NEW BEND`.
3. Select `NEW VIBRATO` with `K1` and press `SEL`. The effect is created *and* applied to
   that note in one press, and the screen returns to the Pattern.
4. The cell now carries a red chip, and the line under the grid names the effect.
5. Press `LFO` to shape it: `K1` (`DEPTH`), `K2` (`RATE`), `K3` (`WAVEFORM`), `K4` picks
   which vibrato you are editing. `SEL` creates another one.
6. Back on the Pattern, press `ARP` and do the same for an arpeggio: `K1`/`K2`/`K3` are the
   three semitone offsets (`OFF` = unused), so `+4` and `+7` give a major chord.
7. To re-use an effect that already exists, select it in the `FX` list instead of a `NEW …`
   entry. `K4` on the Pattern cycles a note's effect through the ones that exist.

![Effects picker: named effects plus the NEW entries](ui/screenshots/effects.png)

![Vibrato page](ui/screenshots/vibrato.png)

![Arpeggio page](ui/screenshots/arpeggio.png)

**If it does not work**

- `APPLY TO STEP …` names a different step: the effect goes to the step the cursor was on
  when you pressed `FX`. `K2` moves the target step in place.
- `STEP IS NOT A NOTE`: effects attach to a note, not to a rest or the middle of a long
  note.

**Checkpoint:** one note wobbles, one note arpeggiates, and both show the red effect chip.


## Lesson 12 — Mix, play and polish

**Goal:** a balanced mix and the whole song playing from the top.

1. Press `SEQ` until the **Mix** screen. Four faders, one per channel, with the channel's
   instrument name above.
2. `K4` (or the cursor knob) picks the channel. `K1` sets that channel's level — it is the
   instrument's `vol`, so it is part of the song.
3. `K2` mutes and `K3` solos. Both are **transient**: the screen says
   `MUTE/SOLO: NOT SAVED` and the file always keeps every channel. Solo is exclusive — one
   channel at a time — and it overrides mute. `SEL` mutes the selected channel.
4. Press `PLAY` on any screen *except* Pattern: the whole song plays from the start. The
   title bar shows `▶ PLAY` in green; press `PLAY` again to stop and rewind.
5. Remember `PLAY` **on the Pattern screen** is pattern solo: it loops that one pattern
   instead of the song. That is the fastest way to fix a single bar.
6. Turn the `MASTER` pot for output volume; it never changes the song.

![Mix screen](ui/screenshots/mix.png)

*Level, mute and solo per channel. Mute and solo are a listening aid only.*

**If it does not work**

- Dropouts or crackle: a pattern set this large has to be compiled when you press `PLAY`
  (`COMPILING…` appears). Let it finish; a very large song is refused rather than truncated
  (`song exceeds device memory`).
- A channel is silent in the song but audible on the Pattern screen: check its mute on the
  Mix screen — mute lasts until you clear it (it is just never saved).

**Checkpoint:** the whole song plays top to bottom and you are happy with the balance.

## Where to go next

- **Saving.** `SAVE` is a stub today (`SAVE: NEEDS STORE (006)`); the USB store and `.bax`
  transfer is feature 006, and `REC` (live recording of the keys) is feature 007. Until 006
  ships the song lives in the device's memory for as long as it stays on.
- **Hear it in BeatBax.** The finished course song is committed as
  [`songs/gameboy/tutorial_groove.bax`](../songs/gameboy/tutorial_groove.bax). Play it with
  `beatbax play songs/gameboy/tutorial_groove.bax`, or open it in BeatBax Desktop.
- **Learn the reference.** The [Composer Guide](beatbax-fm-guide.md) has the full control
  matrix, the `.bax` mapping table and the current limits.
- **Go deeper on the language.** [`docs/song-model.md`](song-model.md) lists everything the
  engine supports in a `.bax` file: subpatterns, software envelopes, instrument macros,
  `lock=`, group repeats and so on.
- **Run it without the hardware.** [`docs/emulator.md`](emulator.md) explains how to boot
  the same image in `fm1-emu` (`make emu-run`).
- **If the device misbehaves.** [`docs/hardware/recovery.md`](hardware/recovery.md).


## Appendix A — What the device writes

Every screen maps onto `.bax` text. This is the shape of the file your twelve lessons
produced (the comments are for you; the writer does not add them):

```bax
song name "My First Loop"
song artist "Me"

chip gameboy
bpm 140

# lessons 6-8: instruments
inst lead    type=pulse1 duty=50  env=gb:13,down,1
inst harmony type=pulse2 duty=25  env=gb:10,down,2
inst bass    type=wave   volume=100 wave=[0,2,4,6,8,10,12,14,15,14,12,10,8,6,4,2]
inst hat     type=noise  gb:width=15 env=gb:5,down,1

# lesson 11: named effects
effect vibrato_1 = vib:6,4
effect arp_1     = arp:4,7

# lessons 3-5: patterns
pat p1        = E5 . G5 C6 . G5 E5 . D5 . F5 A5 . G5 . .
pat lead_b    = C5 . E5 G5 . E5 C5 . A4 . C5 E5 . D5 C5 .
pat harmony_1 = C4 . E4 . G4 . E4 .
pat bass_1    = C3 . . . G2 . . . A2 . . . F2 . G2 .
pat p4        = lead . hat . lead . hat hat

# lesson 10: sections and the form
section theme {
  mel  = p1
  harm = harmony_1
  bass = bass_1
  perc = p4
}
form main = theme
channel auto form main inst=lead|harmony|bass|hat

play
```

| You did this | It became |
|--------------|-----------|
| Lesson 2: NEW SONG + tempo 140 | `chip gameboy`, `bpm 140` |
| Lesson 3: pressed keys on the Pattern screen | notes in `pat p1 = …` |
| Lesson 4: `K2` length, `SEL` rest, `EDIT`+`SEL` hold | `<note>:<n>`, `.`, `-` |
| Lesson 5: new pattern + rename | a `pat` named `lead_b` |
| Lessons 6–8: Instrument and Envelope pages | `duty=`, `env=`, `volume=`, `wave=[…]`, `gb:width=` |
| Lesson 9: Sequence tiles | `seq …` and `channel N => … seq …` (lesson 10 rewrites these as section parts) |
| Lesson 10: Song builder | `section { … }`, `form`, `channel auto form …` |
| Lesson 11: `FX` → NEW VIBRATO / ARPEGGIO | `effect … = vib:…` / `arp:…`, and `<note><effect>` |
| Lesson 12: Mix `K1` | the instrument's `vol` (mute/solo are not saved) |

## Appendix B — Cheat sheet

| Control | Song | Sequence | Pattern | Instrument | Mix |
|---------|------|----------|---------|------------|-----|
| K1 | Tempo / Pattern tile | Tile pattern | Note | Duty · Sample · Width | Level |
| K2 | Steps-bar / Role instrument | Octave (classic only) | Length | Level / Wave vol | Mute |
| K3 | Channel / Tempo | Bind seq (classic only) | Pattern | Period / Preset picker | Solo |
| K4 | Instrument / Form | — | Effect | Length (noise) / — | Channel |
| `SEL` | make sectional / open pattern | add pattern (pick) | clear step | use for channel | mute |
| `EDIT`+`SEL` | — | remove tile | hold step | — | solo |
| `EDIT`+K1 | tile pattern (structured) | — | — | — | — |
| `EDIT`+cursor | rename section (structured) | — | — | move wave sample (wave) | — |
| `EDIT`+K3 | — | — | rename pattern | rename instrument | — |
| `EDIT`+K4 | — | — | note's instrument switch | delete instrument (confirm) | — |
| `EDIT`+K4 | — | — | note's instrument | — | — |
| `CURSOR` | Section | Tile | Step | Instrument (wave: `EDIT`+cursor = sample) | Channel |
| `PAGE` | Role lane | Channel | Page of 16 steps | Page of 8 instruments (wave: sample on ENV) | — |
| `PLAY` | play song | play song | solo this pattern | play song | play song |

Detail pages: `ENV` envelope / wave draw (Pulse 1: `SEL` = `SWEEP`) · `LFO` vibrato · `ARP` arpeggio · `FX` effects ·
`GLO` song settings (`SEL` = NEW SONG). `HOME` = back, hold `HOME` = help card,
`SEQ` = next screen, `OCT−`/`OCT+` = octave shift, `PRESETS` = fine/coarse step.

## Appendix C — Troubleshooting

| Symptom | Likely cause | Fix |
|---------|--------------|-----|
| No sound at all | `MASTER` down, muted channel, or stopped transport | turn the pot, check Mix `K2`, press `PLAY` |
| Keys write nothing | not on Pattern, or no pattern in the song | `SEQ`/`HOME` back to Pattern, check `P1` |
| `STEP IS NOT A NOTE` | `K2`/`K4` on a rest | move to the note's first step |
| `INSIDE A LONGER NOTE` | editing in the middle of a long note | move to the note's first step |
| `NO PATTERN` | the song has no patterns | `K3` past the last pattern → `NEW PATTERN?` → `SEL` |
| `NO INSTRUMENT` | the song has no instruments | `NEW SONG` on `GLO` |
| `NAME ALREADY IN USE` | a pattern already has that name | pick another name |
| `song exceeds device memory` | the song is larger than the 224 KiB pool | shorten it, or split it into two songs |
| Pattern list fills with empties | you turned `K3` on a confirm card | `HOME` cancels the card |
| The demo song is gone | you ran `NEW SONG` | power-cycle the FM-1 — the demo is part of the firmware |

