# Deviant — manual

A one-voice generative synth for the M-VAVE FM-1: sixteen synthesis engines after Mutable Instruments **Plaits**,
a **low pass gate**, and a **generative melody sequencer** modelled on the Sting Max for Live device, with a black
hole **reverb**, a ping-pong **delay** and a **random LFO**. No drums. Black screen, white / yellow / orange / red.

Deviant continues [FM-PLAITS](https://github.com/Narti-Live/fm1-fm-plaits) by @narti_live. The engines are C ports
of the published Plaits source code (© Emilie Gillet, MIT): close in spirit to Plaits, not a bit-exact copy.

![The SOUND page](img/screen-sound.png)

## Everywhere

| Control | What it does |
|---|---|
| **PRESETS** | Sound engine (16) |
| **ALGORITHM** | Low pass gate: centre = pluck, clockwise = longer decay, counter-clockwise = slow attack (swell) |
| **SELECT** | Tempo, 30–300 BPM (follows MIDI clock in instead, while a sender's clock arrives) |
| **MASTER** | Volume |
| **PLAY** | Start / stop |
| **SEQ** | Next page · **HOME** back to SOUND |
| **FX** | A new melody |
| **EDIT** | Mutate the melody a little |
| **REC** | Back to the melody before the last FX / EDIT (press again to swap back) |
| **ENV** | A random sound (harmonics, timbre, morph, gate) |
| **LFO** | Random LFO on / off: harmonics, timbre and morph wander |
| **ARP** | EVOLVE on / off: the melody mutates every 8 loops |
| **OCT− / OCT+** | The melody's octave |
| **Keys** | The key you press becomes the root (not on MENU) |
| **SAVE** | Keep the melody, the sound and every setting across a power cycle. SAVE lights while there is something unsaved |

The white keys light the steps that have notes, and the playhead moves across them.

## Pages

| Page | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| **SOUND** | Harmonics | Timbre | Morph | Freq (−2 … +2 octaves) |
| **SEQ** | Root | Scale | Density | Length (1–16 steps) |
| **GROOVE** | Speed (/16 /8 /4 /2 X1) | Triplet on / off | Chance (% of notes that play) | Slide % |
| **REVERB** | Mix | Size | Decay (100 = FREEZE) | Tone |
| **DELAY** | Mix | Time (1/16, 1/8T, 1/8, 3/16, 1/4, 1/2 — follows the BPM) | Feedback | — |
| **MENU** | MIDI out on / off | LFO speed | LFO depth | — |

SOUND shows the engine, a live oscilloscope and the low pass gate's shape. SEQ and GROOVE show the melody as a
piano roll: yellow notes, red accents, orange slides, the playhead in white.

The random LFO's slowest setting drifts over about 1½ minutes.

## Engines

1 VA · 2 WAVESHAPE · 3 FM · 4 GRAIN · 5 ADDITIVE · 6 WAVETABLE · 7 CHORDS · 8 VOWEL · 9 SWARM · 10 NOISE ·
11 PARTICLES · 12 STRING · 13 MODAL · 14 PHASE DIST · 15 TERRAIN · 16 CHIPTUNE (14–16 after the Plaits 1.2 engines).
The Plaits drum engines are left out.

Scales: MINOR, PHRYG, DORIAN, MAJOR, PENTA− (minor pentatonic), PENTA+ (major pentatonic), WHOLE, CHROM.

## MIDI

- **Clock in** (USB or TRS): while a sender's clock arrives, it runs the sequencer and the header shows its tempo as
  EXT BPM. Start, Stop and Continue start and stop Deviant. Half a second after the clock stops, the internal tempo
  takes over again.
- **Out** (MENU, K1 right = ON): the melody on **channel 1** over USB, accents as velocity, with MIDI clock, Start
  and Stop while Deviant runs on its own clock.

## Saved data and other firmwares

Deviant keeps its settings in two 4 KiB flash sectors, at 0xDC000 and 0xFC000, as other fm1-base firmwares do. It
ignores what another firmware left there and starts from its defaults with a new melody. Pressing SAVE overwrites
those two sectors. Back up anything you want to keep before installing Deviant.

## Going back

Any FM-1 firmware installer can put another firmware back, M-VAVE's original V15 included.
