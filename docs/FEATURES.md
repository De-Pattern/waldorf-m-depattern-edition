# What Depattern fw adds and changes

Version 0.12.1, on top of [Waldorf M Tallent Edition](https://github.com/brandon-tallent/waldorf-m-tallent-edition) 1.3.0 and
Waldorf firmware 1.11. Everything the Tallent Edition has is still there, except the effects named below. Its
[guide](https://brandon-tallent.github.io/waldorf-m-tallent-edition/manual.html) covers those features.


![Maroon, as the display gets it](images/screens-maroon.png)

## Envelopes

- **PUNCH** (ENV>Punch, 0 to 127) holds the VCA and VCF envelopes at the top for up to 50 ms. With Attack 0 the envelope opens in
  one step of 0.4 ms instead of three.
- **Curves** from -64 to +63, where 0 is the shape of 1.11. Above 0 a stage hurries at its start, below 0 at its end.
  - ENV>Punch: VCA.ATK, and VCA.DEC for decay and release.
  - ENV>Curves: VCF.ATK, VCF.DEC, WAV.CRV and FRE.CRV. The last two bend every segment of the Wave and the Free envelope.
- **Shift bends**: hold Shift and turn Attack or Decay of the VCA or VCF envelope to set its curve. Shift with a time of the Wave
  envelope, or a time of the Free envelope before its release, sets the curve of that whole envelope. Sustain and release stay as
  they are. It works on the encoders below the display, and on the envelope dials.
- **A level for every sample.** 1.11 moves the amplifiers every 3.2 ms, and a fast decay loses its peak in that time. A sound with
  PUNCH or a curve of the VCA has a smooth level in each sample, and its whole peak. This comes from the Tallent Edition 1.4.1.
  A sound without them is as in 1.11, bit for bit.
- **The pictures tell the truth.** PUNCH and the curves show as you turn them, at the envelope that they bend. A looping Wave or Free
  envelope shows once, with a bar below the part that repeats, and no longer as several copies.

## Modulation

- **Detune as a destination** (OSC>DetuneMod): a source and an amount for each oscillator, up to a semitone each way.
- **LFO symmetry as a destination** (LFO>SymmetryMod): a source and an amount for LFO 1 and LFO 2. A full amount goes the whole way of the
  knob, and the modulation stops at its ends.
- **MODCTR starts at MAX**. On every dial that chooses a modulation source or control, MAX comes right after Off.

## Effects

| Effect | Takes the place of | What it does | Its dials |
| --- | --- | --- | --- |
| **Trap** | Spiral | A delay with 12 taps on a grid of 3 by 4 (called Carter up to 0.7.0) | TIME, FEEDBCK, WALK through the grid, DAMPING, SPREAD |
| **Grains** | Crystal | A granular delay, three grains at a time | TIME, FEEDBCK, PITCH, SCATTER, SIZE |
| **Hall** | as before | The Hall of the Tallent Edition | SIZE, FEEDBCK, SHIMMER, TONE, LOWCUT |
| **VocKeys** | Room | The vocoder on your keys: each held note plays its own saw, with its bends and glides, so chords work. The highs of your sound come through | PITCH up or down in semitones, DECAY, FORMANT, CARRIER, SPREAD |
| **Water** | new | Your sound opens eight narrow bands of itself, after WATER of FASCIA in RIFT. SHIFT moves what they play by up to 1 kHz down or up: a few steps from the middle it drifts, further out it rings like a bell | DEPTH, SHIFT, BEND, SIZE, SPREAD |

Each has MIX too, and modulation for every dial. CARRIER of VocKeys has saws in the middle, your own sound to the left, which makes a
filter that talks, and to the right a saw an octave below joins each note.

Each effect keeps its own settings while you go through them on the dial, with the modulation, until another sound comes. One that you have
not used in the sound yet starts with settings of its own. Every dial of an effect shows in its picture.

- A Multi has one effect: that of the first part that has one. It plays on the output of that part, and parts on the same output share it. Parts
  on another output stay whole and dry.
- **DSP load** in M Librarian shows how busy the sound processors are while you play.

By an estimate from an emulator, none of them costs more processor time than the Room of the Tallent Edition. The oscillators of the
Modern engine take less than in 1.11, also from the Tallent Edition 1.4.0: with eight voices the whole DSP does some 15 % fewer
instructions than under 1.3.0.

## Sounds from other firmware

- Tallent Edition: Spiral loads as Trap, Crystal as Grains, Room as Hall. From 1.4.0 the two envelope curves and the modulation of
  Detune come along too. Its curves follow another law, so they sound close to it and not the same.
- Waldorf 1.11: as they are.
- Depattern fw up to 0.6.0: a sound with the drone Vocoder loads as VocKeys, on your notes and not on its fixed pitch, without its Noise. A sound with Water loads without its bubbles.
- VocKeys and Water play on no other firmware. The librarian says so when it converts.

## Warps Mask, PD and Cloud

On the Warp pages of WAV, after FM Noise, with AMOUNT, MODSRC and MODAMT as the other warps have them. In the Classic and Modern engines.

- **Mask** flips bits of the phase (an exclusive or), so that parts of the cycle change places. AMOUNT 0 is the plain wave. 1 to 127 are
  different masks, ordered so that two neighbours differ in one bit. Low amounts move parts of 1/256 of the cycle, high ones up to whole
  quarters. The parts stay the same, only their order changes, so the loudness does too. The Classic engine reads the wave
  in 128 steps: there the finest bit does nothing, and the edges stay raw. The Modern engine rounds each edge against aliasing, and leaves out parts too short
  for a high note.
- **PD** squeezes the way between two quarters of the wave, up to 32 times, and rests on the quarters in between. A sine becomes a
  square; other waves become steps between their values there. On high notes the Modern engine limits it, so that it stays clean.
- **Cloud** plays the wave as grains. One begins every 35 to 70 ms, rises in 2 to 4 ms and falls in a slightly bent line while the next one
  plays. AMOUNT sends them apart: up to 20 waves away in the wavetable, up to 0.4 of a cycle, and up to six in ten play an octave, an octave and
  a fifth, or two octaves higher. Low amounts blend them. A wave that is not loaded yet, just after a change of the sound, is left out.
  With FM in the Modern engine and the warp FM on oscillator 1, a Cloud on oscillator 2 is off.
- An older version, and the Tallent Edition, play the plain wave in the place of these. The sound keeps the setting.

## Display and versions

- **Display Color** (System page S6): Blue as in 1.11, Red, Amber, Maroon or Teal. The M keeps it by itself, two to three seconds after the last touch.
  Red glows like the trace of an oscilloscope and draws shapes as outlines. Maroon and Teal draw grain and a shadow of pixels behind boxes. An older version shows Wine in the place of Red, and before 0.10.0 Maroon in the place of Teal.

  ![Red, as the display gets it](images/screens-red.png)
- **The page follows the knob.** A knob or dial opens the page with its parameter, with Shift too. MIDI leaves the page alone. With two knobs at
  once the page changes at most three times a second.
- **MVA Engine** (System page S8): On as before, or Off for who does not use it. Off takes MVA away from OSCMODE and the Mode button, and sounds
  made with it play as MW2. A stored sound keeps its engine. The M keeps the setting by itself.
- **Screen Follows** (System page S6, Animations up to 0.11.2): All, Off, Knobs (pages only) or Notes (moving pictures only). The M keeps it by itself.
  - A mark runs along an envelope from the last note of the part on the display, to its sustain or through its loop, and through the release. Modulation of
    the times is not in it.
  - The pictures of effects follow the four envelopes as sources. LFOs and other sources do not show, and the pictures of warps show the dial alone.
  - The wavetable pages stand still.
- **The version** shows on the start screen (`Depattern 0.12.1`) and in the first line of the System pages
  (`1.11-Depattern-0.12.1`). The librarian shows it when it connects.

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
- 0.6.0 runs on one real M so far, later ones have run in emulators only.
- Settings of the envelopes that are very short still move in the steps of 1.11. See [SAFETY-AND-RESCUE.md](SAFETY-AND-RESCUE.md).
