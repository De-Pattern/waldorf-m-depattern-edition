# How a build is checked

What stands here is done for each build. What is not done stands here too.

## The gate

`python3 gate.py` in `tests/emulation` runs 44 checks on the two images of a build. Each has a hard verdict. `package.py` packs a build
only when all of them passed on exactly these images, by checksum, from committed source. Its record is `gate-<version>.json`.

| Check | Catches | Cannot see | Shown to fail on |
| --- | --- | --- | --- |
| bit | any change of the plain sound against 1.3.0 | sounds that use new features | the same, for a single sound |
| bit60 | the same in 60 random sounds | parameters that these 60 miss | decay of the amplifier 0.001 % faster |
| load | more work for the DSP than 1.3.0 at its worst | real clock cycles: waits for memory and caches | a wait of 3000 loops in every effect block |
| cost | an effect dearer than Room | the same | VocKeys with four more bands; a wait of 3000 loops in every effect block |
| sound | VocKeys: overtones that come and go, cut peaks | other effects, taste | the limiter comes a block late, VocKeys too loud |
| steady | overtones of VocKeys that tremble | the rest of the chain | levels of the VocKeys bands tremble |
| warps | Mask, PD and Cloud: cost, false tones, level, faults in random use | the older warps, taste | Mask without its smooth edges; Mask that sets bits and does not flip them; PD writes outside its block; PD aliases on high notes; Cloud with one grain only |
| warppage | a wrong name or picture on the warp page | the real panel | the name of a warp is missing; PD without a picture |
| moving | moving pictures: a mark that stands or leaves traces, also of an LFO, drawing at rest, notes that wait | how smooth it looks, exact times of a real M | the pictures are drawn at rest too; the end of a note does not reach the picture; the pictures move although they are set to Still; the mark of an LFO is not wiped |
| feel | notes, knobs or pages slower than on the official 1.11, lost turns, a stack that runs full | the DSP side, MIDI over real wires | a note waits for the picture |
| redpage | pages in Red that take longer than on the official 1.11, a knob that shows late | the real panel | not shown yet |
| soak | late or lost notes, a stop, lost memory in random playing and editing with moving pictures | hours of use | not shown yet |
| arp | an arpeggiator that stays silent or stumbles: every mode, its own clock, one from outside that stops or goes away | the keys of a real keyboard | not shown yet |
| ratchet | Trap: clicks when it walks or when a setting is moved by an LFO | how it sounds | Trap moves its levels at once |
| power | a display colour that is lost at power off, stores without an end | a power cut in the very second of the store | a new display colour is not stored; the display colour is stored again and again |
| official | test images that differ from what the patcher makes of the official 1.11 | - | the page patches a byte wrong |
| fuzz | effects that write outside their memory, NaN | rare combinations | Hall forgets to wrap its ring; NaN in the state of Hall |
| envelopes | levels out of range, a changed neutral curve | the analog VCA | a curve that goes over its end |
| dspboot | a DSP image that does not start | clock, codec and links are answered, not modelled | the DSP jumps to nowhere at its start; the DSP hangs at its start |
| dsprun | faults in the interrupts | their real timing | a fault in the interrupt of the link |
| link | messages from the host that get lost or are taken damaged | noise on the wires, exact timing | an interrupt of the DSP that never returns; the DSP takes a damaged batch |
| update | an update that touches the boot loader or takes a damaged file | Waldorf's boot loader: we do not have its code | the host takes a transfer with a wrong checksum; the copier starts one page early, in the boot loader; the copier erases only the first page |
| install | a DSP that cannot be repaired after a power cut | a power cut that damages the chip | the first sector of a DSP is written first, not last; the DSP loader leaves out the last word of a block |
| flash | firmware that writes to its own flash or the option bytes in use | functions that the run does not reach | the host writes into its own program flash; the running firmware erases a page of itself |
| updown | a start with old or newer storage that hangs | a real, worn flash chip | the host crashes at its start |
| recall | sounds lost over a restart | the same | the host crashes at its start |
| sysex | sounds that change on the way from or to the librarian | a slow or broken USB link | an old Vocoder sound keeps its pitch; curves of Tallent sounds are not limited; another sound finds the old settings |
| fields | old sounds that are converted wrongly, sounds that an older version cannot read | - | an old Vocoder sound keeps its pitch; an older sound gets what lay behind it as its symmetry |
| follow | a knob that opens the wrong page, a page that jumps with MIDI or between two knobs, notes that wait for it | how it feels | a knob opens the page beside its own; the page follows MIDI too; two knobs throw the page back and forth; a dial below the display opens the page of another parameter |
| symmetry | an LFO symmetry that modulation moves past its ends or for the wrong LFO | how it sounds | a modulated symmetry goes past the end of the knob; LFO 2 takes the modulation of LFO 1 |
| aux | a part of a Multi that loses its sound to an effect on another output | the switches on the board | a part on another output feeds the effect |
| fxvolume | an effect that crackles while the volume moves | - | the volume moves the samples of the effect twice |
| tail | an effect that ends with a click | how it sounds | a tail ends at once |
| cache | code that waits for the flash too often: instruction counts do not show it | the real waits, which the load meter shows on the M | the busy functions lie where the linker likes |
| chaos | what the host sends under random use and the DSP does not take: a stop, a number that is none, a note without an end | hours of use | not shown yet |
| host | a modulation source missing on the dials | - | MAX is missing on the source dials |
| red | any wrong pixel on seven pages in Red, its glow and its outlines | the other pages, the look of the real panel | the glow forgets the row below |
| moved | a way into or out of the code of 1.11 in the ITCM RAM that leads to the wrong place | - | a function of 1.11 in the ITCM RAM is forgotten; a branch of 1.11 in the ITCM RAM is not sent on |
| amps | steps of the amplifiers in a bent envelope, amplifiers of an effect that close at volume 0 and open with a click | the real amplifiers | the amplifiers of an effect close at volume 0; the samples jump with the amplifier, as in 1.4.0; the samples fall to the bottom at volume 0 again |
| maroon | any wrong pixel on seven pages | the other pages, the look of the real panel | a shadow one pixel too far; the glow forgets the row below |
| teal | the same in Teal | the same | a shadow one pixel too far; Teal without its grain; Teal comes out as Maroon |
| colour0 | a crash with the stock colours | - | a wrong colour table stops the screen |
| effects | settings of one effect in another, knobs without a picture, old pictures | the effect pages with the lock or in Multi | the settings of one effect stay in the next; a knob without a picture; the picture is not drawn again |
| effectpage | a crash on the effect page | - | the effect picture writes to nowhere |

