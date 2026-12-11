# Deviant

A playable synth for the **M-VAVE FM-1**, on sixteen synthesis engines after Mutable Instruments Plaits. Shape a
sound with a filter, two envelopes (or a low pass gate), an LFO, a cycling envelope, a mod matrix, a reverb and a
delay. Keep it in one of 128 presets. Play it from the keys, with velocity and pressure, or from a sequencer over
MIDI. The name is a nod to Arturia's MicroFreak, another digital synth built around Plaits oscillators.

![Deviant's boot screen](app/docs/img/screen-boot.png) ![Deviant's HOME page](app/docs/img/screen-home.png) ![Deviant's FILTER page](app/docs/img/screen-filter.png)

**Status: v0.3 in development.** It builds and passes its tests in the simulator and in fm1-emu. It has not been
played on an FM-1 yet. The plan, with what comes next (an arpeggiator and a sequencer):
[DESIGN.md](DESIGN.md).

How to play it: [app/docs/MANUAL.md](app/docs/MANUAL.md).

## Where it comes from

Deviant continues **FM-PLAITS** by [@narti_live](https://instagram.com/narti_live)
([Narti-Live/fm1-fm-plaits](https://github.com/Narti-Live/fm1-fm-plaits)), which ran on M-VAVE's FM1 Open SDK. The
first commit here is FM-PLAITS's source as published. Deviant keeps its sound (the Plaits-derived engines, the low
pass gate, the reverb and delay) and moves it onto
[fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp):
open source from top to bottom, built on Linux, with room to grow (the firmware is 130 KB of the 581 KB app slot).
The held-note voice, the filter and envelopes, the presets, MIDI, the controls and the screens are new. FM-PLAITS's
generative melody and step sequencer are in the history (v0.1) and come back as the sequencer's GENERATE in v0.4.

## Layout

| Path | What |
| --- | --- |
| `app/app.c` | the app: the note stack, MIDI, presets and settings, controls, screens |
| `app/params.c` | the parameter table (presets, pages, CC map) and the factory presets |
| `app/dsp/` | the voice: the Plaits-derived engines and low pass gate, reverb and delay (FM-PLAITS's), with Deviant's gate, filter and envelopes; `fpl_port.h` stands in for M-VAVE's SDK |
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
