# Deviant — manual

A one-voice generative synth for the M-VAVE FM-1: Mutable Instruments **Plaits**
synthesis engines, a **low pass gate**, and a **generative melody sequencer**
modelled on the Sting Max for Live device. No drums. Black screen, white /
yellow / orange / red.

Deviant continues [FM-PLAITS](https://github.com/Narti-Live/fm1-fm-plaits) by
@narti_live. The Plaits engines are C ports of the published Plaits source
code (© Emilie Gillet, MIT license — see `app/fpl_voice.c`). They re-implement
the algorithms for the FM-1's JieLi chip: close in spirit to Plaits, not a
bit-exact copy.

## Knobs (same on every page)

| Knob | What it does |
|---|---|
| **PRESETS** | Sound engine (16) |
| **ALGORITHM** | Low pass gate: centre = pluck, clockwise = longer decay, counter-clockwise = slow attack (swell) |
| **SELECT** | Tempo |
| **MASTER** | Volume |

## Pages (SEQ button = next page, HOME = back to SOUND)

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **SOUND** | Harmonics | Timbre | Morph | Freq (−2 … +2 octaves) |
| **SEQ** | Root | Scale | Density | Length (1–16 steps) |
| **GROOVE** | Speed (/16 /8 /4 /2 X1) | Triplet on/off | Chance (% of notes that play) | Slide % |
| **REVERB** | Mix | Size | Decay (100 = FREEZE) | Tone |
| **DELAY** | Mix | Time (1/16, 1/8T, 1/8, 3/16, 1/4, 1/2 — follows BPM) | Feedback | — |
| **MENU** | MIDI out on/off | LFO speed | LFO depth | — |

The SOUND page shows the engine, a live oscilloscope and the LPG shape.
The boot screen shows the Deviant version.

The generator is clocked by the FM-1's own sequencer (a silent clock note on
every 1/16 of track 1), so it follows PLAY/STOP, tempo, swing and external
MIDI clock; slower speeds and triplets are placed between those ticks.
The random LFO's slowest setting drifts over about 1½ minutes.

The reverb ("black hole" style: 8 modulated delay lines, dark damping,
FREEZE) and the ping-pong delay run at half rate on 16-bit memory to fit the
FM-1 (≈100 KB of RAM); on the FM-1 the longest delay is about 0.74 s.

## Engines

1 VA · 2 WAVESHAPE · 3 FM · 4 GRAIN · 5 ADDITIVE · 6 WAVETABLE · 7 CHORDS ·
8 VOWEL · 9 SWARM · 10 NOISE · 11 PARTICLES · 12 STRING · 13 MODAL ·
14 PHASE DIST · 15 TERRAIN · 16 CHIPTUNE (14–16 after the Plaits 1.2 engines).
The Plaits drum engines are left out.

Scales: MINOR, PHRYG, DORIAN, MAJOR, PENTA− (minor pentatonic),
PENTA+ (major pentatonic), WHOLE, CHROM.

## MIDI out

MENU page, K1 right = ON. The melody goes out on **channel 1** with accents
as velocity, plus MIDI clock, over USB, Bluetooth MIDI and (where fitted)
DIN/TRS. Switching it stops playback (stock FM-1 behaviour) — press PLAY again.
External MIDI clock in still works with the default sync settings.

## What is left out

JieLi now only offers a newer compiler than the one M-VAVE used, and with it
the original firmware alone almost fills the FM-1. Deviant therefore drops the
original editor pages (DX7 FM editor, step/arp editors, preset browser, sound
source and action menus) and the 128 DX7 factory voices. Deviant, the mixer
(hold GLO), project saving (SAVE), MIDI and Bluetooth are all there.

## Going back

Back up projects, voices and samples in the M-VAVE workbench
(<https://open.m-vave.com/fm1-workbench>) before installing. The workbench,
or any FM-1 firmware installer, can put the original V15 firmware back.
