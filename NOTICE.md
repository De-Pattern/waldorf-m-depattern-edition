# Source and licensing

The extension's code, tools, protocol documentation and new features guide are
provided under [MIT](LICENSE).

Waldorf's firmware for the M and its manuals are not included.
Users obtain firmware 1.11 separately. The patch holds only this project's code
and the addresses of the places it replaces. `include/` declares the names,
addresses and fields of firmware 1.11 that the code uses, with a few short
helpers of ours to reach them, and holds no code of it. Patched firmware files
contain Waldorf's code and are local outputs, not release assets.

This is an independent, unofficial project. It is not affiliated with or endorsed
by Waldorf Music. Product names identify the products this project works with and
belong to their owners.

## Libraries

`lib/` holds the headers of the open-source libraries that firmware 1.11 is built
with. Each keeps its own license:

| Library | Author | License |
| --- | --- | --- |
| [mcu_stm32l4xx](https://github.com/sourcebox/mcu_stm32l4xx) | Oliver Rockstedt | MIT |
| [FreeRTOS](https://www.freertos.org) 10.1.1 | Amazon.com, Inc. | MIT |
| [littlefs](https://github.com/littlefs-project/littlefs) 2.1.0 | Arm Limited | BSD 3-Clause |
| [Space Grotesk](https://github.com/floriankarsten/space-grotesk) and [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono), in the installer page | their authors | SIL Open Font License 1.1 (web/look/fonts) |
| [FatFs](http://elm-chan.org/fsw/ff/) R0.14 | ChaN | FatFs license (BSD style) |

`lib/mcu_stm32l4xx/mcu/core/SysTick.h` is changed here: `getClockCycles` counts a
wrap of the counter whose interrupt has not run yet.

`fastpow2` in `include/dsp/fastmath.h` comes from
[fastapprox](https://github.com/romeric/fastapprox) by Paul Mineiro, under this
license:

```
Copyright (C) 2012 Paul Mineiro
All rights reserved.

Redistribution and use in source and binary forms, with
or without modification, are permitted provided that the
following conditions are met:

    * Redistributions of source code must retain the
    above copyright notice, this list of conditions and
    the following disclaimer.

    * Redistributions in binary form must reproduce the
    above copyright notice, this list of conditions and
    the following disclaimer in the documentation and/or
    other materials provided with the distribution.

    * Neither the name of Paul Mineiro nor the names
    of other contributors may be used to endorse or promote
    products derived from this software without specific
    prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER
OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.
```
