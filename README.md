# Deviant

A generative Plaits voice for the **M-VAVE FM-1**: sixteen synthesis engines after Mutable Instruments Plaits,
through a low pass gate, played by a generative melody sequencer, with a black hole reverb, a ping-pong delay and a
random LFO. The name is a nod to Arturia's MicroFreak, another digital synth built around Plaits oscillators.

![Deviant's SOUND page](app/docs/img/screen-sound.png) ![Deviant's SEQ page](app/docs/img/screen-seq.png)

**Status: early development.** It builds and passes its tests in the simulator. It has not been played on an
FM-1 yet.

How to play it: [app/docs/MANUAL.md](app/docs/MANUAL.md).

## Where it comes from

Deviant continues **FM-PLAITS** by [@narti_live](https://instagram.com/narti_live)
([Narti-Live/fm1-fm-plaits](https://github.com/Narti-Live/fm1-fm-plaits)), which ran on M-VAVE's FM1 Open SDK. The
first commit here is FM-PLAITS's source as published. Deviant keeps its sound (the Plaits-derived engines, the low
pass gate, the reverb and delay, the step sequencer) and its generator, and moves them onto
[fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp):
open source from top to bottom, built on Linux, with room to grow (the firmware is 124 KB of the 581 KB app slot).
The clock, transport, MIDI, controls, saved settings and screens are new.

## Layout

| Path | What |
| --- | --- |
| `app/app.c` | the app: clock and transport, MIDI, controls, settings, screens |
| `app/gen.c` | the generative melody (FM-PLAITS's) |
| `app/dsp/` | the Plaits-derived voice, low pass gate, reverb, delay and step sequencer (FM-PLAITS's); `fpl_port.h` stands in for M-VAVE's SDK |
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

Back up your FM-1 first. With Python 3 and fm1-base's MIDI tools (`cd base && uv sync --frozen --group device`):

    base/.venv/bin/python base/tools/fm1_install.py --classic app/build/deviant.fwsc

If an install is cut off, the FM-1 waits in update mode: plug it in again and run the same command. To go back,
install another firmware, or M-VAVE's official firmware with their updater.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Parts keep their own licences: see [LICENSING.md](LICENSING.md).

M-VAVE and FM-1 are trademarks of their owners, and MicroFreak is Arturia's. Plaits is a Mutable Instruments design.
Deviant is not affiliated with or endorsed by any of them.
