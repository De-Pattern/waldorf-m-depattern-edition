# What Depattern fw adds and changes

Version 0.4.0, on top of [Waldorf M Tallent Edition](https://github.com/brandon-tallent/waldorf-m-tallent-edition) 1.3.0 and
Waldorf firmware 1.11. Everything the Tallent Edition has is still there, except the three effects named below. Its
[guide](https://brandon-tallent.github.io/waldorf-m-tallent-edition/manual.html) covers those features.

![The new pages in the Wine display color](images/screens-wine.png)

![Maroon, as the display gets it](images/screens-maroon.png)

## Envelopes

- **PUNCH** (ENV>Punch, 0 to 127): holds the VCA and VCF envelopes at the top for up to 50 ms. With Attack 0 the envelope
  opens in one step of 0.4 ms instead of three.
- **Curves**, from -64 to +63, where 0 is the shape of 1.11. Above 0 a stage hurries at its start, below 0 at its end.
  - ENV>Punch: VCA.ATK, and VCA.DEC for decay and release.
  - ENV>Curves: VCF.ATK, VCF.DEC, WAV.CRV and FRE.CRV. The last two bend every segment of the Wave and the Free envelope.
- **Shift bends**: hold Shift and turn Attack or Decay of the VCA or VCF envelope to set its curve. Shift with a time of the Wave
  envelope, or a time of the Free envelope before its release, sets the curve of that whole envelope. Sustain and release
  stay as they are. It works on the encoders below the display, and on the envelope dials.

## Modulation

- **Detune as a destination** (OSC>DetuneMod): a source and an amount for each oscillator, up to a semitone each way.
- **MODCTR starts at MAX**. On every dial that chooses a modulation source or control, MAX comes right after Off.

## Effects

| New | Takes the place of | What it does |
| --- | --- | --- |
| Carter | Spiral | A delay with 12 taps on a grid of 3 by 4. WALK moves through the grid. |
| Grains | Crystal | A granular delay with three grains at a time: PITCH, SCATTER, SIZE. |
| Vocoder | Room | 12 bands with a carrier of its own: PITCH, DECAY, FORMANT, NOISE. |
| Water | (new) | The sound plays through eight narrow bands that its own swells open, after WATER of FASCIA in RIFT. BUBBLE adds drops, from none at 0 to a stream; DEPTH, BEND, SIZE and SPREAD shape them. What lies below DEPTH stays dry. |

Hall stays. By an estimate from an emulator, none of the three costs more processor time than the one it replaces. Sounds of
the Tallent Edition load with Carter for Spiral, Grains for Crystal and Hall for Room.

## Display and versions

- **Display Color** (System page S6): Blue as in 1.11, Wine, Amber or Maroon. Press STORE to keep it.
  Maroon draws grain and a shadow of pixels behind boxes, like the pages of this project.
- **The version** shows on the start screen (`Depattern 0.4.0`) and in the first line of the System pages
  (`1.11-Depattern-0.4.0`). The librarian shows it when it connects.

## M Librarian

[In the browser](https://de-pattern.github.io/waldorf-m-depattern-edition/), or as a
[desktop app](https://github.com/De-Pattern/waldorf-m-depattern-edition/releases/latest).

- Reads and writes the 16 banks. Before a write it saves the old bank as a file, and it reads every sound back.
- A library with search and filters, drag and drop, rename, undo and redo.
- Back up everything: the banks, Multis, user wavetables, Transitions and settings of the M, and the SD card when it is in the
  computer, in one zip file that the librarian opens and writes back.
- Play sends a sound to the edit buffer and stores nothing.
- Works with this firmware, the Tallent Edition and Waldorf 1.11, and converts sounds between them. It says what gets lost.

## Fixed

- The names SIZAMT1 and SIZAMT2 no longer end in a stray character.

## Known limits

- One curve for each of the Wave and Free envelopes, not one for each stage: the sound has no room left for more.
- The picture of an envelope does not show PUNCH and curves.
- An earlier version runs on a real M. 0.5.0 has run in emulators only. See [SAFETY-AND-RESCUE.md](SAFETY-AND-RESCUE.md).
