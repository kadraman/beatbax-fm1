# UI contract (graphical multi-screen)

The FM-1 panel is too small for comfortable `.bax` source editing. The product UI is a set of **graphical screens** driven by physical controls.

## MUST

- Present a fully graphical UI. Pattern steps, chains, envelopes, and waves are drawn as cells, tiles, and graphs — **not** as editable source text.
- Implement at least these screens in feature 005 (names may match on-device labels):

  | Screen | Role |
  |--------|------|
  | Song | Section/form builder (form + section role lanes) |
  | Sequence | Sequence tiles |
  | Pattern | One channel; step cells for notes/effects |
  | Instrument | Duty, envelope graph, wave drawing, noise params |
  | Mix | Channel levels / mute-solo as specified in 005 |
  | Envelope | Envelope graph; wave drawing (ENV) |
  | Vibrato | Vibrato effect parameters (LFO) |
  | Arpeggio | Arpeggio effect parameters (ARP) |
  | Effects | Named-effect picker (FX) |
  | Settings | Tempo, steps/bar, scale root and mode (GLO) |

- **SEQ** cycles the composer screens: Song → Sequence → Pattern → Instrument → Mix → Song.
- **HOME** backs out one level. **Hold HOME** shows that screen’s help / control card.
- **K1–K4** always bind to **four labeled on-screen parameters** on the current page.
- On the Instrument page, pulse/noise show the real hardware volume (envelope `LEVEL` / `PERIOD`)
  rather than a `vol=` that BeatBax does not render on those voices; `LENGTH` (NR41) appears only
  on noise. `EDIT`+`SEL` opens the new-instrument type picker, `EDIT`+`K3` renames (all references
  follow), and `EDIT`+`K4` asks before deleting an unreferenced instrument (in-use instruments
  are refused).
- **CURSOR** and **PAGE** are the movement encoders. On the Song builder's grid the `CURSOR`
  knob moves along the sections (horizontal) and the `PAGE` knob down the role lanes (vertical),
  so the four K-knobs stay on values. Elsewhere `PAGE` pages a list that is longer than the
  screen (16 steps; the Sequence's channel lanes; 8 instruments; the wave samples, 16 or 32).
  The two encoders always act on the **same list on the same page**, whatever the selected
  instrument is: the Instrument page is the instrument list for every voice, and the wave
  sample list belongs to the `ENV` editor only. On a wave instrument `EDIT`+`CURSOR` moves the
  sample cursor for the Instrument page's K1 sample edit; bare CURSOR/PAGE stay the list.
  A control with nothing to move or page shows the unused response.
- The **Sequence** page's K1–K4 map follows the song's shape, and the strip says which shape it is
  on: a classic song's tile is a sequence item (tile pattern, octave, sequence binding), while a
  structured song's lane is a section role part, so only the tile's pattern has a job and `K2`–`K4`
  read `UNUSED HERE` (feature 015).
- **Note keys** audition the selected instrument; on Pattern they enter notes (feature 005 / 007 detail).
- **OCT- / OCT+** set entry / audition octave.
- The **title bar** of every screen carries, left to right: the page name, the `EDIT` chip while the modifier is held, the octave shift as `OCT±n` (one letter can be misread as a digit — spell it), and the transport as a drawn icon (play triangle or stop square) followed by the word `PLAY` or `STOP`. Words on the bar are spelled out, not abbreviated to fit.
- **EDIT** is the modifier key for secondary actions defined per screen.
- **PLAY** starts/stops transport. **REC** arms record (behavior fully specified in 007; button may be labeled earlier).
- **SAVE** is labeled on the panel; persistence behavior is specified in 006.
- **MASTER** controls output level (ADC pot).
- **SELECT** picks/confirms the highlighted item — including a drawn `+` slot, which stands for
  "add one" (Song builder section, pattern tile). **ENV, LFO, FX, ARP, GLO** jump to the Game Boy
  parameter pages those names map to (Envelope, Vibrato, Effects, Arpeggio, Settings). If a button
  has no meaning on the current screen, show an on-screen unused response — do not leave the control
  silent. (PRESETS, ALGORITHM and SCL do not exist as buttons on the device; see feature 005.)
- Draw **dirty regions** only when practical. Avoid full-screen redraw every frame.
- Provide a first-run or help path so every control’s job on the current screen is discoverable without a computer.

## MUST NOT

- Add a panel text editor for `.bax` source in phases 001–007.
- Leave any Felucca-reported control without a specified job or unused response on a shipped screen.
- Perform heavy flash erase or full-screen SPI bursts inside the audio callback (see [audio.md](audio.md)).
- Copy Sidou/Chipbox/OPN-1 screen bitmaps as a license-unsafe dependency; redesign within BeatBax branding.

## Bring-up (feature 001)

Before the composer exists, a single diagnostic screen that paints and reflects control activity is acceptable. It MUST still scan every control and MUST document the mapping used for the diagnostic.

## References

- BeatBax shared visual vocabulary: `specs/global/ui-vocabulary.md` (owned by BeatBax feature 117; cited by URL, not vendored)
- Product patterns (not code): Sidou multi-screen tracker, OPN-1 knob pages, Chipbox dirty-draw discipline.
