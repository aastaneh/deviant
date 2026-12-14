#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""GLOBAL SPEAKER in the host simulator: OFF, the FM-1's own output is silent (the app's sound and what the computer
plays through it) while the USB recording is sample for sample what it is with SPEAKER ON. Also: it is kept over a
power cycle, and v0.5's shorter settings record still loads, with SPEAKER ON.

  tests/speaker_test.py HOST_EXE OUTDIR"""
import math
import struct
import subprocess
import sys
import wave
from pathlib import Path


def run(exe, out, script):
    sc = out / "speaker.txt"
    sc.write_text(script)
    r = subprocess.run([exe, str(sc), str(out)], capture_output=True, text=True)
    if r.returncode or "FAIL" in r.stdout:
        sys.exit(f"FAIL the simulator ({r.returncode}):\n{r.stdout}{r.stderr}")


def samples(path):
    with wave.open(str(path)) as w:
        assert w.getsampwidth() == 2, path
        b = w.readframes(w.getnframes())
    return struct.unpack(f"<{len(b) // 2}h", b)


def main():
    exe, out = sys.argv[1], Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    with wave.open(str(out / "in.wav"), "wb") as w:      # what the computer plays through the FM-1
        w.setnchannels(2), w.setsampwidth(2), w.setframerate(44100)
        w.writeframes(b"".join(struct.pack("<hh", v, v) for v in
                               (round(8000 * math.sin(i / 10)) for i in range(44100))))
    got = {}
    for spk in (1, 0):      # the same script, SPEAKER turned down, or up (it is ON already)
        run(exe, out, f"""wait 900
tap GLO
press SEL
wait 50
turn K1 {1 if spk else -1}
wait 50
release SEL
expect speaker {spk}
tap HOME
wait 200
wav out{spk}.wav
usb_rec rec{spk}.wav
midi USB 90 3C 64
wait 300
usb_play in.wav
wait 500
midi USB 80 3C 00
wait 100
usb_recstop
wavstop
""")
        got[spk] = samples(out / f"out{spk}.wav"), samples(out / f"rec{spk}.wav")
    assert max(map(abs, got[1][0])) > 1000, "FAIL ON: the output sounds"
    assert max(map(abs, got[1][1])) > 1000, "FAIL ON: the recording sounds"
    assert not any(got[0][0]), "FAIL OFF: the output is silent"
    assert got[0][1] == got[1][1], "FAIL OFF: the recording is the same as ON"
    run(exe, out, """wait 900
tap GLO
turn K1 3
press SEL
wait 50
turn K1 -1
release SEL
tap HOME
wait 100
reboot
wait 900
expect speaker 0
expect ch 3
shot speaker-off.png
tap GLO
wait 100
shot speaker-off-global.png
expect save_v05 0
reboot
wait 900
expect speaker 1
expect ch 3
""")
    print("  ok speaker: OFF silences the output, not the recording; kept; v0.5's settings load")


if __name__ == "__main__":
    main()
