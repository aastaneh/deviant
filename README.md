# Deviant

A playable four-voice synth for the **M-VAVE FM-1**, on sixteen synthesis engines after Mutable Instruments Plaits. Shape a
sound with a filter, two envelopes (or a low pass gate), an LFO, a cycling envelope, a mod matrix, an effect (chorus,
phaser, flanger, drive or crush), a delay and a reverb. Keep it in one of 128 presets. Play it from the keys, with velocity and pressure, through its arpeggiator,
from its own 64-step sequencer (recorded from the keys, or generated in a key), or from a sequencer over MIDI. The name is a nod to Arturia's MicroFreak, another digital synth built around Plaits oscillators.

![Deviant's boot screen](app/docs/img/screen-boot.png) ![Deviant's HOME page](app/docs/img/screen-home.png) ![Deviant's SEQUENCER page](app/docs/img/screen-seq.png)

**Status: v0.6.** New: GLOBAL's SPEAKER setting silences the FM-1 while a computer records it over USB (tried on an
FM-1). Played and tested on a real FM-1 for v0.5, the first release:
- **Voices:** four-voice POLY, as well as MONO and LEGATO.
- **CPU:** the heaviest patch (MODAL, 4 voices, low pass gate, FLANGER) peaks in the high 60s % of SOUND CPU, with
  no audible artifacts.
- **Saving:** presets and patterns survive a power cycle, and saving makes no audible click.
- **MIDI in and out:**
  - notes, program change, CCs, pitch bend;
  - clock in, followed to the 16th, with Start and Stop;
  - the arp's and the sequencer's notes out.
- **Playing:** the arpeggiator with HOLD, the sequencer (transpose from the keys, step and live REC, GENERATE),
  velocity and pressure, and the factory presets.

The plan, and what comes next: [DESIGN.md](DESIGN.md).

How to play it: [app/docs/MANUAL.md](app/docs/MANUAL.md).

## Where it comes from

Deviant runs on [fm1-base](https://github.com/charlesvestal/fm1-base) and
[felucca-bsp](https://github.com/hugelton/felucca-bsp), open source from top to bottom and built on Linux. Its
synthesis engines are C ports of Mutable Instruments Plaits. The engine, delay, reverb and low pass gate code in `app/dsp/`
was adapted from FM-PLAITS ([Narti-Live/fm1-fm-plaits](https://github.com/Narti-Live/fm1-fm-plaits), GPL-3.0), the
starting point of this repository's history: see [LICENSING.md](LICENSING.md).

## Layout

| Path | What |
| --- | --- |
| `app/app.c` | the app: the note stack, MIDI, presets and settings, controls, screens |
| `app/params.c` | the parameter table (presets, pages, CC map) and the factory presets |
| `app/patterns.c` | the transport, the arpeggiator, the sequencer and GENERATE |
| `app/splash.c` | the animated boot screen |
| `app/dsp/` | the four voices: the Plaits-derived engines and low pass gate, reverb and delay (FM-PLAITS's), with Deviant's gates, filters, envelopes and insert effect; `fpl_port.h` stands in for M-VAVE's SDK |
| `app/fm1.toml` | build settings and the package identity (`FM-1_3384`) |
| `app/tests/`, `tests/run_tests.sh` | the simulator's test scripts and the test runner |
| `base/` | fm1-base, a git submodule (with felucca-bsp in `base/bsp/`) |

## Build

    git clone --recurse-submodules https://github.com/aastaneh/deviant && cd deviant
    base/tools/setup_toolchain.sh --only jieli,ac79-sdk   # JieLi's toolchain and SDK files, pinned, into base/.toolchain
    ./build.sh                       # app/build/deviant.fwsc
    ./build.sh --host                # app/build/host/deviant_host, the simulator (needs only cc and Pillow)
    tests/run_tests.sh               # the simulator's tests and the update path

On Linux x86-64 the JieLi toolchain runs natively. On macOS, fm1-base's build runs it in a container. The build
needs Python 3 with Pillow.

## Install on an FM-1

Back up your FM-1 first. Download `deviant-0.6.fwsc` from the
[releases](https://github.com/aastaneh/deviant/releases), built from source on GitHub. Then, with Python 3 and fm1-base's
MIDI tools (`cd base && uv sync --frozen --group device`):

    base/.venv/bin/python base/tools/fm1_install.py --classic deviant-0.6.fwsc

A build of your own installs the same way, from `app/build/deviant.fwsc`. Installing a newer Deviant keeps your
presets, patterns and settings.

If an install is cut off, the FM-1 waits in update mode: plug it in again and run the same command. To go back,
install another firmware, or M-VAVE's official firmware with their updater.

### Your presets, patterns and settings when you switch firmware

- **Updating Deviant** keeps them.
- **Another fm1-base firmware** (tested with Bodhi) leaves them alone: they were all there when Deviant was
  installed again. Deviant's settings take the place where such a firmware keeps its own settings, so that firmware
  starts with its defaults when it comes back. The panel's calibration is shared, and kept.
- **M-VAVE's official firmware** (V15) erases them. Deviant then starts with its factory presets.

Deviant reads none of another firmware's saved data, so another firmware's leftovers cannot confuse it.

How a release is tested on an FM-1, installing it and leaving it again: [tests/HARDWARE.md](tests/HARDWARE.md).

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Parts keep their own licences: see [LICENSING.md](LICENSING.md).

M-VAVE and FM-1 are trademarks of their owners, and MicroFreak is Arturia's. Plaits is a Mutable Instruments design.
Deviant is not affiliated with or endorsed by any of them.
