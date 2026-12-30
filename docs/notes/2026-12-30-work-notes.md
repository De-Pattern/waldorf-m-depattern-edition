# Work notes, 0.1.0 to 0.3.0 (2026-12-30)

## Goals
Snappier envelopes with a harder transient, log and exp shapes, MODCTR at MAX, Detune as a destination, Wave and Free envelopes that
bend, and effects in the places of Spiral, Crystal and Room: a delay on a grid (after the norns script Carter's Delay and the
Descartes sequencer idea), a granular delay, a vocoder. The new effects may cost no more than those they replace.

## Facts found in the DSP firmware 1.11
- Envelopes tick every 16 samples at 40 kHz, 0.4 ms. Attack 0 takes three ticks and decay starts at once from 99 %: the peak has no
  width, which is why it lacks snap. PUNCH gives it one.
- The VCA envelope is an ADSR, the VCF envelope an HADSR with another layout (fields 4 bytes on, stage numbers halved).
- Hooks: DSP 0x0800f25e (after the envelopes), 0x0800838c (after the pitch). Host filters 0x0800b01c (ENV pages) and 0x0800a988 (OSC pages).
- The effects' delay memory includes 0x20012000 to 0x20016000.

## Space
- Parameters 259 to 269 ride behind the effect block, which is now full: the part record ends at 270 (LOCK). A curve for each stage
  of the Wave and Free envelopes needs storage of its own.
- Host: about 84 bytes of RAM and 2.4 KB of flash are left. DSP: about 260 KB of flash.

## Cost of the effects
Instructions in a block of 0.4 ms, divisions weighted, worst case, from an emulator (not cycles of the chip):

| 1.3.0 | | 0.2.0 and later | |
| --- | --- | --- | --- |
| Spiral | 8373 | Carter | 8024 |
| Crystal | 7616 | Grains | 7578 |
| Room | 9599 | Vocoder | 8487 |

How: Carter went from 16 taps to 12 and reads four taps at once with packed integers; Grains plays three grains; the Vocoder's
filters run at half the rate. Loops must not become calls of the slow memset of 1.11, hence the compiler flag in `image.mk`.

## Emulators (tests/emulation)
- `emu.py`: single functions of the DSP: cost, sound, fuzz. `dspboot.py`: the DSP from reset.
- `board.py`: the host from reset, with FreeRTOS, LCD and the serial flash. `tour.py` draws the pages, `t_shift.py` turns the controls.
  Its unconnected buttons read as pressed at the start, which holds Shift and erases the current sound slot. Release 1.3.0 does the
  same there; it is the emulator.
- `t_install.py`: the program that writes the flash of a DSP, with power cuts. `t_hostupdate.py`: an update of the host.
- `t_sysex.py`: sounds from the librarian through the SysEx code of the firmware: 32 of 32 came back the same.

## Maroon (0.4.0)
- The frame keeps palette indices. Grain and shadows are added in `style_row()` on the way to the LCD, 16 pixels at a time, four at once
  where they are alike. So no drawing code knows of them. A shadow reaches 4 pixels to the right and down: marks and the sums of
  tiles take that in. The grain hangs on the place and stays still.
- `lcd.py` models the LCD from the bytes on its bus; `t_maroon.py` compares each pixel with a calculation of its own: no difference.
- `web/look/`: colours, grain and shadows of both web pages, the mark (`icons.py`), fonts, and the pictures of the display.

## VocKeys and Water (0.7.0)
- The scratching of VocKeys in 0.6.0, measured on a plain saw as the slow movement of narrow bands: up to 80 % at 220 Hz. Three causes:
  two saws per note a few cents apart cancel overtones as they drift; saws and input made at half the rate fold back; and an output
  2.8 times too loud, pressed against a limiter that turned down only after the peak. Now 2 % or less up to 4.5 kHz.
- One saw per note from a 32 bit phase at the full rate, then halved. The levels of the bands are means before they are followed.
- The limiter holds a block of 0.4 ms, so the level is down when the peak comes. All effects have it.
- SHIFT of Water: two chains of four allpasses a quarter of a wave apart, and a sine. A sine came out at the wanted place with the
  other side 33 dB down or more.
- Cost of the dearest block, weighted: VocKeys 9586, Water 8873, Hall 9455, Carter 7894, Grains 7448. The Room of 1.3.0 takes 9599.

## Compiler
Tallent builds the host with GCC 7-2018-q2; this fork uses 14.2 for both images. That made the fault of 0.1.0 and 0.2.0
(see [SAFETY-AND-RESCUE.md](../SAFETY-AND-RESCUE.md)): code that runs at another address than it is linked to must call nothing.

## Open
- The first installation on a real M. Listen for dropouts with all voices, the Modern engine, warps and each new effect.
- A picture of the envelope that shows punch and curves.
- A curve for each stage.
- A vocoder that takes one part of a Multi as its voice.
