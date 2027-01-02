# Changelog

Versions are MAJOR.MINOR.PATCH. Major: breaks sounds or the editor protocol.
Minor: features. Patch: fixes.

Versions of Depattern fw count on their own from 0.1.0. The numbers from 1.3.0 down are those of the Tallent Edition.

## 0.12.2 — 2027-01-02

### Fixed

- **Distortion and dropouts in heavy sounds.** A real M with 0.12.1 needed 101 to 115 % of the time of a block for eight notes with Cloud, the
  digital filter and VocKeys, and every block came late. Most of that was waiting for the program memory. The code of 1.11 that runs once for each
  voice in each block now runs from the ITCM RAM of the DSP, where it does not wait, and so do the busiest of our own functions. The same sounds
  need about 30 % less, by a model of the processor that was set against those readings. The patch has nothing of 1.11: the DSP copies that code
  from its own flash when it starts.
- **MIX>DigiVCF could not be switched on**, and other dials below the display jumped to another page, since 0.12.0. The four dials below the display
  never change the page now. Knobs and dials with a parameter of their own still open theirs. (With Nick Breinich, #1 and #3.)
- **The click between MASTER VOLUME 0 and 1.** At 0, 1.11 fills the samples with the lowest value and not with silence. (Nick Breinich, #2.)
- The output of an effect moved with the waves of low notes when loud chords were turned down, which sounded rough. It now stays down for 30 ms and comes
  back slowly.

### Changed

- **PUNCH** takes less work with the same sound (Nick Breinich, #4), without an overflow in voices louder than 3/4 of the range.
- **Cloud** takes a quarter less work with the same sound, **Mask** a third less. Mask differs by less than -55 dB.
- **Display Color Red**: all text is red, and the boxes behind it are darker.
- The value Notes of Screen Follows is called **Motion**.

### Added

- The mark that runs along LFO 1 and 2 on their pages is back. It draws only the pixels that change, where 0.11.0 drew the whole picture.

## 0.12.1 — 2027-01-01

### Fixed

- **Multi with parts on different outputs.** There is one effect, that of the first part that has one. Parts on another output went into it all the same:
  above the middle of MIX their sound left their own AUX output and came out with the effect, on the output of its part. Now they stay whole and dry
  on their own. Parts on the same output share the effect as before.
- The samples of the effect were scaled twice while the master volume moved, in sounds with PUNCH or a curve of the VCA.
- An effect that gives way to another, or whose tail ends, fades in 13 ms. It was cut off within a sample.
- The place in a wavetable stays inside the table in the Modern engine, whatever arrives from the main processor.

### Changed

- The busiest functions of the DSP lie where they do not push each other, or those of 1.11, out of the instruction cache: about 40 % fewer waits for
  the program memory in heavy sounds. No instruction is another one.

### Added

- **DSP load** in M Librarian 0.9.5: the mean and the longest block of each sound processor while you play, and how many were late.

## 0.12.0 — 2027-01-01

### Added

- **The page follows the knob.** A knob or dial with a parameter that the display does not show opens its page. With two knobs at once the page
  changes at most three times a second. Changes over MIDI leave the page alone. **Screen Follows** on System page S6, which was Animations, has
  All, Off, Knobs (pages only) and Notes (moving pictures only). An M with Animations Off shows Off.
- **The symmetry of LFO 1 and 2 as a modulation destination**, on the new page LFO>SymmetryMod: a source and an amount each. A full amount goes the
  whole way of the knob and stops at its ends.
- Sounds with such a modulation have 72 bytes more than in 1.11 as a message (PROTOCOL.md). All others stay as they were, and 0.11.2 reads the
  sounds of 0.12.0 from the card, without this modulation. M Librarian knows both.

### Changed

- Display Color **Red** takes the place of Wine: lines, curves and text in the red of an oscilloscope trace, with a soft glow on the
  black around them. Envelopes, LFOs, boxes and dials are outlines without a filling. An M that was set to Wine shows Red.
- The pictures of warps show the dial alone again. They no longer follow LFOs and envelopes.

### Fixed

- **A loud click** when the master volume was turned up from 0 with an effect on. The two amplifiers of the effect closed at 0 and opened in one step.
  They stay open now, and the volume of the effect glides over a few milliseconds.
- **Zipper noise** in envelopes with PUNCH or a curve of the VCA. The code for it came from the Tallent Edition 1.4.0, and so does the repair, from
  its 1.4.1.

## 0.11.2 — 2027-01-01

### Removed

- The pictures of effects no longer follow LFOs. They still follow the envelopes that modulate the effect.

## 0.11.1 — 2026-12-31

### Fixed

- **Trap** rattled at a high WALK, and when an LFO moved TIME. Its echoes now fade softly as it walks. When TIME changes they move one after
  the other instead of all at once, and the feedback glides to its new length.

### Removed

- The mark on the pictures of LFO 1 and 2. It had the speed of the LFO but not its exact place. The pictures of envelopes, warps and effects still move.

## 0.11.0 — 2026-12-31

### Added

- The warp **Cloud**: grains. Two overlap at a time, each with a wave from around the position in the wavetable, a place of its own to begin,
  and now and then an octave, an octave and a fifth, or two octaves higher. They rise in a few milliseconds and fall in a slightly bent line, and stay
  in tune with the note.
- **Moving pictures.** A mark runs along LFO 1 and 2, and along the envelopes from the last note on. The pictures of warps and effects follow
  the LFOs and envelopes that modulate them. They take no part of the sound's processor and at most a quarter of the other one, wait while a
  knob turns, and stand still when nothing moves. **Animations** on System page S6 turns them off.

### Changed

- M Librarian 0.9.4 names Cloud among what another firmware does not play.

## 0.10.0 — 2026-12-31

### Added

- Display Color has **Teal**: the grain and the shadows of Maroon in a deep pale teal. No more work for the M than Maroon, and
  none for its DSPs, whose firmware is as in 0.9.0 but for its number.

## 0.9.0 — 2026-12-31

### Added

- The warp **Mask**: a bit mask on the phase of the wave. Parts of the cycle change places, 127 masks from a fine grain to whole quarters,
  and the loudness stays. A source on the amount steps through the masks.
- The warp **PD**: phase distortion. The wave runs faster and faster past its zero crossings and rests on its peaks, so a sine becomes a
  square. Both work in the Classic and the Modern engine, on each oscillator, and cost less than the warp Bend in Classic.

### Fixed

- **Display Color** is kept without STORE. The M stores it by itself two to three seconds after the last touch. Before, it was gone after power off
  unless STORE was pressed on that page.

### Checks

- The tests start from Waldorf's own file of 1.11 now. What the page makes carries a checksum, and the page checks its result.

## Installer page and M Librarian 0.9.3 — 2026-12-31

- The page remembers your file of 1.11 in the browser. It is asked for once. **Forget it** removes it.
- The desktop librarian opens the installer in a window of its own, which remembers the file too and works without a connection.
- The librarian says when a sound has a warp that the other firmware does not play.

## Installer page — 2026-12-30

- A choice of the version to install, from 0.3.0 on. The page says which one the M runs and which one it installs.
- This list of every change.

## 0.8.0 — 2026-12-31

### Changed

- **Effects keep their own settings.** Another effect on the dial used to take over the values of the last one. Now each has its own, with
  its modulation, until another sound comes. One that is new in the sound starts with settings that suit it.
- **CARRIER** of VocKeys: to the right a saw an octave below joins each note, in the place of noise.
- **The picture of the effect** shows every dial. WALK, DAMPING, SPREAD, SCATTER, SIZE, TONE, LOWCUT, PITCH, DECAY, CARRIER and DEPTH did
  nothing to it before.
- All effects need a little less of the DSP.

### Sounds

- VocKeys sounds with CARRIER right of the middle play the octave now, not noise. An old Vocoder sound loads with CARRIER in the middle.

## 0.7.1 — 2026-12-31

### Changed

- The delay **Carter** is called **Trap**. It sounds the same, and sounds with it load as before.

### Fixed

- An effect that MIDI set by one of the retired numbers (4 or 5) was converted as an old sound when stored and loaded again.
- M Librarian 0.9.1 no longer writes sounds to an M with Depattern fw 0.6.0 or older. The effects have other numbers there, so Water was
  stored as VocKeys. It asks for an update of the M first. Reading and the full backup work with every version.

### Checks

- One gate with a hard verdict for each check, on exactly the images that are released. See
  [HOW-IT-IS-CHECKED.md](docs/HOW-IT-IS-CHECKED.md).

## 0.7.0 — 2026-12-30

### Changed

- **VocKeys** no longer scratches. Two saws per note drifted against each other and took overtones out and in again; now one clean saw
  plays each note. The bands follow your sound without trembling, and the effect comes out as loud as what goes in.
- **Water**: BUBBLE is gone and the drops with it. In its place **SHIFT** moves the bands that play by up to 1 kHz down or up, in tenths
  of a Hz near the middle. SIZE is now how long a swell lasts.
- The level control behind every effect sees a peak 0.4 ms before it comes out and turns it down in time. It cut the tops off before.

### Removed

- The drone **Vocoder**. VocKeys has taken its place.

### Sounds

- A sound with the Vocoder loads as VocKeys and one with Water loads without its bubbles, from the M's memory and from SysEx.

## 0.6.0 — 2026-12-30

### Added

- The effect **VocKeys**: the vocoder on your keys. Each held note plays its own saw at its pitch, with bends and glides. CARRIER goes
  from your own sound over the saws to noise, PITCH moves the notes by semitones, and the highs of the sound come through.
  The Vocoder stays as it is.
- Sounds of the Tallent Edition 1.4.0 load with their envelope curves and Detune modulation, from SysEx and from a bank.

### Changed

- With PUNCH or a curve of the VCA the level moves in every sample instead of every 3.2 ms, and a fast decay keeps its whole
  peak. From the Tallent Edition 1.4.0. Sounds without them are as before, bit for bit.
- Less load: with eight voices the DSP does some 15 % fewer instructions than under the Tallent Edition 1.3.0. The faster oscillators
  are from the Tallent Edition 1.4.0, and sounds come out the same.
- The pictures of the envelopes show PUNCH and the curves, and turn to the envelope whose curve you change. A loop of the Wave or the
  Free envelope shows once, with a bar below what repeats.
- The installer page shows the screens of the M in motion.

### Fixed

- A strongly negative attack curve climbed to some 80 % and then jumped to the top. It now arrives there.

## 0.5.0 — 2026-12-30

### Added

- The effect **Water**, after WATER of FASCIA in RIFT: the sound opens narrow bands of itself. BUBBLE goes in small steps from no
  bubbles at all to a stream of them. DEPTH is where the water begins, BEND how far a bubble climbs, SIZE how long it rings.
  By an estimate from an emulator it costs less processor time than the Vocoder.

### Changed

- MAX comes right after Off on every dial that chooses a modulation source, not on MODCTR alone.

## 0.4.0 — 2026-12-30

The name is Depattern fw from here on.

### Added

- Display Color has Maroon: graphite and maroon, with grain and a shadow of pixels behind boxes, as on the pages of this project.
  A change of the page takes about a million cycles of the processor more, some 13 ms.
- A mark: a D of pixels that comes apart. It is on the pages and the desktop apps.

### Changed

- The installer page is new, after the patcher for the Digitone II.
- The display keeps 156 colors instead of 188. The pages use 14 to 20 at a time.

## M Librarian 0.8.0 — 2026-12-30

- Knows VocKeys, and reads the sounds and banks of the Tallent Edition 1.4.0.

## M Librarian 0.7.0 — 2026-12-30

- Knows the effect Water of Depattern fw 0.5.0.

## M Librarian 0.6.0 — 2026-12-30

- **Back up everything** saves what the M has inside in one zip file: sounds, Multis, user wavetables, Transitions and settings.
  Choose the top folder of the SD card on the computer, and the card is in it too. The M cannot send its card over USB.
- **Open file** takes such a zip file, and zip files of an SD card with sound banks in them.
- **Restore to the M** writes the backup back. It saves what the M has now first, writes only what differs, and leaves the
  settings alone, for they hold the tuning of the filters. A sound bank goes back whole only to the firmware that it is from.

## M Librarian 0.5.0 — 2026-12-30

- The mark, also as the icon of the desktop apps.

## M Librarian 0.4.0 — 2026-12-30

### Changed

- A new look for the librarian and the installer page, from one file (`web/look/look.css`). The librarian has a version of its own from
  here on, in `librarian/VERSION`.

## 0.3.0 — 2026-12-30 (not yet run on hardware)

### Added

- The start screen and the System pages show the version of Depattern fw.
- M Librarian, in the browser and as a desktop app.

### Changed

- The Wine color is closer to the red of 1.11.

### Fixed

- The M can install DSP firmware again. In 0.1.0 and 0.2.0 the program that writes the flash of a DSP stopped before it began, also on the way
  back to other firmware.

## 0.2.0 — 2026-12-30 (built as 1.3.0-dp2, not published)

### Added

- Shift with Attack or Decay of an envelope sets its curve, on the knobs, the dials and the encoders below the display. Shift
  with a time of the Wave envelope, or of Free before its release, sets the curve of that envelope.
- Display Color on the System page S6: Blue, Wine or Amber. STORE keeps it, as the other settings there.

### Changed

- Carter, Grains and Vocoder take no more of the DSP than the effects they replace. Carter has 12 taps on a grid of
  3 by 4, Grains plays three grains at a time.
- Envelope shapes take no time in a voice without punch and curves.

## 0.1.0 — 2026-12-30 (built as 1.3.0-dp1, not published)

### Added

- ENV>Punch (page 19 of ENV): PUNCH holds the VCA and VCF envelopes at the top for up to 50 ms, and with Attack 0 opens them in one step
  of 0.4 ms instead of three. VCA.ATK and VCA.DEC bend the attack, and the decay and release.
- ENV>Curves (page 20): VCF.ATK, VCF.DEC, and WAV.CRV and FRE.CRV, which bend each segment of the Wave and Free
  envelopes. All curves go from -64 to +63; 0 is the curve of 1.11.
- OSC>DetuneMod (page 13 of OSC): a source and an amount for the Detune of each oscillator, up to a semitone each way.
- Effects Carter (a delay with 16 taps on a grid of 4 by 4, and a Walk through it) and Vocoder (12 bands).

### Changed

- Every MODCTR starts at MAX, also after a push of its dial, and MAX comes right after Off.
- Carter takes the place of Spiral, Grains that of Crystal, and Vocoder that of Room. Sounds of the Tallent Edition load
  with Carter for Spiral, Grains without Scatter for Crystal, and Hall for Room.
- LOCK keeps the effect only: envelope shapes and Detune modulation change with the sound.

### Fixed

- The names SIZAMT1 and SIZAMT2 no longer end in a stray character.

## 1.3.0 — 2026-12-28

### Added

- Main Encoders on page S6: Swapped selects sounds with the Sound/System encoder
  and pages with the Single/Multi encoder (#11). Stock is the default.
- Envelope Dials on page S6: Grouped puts the four times of the Wave and Free
  envelopes on the left dials and the four levels on the right dials (#11).
  Stock is the default.

## 1.2.1 — 2026-12-28

### Fixed

- The Aux outputs of a Multi follow the Aux setting of each part again. In 1.2.0
  parts could play on another output than the one set, or not be heard (#10).

## 1.2.0 — 2026-12-27

This version updates the DSP too. The installer sends both files over USB.

### Added

- Oscillator warps for the Classic and Modern modes, with the same warp types
  found in Xfer Serum: Sync, SyncHalf, SyncWin, Bend, PWM, Asym, Flip, Mirror,
  Quantize, FM, AM, RM and FM Noise. Mode, amount and modulation are separate
  for each oscillator, and the display shows the wave.
- Voice Spread, a modulation source that gives each new note a different offset.
  Use it to spread voices in pan, pitch, cutoff or anything else.
- Stereo effects from the Microwave XT Tallent Edition: Spiral, Crystal, Hall and
  Room. Every setting takes modulation. An effect uses two of every eight voices.
- LOCK on MIX>Effect2 keeps the current effect as you browse presets.
- Shift and the Wavetable or Wave dial changes the warp mode or amount from any
  page.
- Press Store on the open Store page to go to the slot you stored to last.
- Sounding voices are held when presets are changed, like the Microwave XT. New
  notes have the new sound. There's a system preference for the old behavior if
  you prefer it for some reason.
- RPN 0 sets the pitch bend range of a part.
- Tallent Edition Sounds: a bank of 128 sounds that show off the new features.
- The installer page loads sounds over USB: the Tallent Edition Sounds, or a bank
  file from your computer. It saves the old bank first.

### Fixed: MIDI

- Bend range messages no longer change Osc 2 Octave.
- SysEx and NRPN edits take effect right away and in order.
- SysEx edits sent right after a program change no longer get lost.
- A Program Change for layered parts loads each sound once. With four parts, 1.11
  loaded each one four times and held up MIDI for a third of a second or more.
- Editors can switch between Single and Multi while a System, Store or Multi page
  is open.
- The M no longer stops playing when a connected computer doesn't read from USB.
- The arpeggiator no longer stops after 50 days without a restart.

### Fixed: panel and display

- Envelope pictures show the actual curves, times and loops.
- The VCA Scale pages play the selected voice, like the VCF Tune pages.
- The Recall row always names the sound that Recall loads.
- Pressing the dial on a Transition number loads that Transition.
- AutoTune VCFs no longer silences sounds in the Modern mode or with a
  Transition.

### Changed

- Presets load in about 10 ms, even with user wavetables or a Transition. 1.11
  took up to 1.3 seconds.
- Loading a sound in one part of a Multi no longer interrupts the others.
- Bank Select waits for the next Program Change.
- The M starts in one second instead of six.
- User wavetables and Transitions load without the Transferring dialog, and
  sounding notes continue when you change a user wavetable.
- The panel and display are faster:

  | | 1.11 | This version |
  | --- | --- | --- |
  | Another page of the panel | 60 to 90 ms | 15 to 20 ms |
  | Knob under the display | 10 to 45 ms | 2 to 10 ms |
  | Pot, for example Cutoff | 100 to 130 ms | 25 to 30 ms |
  | Program Change | 125 ms | 10 ms |
  | Store page and System page | 220 ms | 30 to 40 ms |

- The sound follows a pot in 2 to 3 ms instead of 8 to 11.
- The LEDs of Mode, Glide, Osc 2 Sync and Multi respond right away.
- Storing takes less than 10 ms and doesn't interrupt the sound. 1.11 froze for
  one to five seconds. If the power fails, the slot has either the old or the new
  sound, and all other slots are safe.
- You can send a whole bank of sounds over USB without pauses.
- Arrangements open in 50 ms, and switching between Single and Multi takes 15 ms.
  1.11 took more than a second.
- Init Sound, Random Sound and changing the oscillator mode leave the other parts
  of a Multi alone.
- Editors can read a sound in 3 ms and a bank in half a second, without
  interrupting the sound.
- Done! and other System messages no longer freeze the M.
- SD card functions are faster:

  | | 1.11 | This version |
  | --- | --- | --- |
  | Load Current Bank | 3.6 minutes | 3 seconds |
  | Load Multi Bank | 2 minutes | 1.5 seconds |
  | Restore all from SD | about an hour | 1 minute |
  | Import 8bit or 16bit User WT | 32 seconds | 0.8 seconds |
  | Import Transition | 12 seconds | 1.7 seconds |
  | Save Current Bank | 3.5 seconds | 0.9 seconds |
  | Dump all sounds to SD | 1 minute | 15 seconds |
  | Update DSP Firmware, 16 voices | 10 minutes | 10 seconds |

- Update DSP Firmware updates both DSPs of a 16-voice M and restarts it. Flush all
  transitions replaces Update EXP Firmware.
- Fast knob movements no longer lag behind on DIN MIDI.

### Fixed: sounds and parts

- Transitions with a backward loop at or near sample 0 no longer distort.
- BWD loops no longer add noise at low notes.
- The wavetable Wave22 PSax plays the right waves.
- User wavetables in the Modern mode are clean and as loud as the factory tables.
  1.11 added a loud false overtone and played them 6 dB quieter.
- Humanize works for LFO 2.
- The Global LFO stays in time with MIDI clock. 1.11 ran up to 1% slow.

### Fixed

- The installer no longer stops with "The M refused the update (status 0)" right
  after you power on an 8-voice M.

Thanks to Nick Breinich for three of the fixes: SysEx after a program change,
layered parts and the Recall row.

## 1.1.0 — 2026-12-25

### Added

- V.MAX on the Voice Allocator page limits the voices a sound can use in Single
  mode. It's saved with the sound.
- V.STEAL and V.MAX are gray where they have no effect.
- Single/Multi LED on page S4: Blink works as in 1.11, and Fade is a slow fade.

### Changed

- The Store page says sound or arrangement instead of record.

### Fixed

- A full SysEx queue over USB no longer garbles messages or loses notes.
- Restarting a file transfer no longer stops the M, and the last block can be sent
  again if the reply got lost.
- Engine and Glide edits over MIDI reach the right part, on every page.
- NRPN works with MPE on.
- Knob Pickup and Scale keep track of knobs you moved in a mode with Jump.
- Shift with the page encoder or on a modulation source moves one step per
  detent.

### Fixed: panel and display

- The Store page follows fast turns of the Sound encoder.
- The Store page no longer warns about the slot you just stored to.
- An arrangement stored to another slot takes the new slot number.

Thanks to Nick Breinich for the fixes and the Fade LED.

## 1.0.0 — 2026-12-23

First public release of the Waldorf M Tallent Edition, for units with firmware
1.11.

### Fixed: MIDI

- With MIDI Clock Mode at Auto, the arpeggiator follows the incoming clock. 1.11
  ran at double speed.
- With MIDI Clock Mode at Int, the arpeggiator ignores external clock.
- Switching MIDI Clock Mode from Ext to Int or Auto no longer plays a burst of
  notes.
- Incoming clock is timed to the microsecond.
- The arpeggiator goes back to the internal tempo when external clock stops.
- Notes right after a program change or a SysEx message play with the new sound.
- Bank Select in Multi mode loads the right sound, not the one after it.
- Program changes reach the other parts of a Multi too, even while the Multi page
  is open.
- SysEx messages sent without pauses no longer overwrite each other, and an
  unfinished one no longer silences DIN MIDI.
- The M keeps up to 512 messages while it stores a sound, so notes no longer go
  missing or hang.
- Reading a sound over SysEx no longer stops MIDI for half a second.
- Multi dumps go out on DIN once instead of twice.
- Switching between Single and Multi over SysEx takes effect before the messages
  after it.
- Transitions changed over SysEx play right away.
- Every Global parameter can be read and set over SysEx.

### Fixed: sounds and parts

- Held notes and the sustain pedal are separate for each mono part, so parts of a
  Multi no longer drone or miss notes.
- Mono parts return to a held note with the original velocity.
- Changing the play mode no longer leaves notes hanging.
- All Notes Off works in the mono play modes.
- Parts without voices stay silent instead of playing on the voices of other
  parts.
- Lock VCF gives the other parts the right Env Amount, Env Velocity and Keytrack.
- Parts with Lock VCF have the right filter when a Multi loads.
- The Global LFO syncs to clock with the arpeggiator off, and runs at the rate you
  set without sync.
- Recall also restores the arpeggiator and LFO sync settings.
- Sounds loaded in quick succession arrive complete.
- User wavetables arrive complete. One lost sample used to shift all of the waves.
- Changing Voices, Enable or Aux in a Multi no longer drops notes.
- Sounds in the Modern mode load in 0.15 s instead of 0.4 s.
- Pan R63 is all the way to the right.
- Single mode uses the whole keyboard and the Global velocity curve after a split
  Multi.
- The arpeggiator works with MPE keyboards, and notes start with the bend, slide
  and pressure already set on the channel.
- An arpeggiator that's off no longer stops a sequencer or blocks the keys.
- No more stuck voices after a Recall, an engine change or a Multi change.
- Parts with different user wavetables each play the right ones.
- The parts of an erased arrangement respond to pitch bend, controllers and
  program changes.

### Fixed: panel and display

- The display no longer flickers, and edits over MIDI show up right away.
- Fast turns of the Sound encoder count every step and load only the last sound.
- The first page after power-on shows the values of the sound.
- The ARP page no longer flickers with the beat. A dot next to the tempo blinks
  instead.
- The ARP page shows the active clock, AUTO (INT) or AUTO (EXT), and a steady
  tempo for external clock.
- The sound name no longer prints over the parameter readout in Multi mode.
- The ARP button blinks on the beat after a Stop and a Start.
- BPM starts at 40, the lowest tempo the arpeggiator plays.
- The LFO LEDs work in every range and symmetry.
- Characters past the end of a name are saved.
- There's a gap between the slot number and the sound name.
- The value bar no longer leaves pixels of the sound name behind.
- The Multi map always shows which parts are off.
- The first voice sounds as soon as a VCF Tune page opens.

### Fixed: files

- Tuning files accept decimals, and a tuning table is active as soon as you load
  it.
- Storing works after a Format. 1.11 lost the sound.

### Added

- Knob modes: Jump, Pickup and Scale, separate for Single and Multi mode.
- Shift and the Sound/System encoder goes through all pages of the panel.
- Shift and a display dial jumps between groups of modulation sources.
- Parameters the oscillator mode doesn't use are gray.
- Page titles next to the values.
- Standby for the display and the LEDs.
- NRPN for every sound parameter.
- The panel sends parameters without a controller as SysEx, and Bank Select and
  Program Change when you load a sound.
- SysEx messages for editors to read and set each part without storing it.
- Up to 16 voices for a part with the voice expansion.
- Firmware updates over USB from the installer page.
- SysEx messages to read and write files on the internal flash, such as
  Transitions.
