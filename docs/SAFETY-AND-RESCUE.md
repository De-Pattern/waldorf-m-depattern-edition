# Safety and rescue

**Version 0.6.0 runs on one real M so far, 0.7.0 and 0.7.1 have run in emulators only.** You install it at your own risk.

## What an installation changes

The M has a main processor (panel, display, MIDI) and one or two DSPs (sound). Each has firmware of its own.

| Part | What starts it | Can an installation change that? |
| --- | --- | --- |
| Main processor | Waldorf's boot loader, the first 32 KB of its flash | No. Firmware goes behind it. |
| DSP | For a repair, the boot loader of ST in the ROM of the chip | No, it is ROM. |

So a firmware that does not start leaves the way open for another one. What remains is what no software can rule out: a fault of
the hardware, or a fault that nobody has seen yet. Waldorf's own page warns that switching the M off during an update can make it
unusable. Take that seriously: keep the power on.

## Before you install

1. Press **Back up everything** in the [librarian](https://de-pattern.github.io/waldorf-m-depattern-edition/). With the SD card in the
   computer, choose its folder too.
2. Download [firmware 1.11 from Waldorf](https://waldorfmusic.com/my-hardware-m-firmware-updates/) and keep it. It is your way back.
3. Have a FAT32 SD card of 32 GB or less that the M reads.

## Rescue

Try these in order.

**The M starts, but something is wrong, or there is no sound.**
Install the DSP firmware again: copy `M_DSP_Firmware.dfu` to the top level of the SD card, then Sound/System encoder, LFO,
System Service, **Update DSP Firmware**.

**The M does not start, or its panel does not work.**

1. Switch it off. Copy Waldorf's `M_Host_Firmware.dfu` (1.11) to the top level of the SD card and put the card in.
2. Hold both **Bank/Part** buttons and switch the M on. The boot loader finds the file. Press **OK**.
3. When the M runs again, install Waldorf's `M_DSP_Firmware.dfu` as above.

**Back to Waldorf's firmware from a working M:** the main file first with the two Bank/Part buttons, then the DSP file.

If the two buttons bring up nothing at all, the fault is outside of what this firmware can reach. Contact Waldorf.

## What has been checked, in emulators

- The main firmware boots from reset, draws every page, and keeps settings and sounds over a restart. In 21 seconds of use it wrote
  nothing to the program flash.
- A complete update of the main firmware over USB: the new firmware is right to the byte, and the 32 KB of the boot loader are
  untouched. A transfer with a wrong checksum is refused before the running firmware is erased.
- The program that writes the flash of a DSP: installs in both directions, right to the byte. 120 installations with the power cut
  up to three times each, at random moments: all 120 were repaired by installing again.
- The DSP firmware starts from reset and reaches its main loop as release 1.3.0 of the Tallent Edition does.

**Not checked:** the real load of the processors, and Waldorf's boot loader itself, whose code we do not have. **The rescue with the two
Bank/Part buttons is from Waldorf's instructions. We have not had to use it, and have not tried it with this firmware.** Nor have we
tried the repair of a DSP by ST's boot loader. What each check can and cannot see is in [HOW-IT-IS-CHECKED.md](HOW-IT-IS-CHECKED.md).

## A fault we found this way

Builds 0.1.0 and 0.2.0 (dp1 and dp2, never published here) could not install DSP firmware. A newer compiler had put a call of
`memset` into the small program that the M loads into the DSP, and that call led nowhere. It stopped before it erased anything. Since
0.3.0 the build ends with an error when that program refers to anything outside of itself.
