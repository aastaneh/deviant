# Deviant licensing

Deviant as a whole is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text
in `LICENSE`). If you distribute it, or firmware made from it, you must also give your recipients its complete
corresponding source under the same licence, including the submodules.

| What | Licence | Where |
| --- | --- | --- |
| Deviant's own code: `app/app.c`, `app/app.h`, `app/params.c`, `app/dsp/fpl_port.h`, `build.sh`, `tests/`, `app/tests/` | GPL-3.0-only | `LICENSE` |
| From FM-PLAITS by @narti_live ([Narti-Live/fm1-fm-plaits](https://github.com/Narti-Live/fm1-fm-plaits)), adapted: `app/dsp/fpl_*.c`, `app/dsp/fpl_*.h`; GENERATE in `app/patterns.c` (from its generator, `narti.c`) | GPL-3.0-only (see below) | `LICENSE` |
| The Rajdhani typeface: `app/fonts/Rajdhani-*.ttf` (from [google/fonts](https://github.com/google/fonts/tree/main/ofl/rajdhani)), rendered into the firmware's fonts | SIL Open Font License 1.1, Copyright 2014 Indian Type Foundry | `app/fonts/Rajdhani-OFL.txt` |
| The synthesis algorithms in `app/dsp/fpl_voice.c`: C ports of Mutable Instruments Plaits | MIT, Copyright 2016-2021 Emilie Gillet (notice kept in the file) | `LICENSES/MIT-Plaits.txt` |
| fm1-base: `base/` (a git submodule) | MPL-2.0, per file | `base/LICENSE`, `LICENSES/MPL-2.0.txt` |
| felucca-bsp: `base/bsp/` (fm1-base's submodule) | MPL-2.0, per file | `base/bsp/LICENSE` |
| Three JieLi AC79 SDK files that go into every package (`uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin`) | Apache-2.0 | `LICENSES/Apache-2.0.txt` |

FM-PLAITS was published under GPL-3.0-only with an additional permission (GPLv3 section 7) for linking M-VAVE's
binary FM1 SDK. Deviant does not use that SDK, and drops the permission, as section 7 allows: its FM-PLAITS-derived
files are plain GPL-3.0-only. The first commit of this repository is FM-PLAITS's source as published, unchanged.

MPL-2.0 files may be part of a GPL work (they carry no "Incompatible With Secondary Licenses" notice). They stay
MPL-2.0 file by file: changes to them are published under MPL-2.0.
