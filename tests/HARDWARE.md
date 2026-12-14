# Testing a release on an FM-1

The Firmware Hub runs no tests of its own (thefirmwarehub.com/kb/#listed): a release is listed only once it has been
installed on a real FM-1, from M-VAVE's official V15 and from another custom firmware, and then left again for each.
These are the steps, as run for v0.5. Commands are run from `base/`, with fm1-base's MIDI tools
(`uv sync --frozen --group device`). The FM-1 is connected over USB.

    I() { .venv/bin/python tools/fm1_install.py "$1" --classic --yes; }
    info() { .venv/bin/python tools/fm1_install.py --info; }
    screen() { .venv/bin/python tools/fm1_remote.py tap HOME wait 400 screen; }

Use the release's own `.fwsc` from GitHub, not a local build. Its SHA-256 must match the release's `SHA256SUMS`.
The other packages:

- **V15:** M-VAVE's official firmware, `sdk/firmware/FM-1_015.fwsc` in
  [m-vave/fm1_open](https://github.com/m-vave/fm1_open). It is the same file as the hub's "Back to official V15".
- **Another custom firmware:** for example a Bodhi release.

Before you start, save a preset you will recognise, such as slot 22. Then:

| # | Step | Command | Pass when |
|---|---|---|---|
| 0 | Boot the release in fm1-emu | `fm1-live --fwsc deviant-X.Y.fwsc --shot 800 --lcd-only` | the boot screen shows BUILD X.Y |
| 1 | Leave to another custom firmware | `I bodhi-X.Y.fwsc`, then `info` | it runs, under its own identity |
| 2 | Install from another custom firmware | `I deviant-X.Y.fwsc`, then `info`, `screen` after a program change to slot 22 | `FM-1_3384XXYYZZ` on port `DEVIANT FM-1`; the preset is still there |
| 3 | Leave to official V15 | `I FM-1_015.fwsc`, then `info` | `FM-1_015` on port `FM-1`; V15 starts |
| 4 | Install from official V15 | `I deviant-X.Y.fwsc`, then `info` | `FM-1_3384XXYYZZ` runs (V15 erases Deviant's saved data: see the README) |
| 5 | An interrupted update | `I deviant-X.Y.fwsc`; pull the cable while it writes; plug it in; `info`, then `I deviant-X.Y.fwsc` again | `info` shows `ota-FM-1_900 [update loader (update not finished)]`, the second install finishes the write, and Deviant runs |

Also check by hand that saving makes no click, that presets and patterns survive a power cycle, and the MIDI checks:
notes, program change, CCs, bend, and clock in with Start and Stop. A computer can send these: see the release
notes of v0.5.

When you submit, tell the hub that the USB port is named `DEVIANT FM-1`.

## v0.5 (2026-12-11)

All of the above passed on an FM-1:
- Steps 1–4 went Deviant → Bodhi 0.4 → Deviant → V15 → Deviant.
- Step 5 was cut off at 5 % of the write, and the second install finished it.
- Preset 22 survived the round trip through Bodhi. V15 erased it.

## v0.6 (2026-12-13)

Steps 0–5 passed, with the release's own `.fwsc`:
- Steps 1–4 went Deviant → Bodhi 0.4 → Deviant → V15 → Deviant.
- Step 5 was cut off twice at the write: at 5 % by killing the installer, and at 13 % by pulling the cable. Both
  times the FM-1 waited in update mode, and the second install finished it.
- Preset 22 survived the round trip through Bodhi, and the pulled cable. V15 erased it.

GLOBAL SPEAKER, the new setting, was tried on the FM-1 with a development build of the same code. The checks by hand
(no click when saving, a power cycle, the MIDI list) were not run again for v0.6.
