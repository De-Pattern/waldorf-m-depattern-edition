# <img src="web/look/icons/icon-192.png" width="48" alt=""> Depattern fw for the Waldorf M

An unofficial firmware extension for the Waldorf M, and a librarian for its sounds. It builds on the
[Waldorf M Tallent Edition](https://github.com/brandon-tallent/waldorf-m-tallent-edition) 1.3.0 by Brandon Tallent and on Waldorf's
firmware 1.11.

**[Open M Librarian](https://de-pattern.github.io/waldorf-m-depattern-edition/)** ·
**[Install the firmware](https://de-pattern.github.io/waldorf-m-depattern-edition/patcher.html)** ·
**[Download the desktop librarian](https://github.com/De-Pattern/waldorf-m-depattern-edition/releases/latest)**

> **Test version.** 0.6.0 runs on one real M so far, later ones have run in emulators only. Read
> [Safety and rescue](docs/SAFETY-AND-RESCUE.md) before you install it.

![Four screens of the M in Maroon with their dials turning: an envelope, the Wave envelope, Trap and Water](docs/images/screens-moving.gif)

[Features in detail](docs/FEATURES.md) · [Changes](CHANGELOG.md) · [Work notes](docs/notes) · [Messages for editors](PROTOCOL.md)

![M Librarian](docs/images/librarian.png)

## Everything it adds

### Envelopes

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

### Warps

The Tallent Edition has 17 warps for the waves of the Classic and Modern engines (WAV>Warp). Three are new:

- **Mask**: a bit mask on the phase. Parts of the cycle change places. Each amount is another mask, from a fine grain to whole quarters, at the same loudness.
- **PD**: phase distortion. The wave hurries past its zero crossings and rests on its peaks: a sine becomes a square.
- **Cloud**: overlapping grains, with waves from around the position in the wavetable and leaps by octaves and fifths, in tune with the note.

### Modulation

- **Detune is a destination** (OSC>DetuneMod): a source and an amount for each oscillator, up to a semitone each way.
- **The symmetry of both LFOs is a destination** (LFO>SymmetryMod): a source and an amount each.
- **The page follows the knob**: turn one and the display opens its page. System page S6, Screen Follows, turns that off.
- **MODCTR starts at MAX**, and MAX comes right after Off on every dial that chooses a source or a control.

### Effects

| Effect | Takes the place of | What it does | Its dials |
| --- | --- | --- | --- |
| **Trap** | Spiral | A delay with 12 taps on a grid of 3 by 4 (called Carter up to 0.7.0) | TIME, FEEDBCK, WALK through the grid, DAMPING, SPREAD |
| **Grains** | Crystal | A granular delay, three grains at a time | TIME, FEEDBCK, PITCH, SCATTER, SIZE |
| **Hall** | as before | The Hall of the Tallent Edition | SIZE, FEEDBCK, SHIMMER, TONE, LOWCUT |
| **VocKeys** | Room | The vocoder on your keys: each held note plays its own saw, with its bends and glides, so chords work. The highs of your sound come through | PITCH up or down in semitones, DECAY, FORMANT, CARRIER, SPREAD |
| **Water** | new | Your sound opens eight narrow bands of itself, after WATER of FASCIA in RIFT. SHIFT moves what they play by up to 1 kHz down or up: a few steps from the middle it drifts, further out it rings like a bell | DEPTH, SHIFT, BEND, SIZE, SPREAD |

Each has MIX too, and modulation for every dial. None costs more processor time than the Room of the Tallent Edition, by an estimate
from an emulator.

### Display

- **Red**: glowing outlines like the trace of an oscilloscope. **Maroon**: graphite and maroon, with grain and a shadow of pixels, drawn on the M itself. **Teal** is the same in a deep pale teal. Or **Amber**, and the **Blue** of 1.11.
  Display Color is on the System page S6; the M keeps it by itself.
- **The pictures move**: a mark runs along the envelopes, and the pictures of effects follow the envelopes that modulate them. System page S6 turns that off.
- The version shows on the start screen, on the System pages and in the librarian.

### M Librarian

- Reads and writes the 16 banks, in Chrome, Edge or as a desktop app. It saves the old bank first and reads every sound back.
- A library with search and filters, drag and drop, rename, undo and redo, and Play without storing.
- **Back up everything**: sounds, Multis, user wavetables, Transitions, settings and the SD card in one zip file, which it opens and
  writes back.
- Converts sounds between this firmware, the Tallent Edition up to 1.4.0 and Waldorf 1.11, and says what gets lost.

### Under the hood

- Less load: with eight voices the DSP does some 15 % fewer instructions than under the Tallent Edition 1.3.0, for the same samples.
- All of the Tallent Edition 1.3.0 is still there, but for Spiral, Crystal and Room.

### By version

| Version | New |
| --- | --- |
| **0.12.2** | Heavy sounds without dropouts or distortion: about 30 % less load on the sound processors. No click at MASTER VOLUME 0. MIX>DigiVCF can be switched on again. LFO pictures move. Red is all red |
| **0.12.1** | Parts of a Multi on separate outputs keep their sound. Effects end without a click. Less load on the sound processors, and a meter for it in M Librarian |
| **0.12.0** | The page follows the knob. LFO symmetry is a modulation destination. Red in the place of Wine: glowing outlines. No click from volume 0, no zipper noise in curves |
| **0.11.2** | Effect pictures stand still under an LFO |
| **0.11.1** | Trap no longer rattles at a high WALK or with an LFO on TIME. No more mark on the LFO pages |
| **0.11.0** | The granular warp Cloud. Pictures that move with the LFOs and envelopes |
| 0.10.0 | The display Teal |
| 0.9.0 | The warps Mask and PD. The display color stays without STORE. The installer remembers your file of 1.11 |
| 0.8.0 | Each effect keeps its own settings. CARRIER of VocKeys brings in an octave below. Every dial shows in the picture |
| 0.7.1 | Carter is called Trap. The librarian no longer writes to versions with other effects |
| 0.7.0 | VocKeys without its scratching. Water with a frequency shifter in the place of its bubbles. The drone Vocoder is gone |
| 0.6.0 | VocKeys. Pictures of the envelopes with their curves. The amplifier moves in every sample with PUNCH or a curve. Less load. Sounds of the Tallent Edition 1.4.0 |
| 0.5.0 | Water. MAX right after Off on every source dial |
| 0.4.0 | The name, the Maroon display, the mark, a new installer page |
| 0.3.0 | The first one for everybody: PUNCH, curves, Shift bends, Detune modulation, Carter, Grains, Vocoder, Wine and Amber, M Librarian |

## Installing

You need Waldorf's own firmware 1.11, `M_FW_1_11.zip`, from
[Waldorf's page](https://waldorfmusic.com/my-hardware-m-firmware-updates/). The
[installer page](https://de-pattern.github.io/waldorf-m-depattern-edition/patcher.html) makes the new files from it in your browser and
leads you through the rest. It has every version from 0.3.0 on to choose from. This repository holds none of Waldorf's firmware.

## Building

```sh
make pages PREFIX=/path/to/arm-none-eabi- DSP_PREFIX=/path/to/arm-none-eabi-
```

This makes the patch, `site/index.html` (the librarian) and `site/patcher.html` (the installer). Both images are built with GCC 14.2.
`make check` and `make release` need Waldorf's zip file, as in the Tallent Edition; its own
[README](README-tallent-edition.md) explains them. A push to `main` publishes `site/`, and a new number in `VERSION` (the firmware) or `librarian/VERSION`
with notes in `docs/releases/` makes a release. The installer page takes its versions from
`patches/`: put a new one at the top of `patches/versions.json`. Its list of changes comes from `CHANGELOG.md`.

- `src/`, `include/`: the firmware. `src/dsp/` runs in the DSPs.
- `web/`: the installer. `librarian/`: M Librarian and its desktop shell. `web/look/`: the look of both pages.
- `tests/emulation/`: the emulators and tests. They need firmware files of your own and have the paths of the machine they
  were written on.

## License

MIT, as the Tallent Edition: [LICENSE](LICENSE). [NOTICE.md](NOTICE.md) lists the libraries. Not affiliated with or endorsed by Waldorf
Music. Brandon Tallent is not responsible for this version.