The last column is from `broken.py`: it builds the firmware with one fault at a time and runs the check that has to notice. All
67 faults were caught. The first run of it found holes: a DSP that hangs at its start, a start sector written too early, trembling
bands in VocKeys and the link from the host all went by unnoticed until the checks were made sharper.

The baseline is the Tallent Edition 1.3.0. Without new features a sound has to be the same as there, sample for sample. The images
under test are made from Waldorf's own file of 1.11, and 1.3.0 made from it is the released one, byte for byte.

## The emulators and the real M

| | In the emulators | In the M |
| --- | --- | --- |
| Processors | The machine code runs, one instruction after another (Unicorn) | The same code, with caches, waits for memory and real cycles |
| Load | Counted instructions, divisions weighted, against 1.3.0 | Not measured. Fewer instructions than 1.3.0 make dropouts unlikely, not impossible |
| Speed of the main processor | About a seventh of the real one: screens take longer | |
| Sound | The numbers that go to the converters | Converters, analog filters and amplifiers come after them |
| Other hardware | Clocks, codec, USB and panel give the answers the firmware waits for | Real parts, noise and wear |
| Serial flash | Reads, writes and erases, with cuts of the power | Also wear and slow blocks |
| Boot loader | Not run: we do not have Waldorf's code | It starts the main firmware |

## Hardware facts

| Fact | Where from | |
| --- | --- | --- |
| Main processor: STM32L4, Cortex-M4 | Registers that the firmware uses, headers of the Tallent Edition | Confirmed by code that runs, not by a look at the board |
| Firmware of the main processor starts at 0x08008000, the 32 KB before it are the boot loader | Start of Waldorf's file, code of the update | Confirmed |
| DSP: STM32F767, Cortex-M7, 1 MB of flash | Registers (manual RM0410), the installer of the Tallent Edition | Confirmed by an installation on a real M |
| 40 kHz, blocks of 16 samples, 128 in a round of 3.2 ms | DSP firmware | Confirmed |
| Files are DfuSe files with a checksum | Files of Waldorf and Tallent | Confirmed |
| Both Bank/Part buttons at the start bring up the boot loader | Waldorf's instructions | Confirmed on a real M |
| ST's boot loader in the ROM of a DSP can repair it | Manual of ST | Not tried by us on an M |

## Review

A reviewer that did not write the code (a separate AI agent with a read-only task) went through 0.7.0. It found no fault that stops an M
or takes away the way back. It did find sounds that the librarian stored with another effect on older versions, and four checks that
passed on faults they should have caught. All of that is fixed since 0.7.1, and those faults are in `broken.py` now. Versions after
0.7.0 went through the gate, not through another review.

## Not in place

- Nobody has compared a recording of a real M with the emulator yet.
- One unit runs this firmware so far.
