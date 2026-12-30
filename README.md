# <img src="web/look/icons/icon-192.png" width="48" alt=""> Depattern fw for the Waldorf M

An unofficial firmware extension for the Waldorf M, and a librarian for its sounds. It builds on the
[Waldorf M Tallent Edition](https://github.com/brandon-tallent/waldorf-m-tallent-edition) 1.3.0 by Brandon Tallent and on Waldorf's
firmware 1.11.

**[Open M Librarian](https://de-pattern.github.io/waldorf-m-depattern-edition/)** ·
**[Install the firmware](https://de-pattern.github.io/waldorf-m-depattern-edition/patcher.html)** ·
**[Download the desktop librarian](https://github.com/De-Pattern/waldorf-m-depattern-edition/releases/latest)**

> **Test version.** An earlier version runs on a real M. Version 0.5.0 has run in emulators only. Read
> [Safety and rescue](docs/SAFETY-AND-RESCUE.md) before you install it.

![Four screens of the M in Maroon with their dials turning: an envelope, the Wave envelope, Carter and Water](docs/images/screens-moving.gif)

- Envelopes with PUNCH and curves. Hold Shift to bend a stage.
- Detune of each oscillator as a modulation destination, MODCTR that starts at MAX, and MAX right after Off on every source dial.
- Four new effects: Carter (a grid delay), Grains, Vocoder and Water.
- A display in Blue, Wine, Amber or Maroon, which has grain and pixel shadows.
- A librarian for this firmware, the Tallent Edition and Waldorf 1.11, with a backup of everything in one zip file.

[All features](docs/FEATURES.md) · [Changes](CHANGELOG.md) · [Work notes](docs/notes) · [Messages for editors](PROTOCOL.md)

![M Librarian](docs/images/librarian.png)

## Installing

You need Waldorf's own firmware 1.11, `M_FW_1_11.zip`, from
[Waldorf's page](https://waldorfmusic.com/my-hardware-m-firmware-updates/). The
[installer page](https://de-pattern.github.io/waldorf-m-depattern-edition/patcher.html) makes the new files from it in your browser and
leads you through the rest. This repository holds none of Waldorf's firmware.

## Building

```sh
make pages PREFIX=/path/to/arm-none-eabi- DSP_PREFIX=/path/to/arm-none-eabi-
```

This makes the patch, `site/index.html` (the librarian) and `site/patcher.html` (the installer). Both images are built with GCC 14.2.
`make check` and `make release` need Waldorf's zip file, as in the Tallent Edition; its own
[README](README-tallent-edition.md) explains them. A push to `main` publishes `site/`, and a new number in `VERSION` (the firmware) or `librarian/VERSION`
with notes in `docs/releases/` makes a release.

- `src/`, `include/`: the firmware. `src/dsp/` runs in the DSPs.
- `web/`: the installer. `librarian/`: M Librarian and its desktop shell. `web/look/`: the look of both pages.
- `tests/emulation/`: the emulators and tests. They need firmware files of your own and have the paths of the machine they
  were written on.

## License

MIT, as the Tallent Edition: [LICENSE](LICENSE). [NOTICE.md](NOTICE.md) lists the libraries. Not affiliated with or endorsed by Waldorf
Music. Brandon Tallent is not responsible for this version.
