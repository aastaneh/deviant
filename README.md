# Deviant

A generative Plaits voice for the M-VAVE FM-1.

Deviant turns the FM-1 into a single-voice synth built on ports of the
Mutable Instruments **Plaits** engines (16 of them), with a low pass gate, a
generative melody sequencer, a "black hole" reverb, a ping-pong delay and a
random LFO. The name is a nod to Arturia's MicroFreak, another digital synth
built around Plaits oscillators. Deviant is not affiliated with Arturia.

![Deviant screens: boot, SOUND, SEQ, GROOVE, REVERB, DELAY, MENU (browser simulator)](docs/img/screens.png)

- **[Manual](MANUAL.md)**: every knob, page and button.
- **Install:** download the `.fwsc` from the
  [latest release](../../releases/latest) and install it with the
  [M-VAVE workbench](https://open.m-vave.com/fm1-workbench) or any FM-1
  firmware installer. Back up your projects, voices and samples first.
- **Identity:** `FM-1_8338426`.

> **Status: beta.** The firmware builds on GitHub Actions and runs in the
> browser simulator. It has not been tested on a real FM-1 yet. Use it at your own risk.

## Origins

Deviant continues **FM-PLAITS** by
[@narti_live](https://instagram.com/narti_live)
([Narti-Live/fm1-fm-plaits](https://github.com/Narti-Live/fm1-fm-plaits)).
FM-PLAITS was shipped only as a source zip and has had no updates since October
2026. Deviant keeps that work as unzipped source with a full history
(the first commit is upstream unchanged), gives it its own update identity,
and publishes GitHub releases.

## Building

The firmware is built by GitHub Actions (`.github/workflows/build.yml`) on
Windows with the JieLi PI32v2 toolchain. Every push builds it. A tag `vX.Y.Z`
also publishes a release with `Deviant-X.Y.Z.fwsc` attached. Keep
`DEVIANT_VERSION` in `app/version.h` in step with the tag.

To build locally on Windows, see [docs/FM1-OPEN.md](docs/FM1-OPEN.md#build).
To build the browser preview on Linux or macOS:

```sh
FM1_WASI_SDK=/path/to/wasi-sdk-27.0 tools/build-web-linux.sh   # -> build/preview/index.html
```

### Source layout

- `app/fpl_voice.c/.h`: Plaits-derived engines, low pass gate and scope (audio, in SRAM)
- `app/fpl_seq.c`, `app/fpl_fx1.c`: tick-locked sequencer, reverb and delay
- `app/narti.c/.h`: generative sequencer, random LFO, MIDI switch (control task)
- `app/narti_ui.inc`: screens and controls
- `app/fpl_size.h`: flash budget levels (CI picks one that fits)
- `app/version.h`: update identity and Deviant version
- `sdk/`: M-VAVE FM1 Open V14 binary SDK (separate terms, see `THIRD_PARTY.md`)
- `android/`: the same instrument as a native Android app (`android/build.sh`)
- `docs/FM1-OPEN.md`: M-VAVE's original FM1 Open V14 README

## License

GPL-3.0 with the FM1 SDK linking exception ([LICENSE.md](LICENSE.md)). The
Plaits-derived code keeps its MIT notice. The binary SDK has separate terms
([THIRD_PARTY.md](THIRD_PARTY.md)). If you share the firmware, share the source too.

## Credits

- **FM-PLAITS**: @narti_live, the original firmware this is based on.
- **Plaits**: Émilie Gillet / Mutable Instruments (MIT).
- **FM1 Open V14 and SDK**: M-VAVE.

M-VAVE and FM-1 are trademarks of their owners. MicroFreak is a trademark of
Arturia. Plaits is a Mutable Instruments design. Deviant is not affiliated
with any of them.
