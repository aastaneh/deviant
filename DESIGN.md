# Deviant — design

Deviant is a playable synth for the M-VAVE FM-1, built around ports of the Mutable Instruments Plaits engines. You
shape a sound, save it as a preset, and play it from the FM-1's keys or from a sequencer over MIDI. FM-PLAITS's
generative melody stays on as one way to fill the step sequencer.

Decided 2026-12-10:

| Question | Decision |
| --- | --- |
| Voices | MONO and LEGATO (last note wins, glide), or POLY: 4 voices, each with its own engine state, filter and both envelopes (v0.5) |
| Shaping | Engine → filter → amp. An ADSR shapes the amp; the Plaits low pass gate stays on as an amp mode |
| The generator | A "generate" fill for the step sequencer (v0.4), not the main way to play |
| Presets | 128 slots, about 32 factory sounds |

## The voice

    engine ──► filter ──► amp ──► effect ──► delay ──► reverb ──► out
    (16 types,   (LP/BP/HP,   (ADSR, or
     H / T / M)   cutoff, res)  the LPG)
       ▲              ▲            ▲
       └── pitch, glide, bend      └── amp envelope, velocity
                      └── mod envelope, key tracking, velocity
    (v0.3: LFO and a mod matrix, 8 slots from v0.4: velocity, pressure, mod wheel, LFO, mod envelope → any of these)

- **Engine:** today's 16 (VA … CHIPTUNE), with HARMONICS, TIMBRE, MORPH. Pitch: coarse (±24 semitones), fine
  (±50 cents), glide, pitch bend (range in GLOBAL).
- **Filter:** a state-variable filter after the engine: type (LP / BP / HP), cutoff, resonance, key tracking, mod
  envelope amount, velocity amount.
- **Amp:** ADSR, with velocity amount. The LPG mode is today's sound: one decay opens the level and the tone together.
  The physical engines (STRING, MODAL, PARTICLES) still ring on their own, as they do now.
- **Voices (v0.5):** four, in the pool (9 KB each, the string's delay line most of it). MONO and LEGATO play voice 0;
  POLY gives each key its own: a free voice, else the one let go longest ago, else the oldest note's. The arp and the
  sequencer take one per note in POLY, so their releases ring under the next. Shared by all: the parameters (and the
  matrix, read once a block), the LFO, the cycling envelope, the effects. The panel's note, envelope and scope follow
  the voice started last; so do the matrix's VELOCITY, KEY, RANDOM and MOD ENV. POLY sums the voices at 0.6 (−4.4 dB)
  so a chord has room before the output stage's soft clip. Silent voices cost nothing.
- **Gates:** notes are held now. The voice gets a gate (note on / note off) in place of FM-PLAITS's triggers, so
  sustain and release work and the keyboard plays legato.
- **Effects:** an insert effect (v0.4: CHORUS, PHASER, FLANGER, DRIVE, CRUSH; two controls and a mix, stereo out),
  then today's delay and reverb, all per preset. With the RAM there is (178 of 336 KB of pool used), the delay can
  grow beyond 0.74 s.

## The panel

The FM-1 has 7 encoders (SELECT, ALGORITHM, PRESET, K1–K4), the MASTER pot, 14 buttons and 27 keys with velocity
and pressure. Each button opens the page its label names; pressing it again steps to that section's next page.
**SEL held** is a shift: it gives K1–K4 a second row.

| Control | Role |
| --- | --- |
| Keys | Notes, with velocity and pressure |
| PRESET | Browse presets: turning loads the next one at once. Unsaved edits are lost on browsing away (a `*` beside the name says there are some) |
| ALGORITHM | Engine |
| SELECT | Tempo (arp, sequencer, synced LFO and delay) |
| MASTER | Volume |
| HOME | The play page |
| EDIT | OSCILLATOR → FILTER |
| ENV | AMP ENV → MOD ENV |
| LFO | LFO (v0.3) |
| FX | REVERB → DELAY |
| GLO | GLOBAL → MIDI |
| ARP | Arpeggiator on / off; held: its page |
| SEQ | SEQUENCER → GENERATE |
| REC / PLAY | Record into the pattern from the keys / play it (or run the arp's clock) |
| SAVE | Save the preset to its slot; held: choose a slot (and a name) |
| OCT− / OCT+ | Keyboard octave |

### Pages (v0.2)

| Page | K1 | K2 | K3 | K4 | SEL + K1 | SEL + K2 | SEL + K3 | SEL + K4 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| HOME | Harmonics | Timbre | Morph | Cutoff | Resonance | Filter env amount | Glide | Reverb mix |
| OSCILLATOR | Coarse | Fine | Glide | Voice mode (mono / legato) | Bend range | — | — | — |
| FILTER | Type | Cutoff | Resonance | Key tracking | Env amount | Velocity amount | — | — |
| AMP ENV | Attack | Decay | Sustain | Release | Mode (ADSR / LPG) | Velocity amount | — | — |
| MOD ENV | Attack | Decay | Sustain | Release | — | — | — | — |
| REVERB | Mix | Size | Decay (max = freeze) | Tone | — | — | — | — |
| DELAY | Mix | Time (synced divisions or free) | Feedback | Sync on / off | — | — | — | — |
| GLOBAL | MIDI channel (1–16, omni) | Pressure → (off, timbre, morph, cutoff, vibrato) | Velocity curve | Tune (A4 Hz) | Speaker (on, off: USB audio only) | — | — | — |
| MIDI | MIDI out on / off | Clock (auto / internal) | Program change in on / off | Local on / off | — | — | — | — |

HOME shows the preset's number and name, the engine, the scope and the four values. Every page keeps the header
(preset, engine, BPM, held notes) and the knob row from today's screens.

## Patterns (v0.4)

Decided 2026-12-10, building it:

- **PLAY plays the sequencer** unless the arp is on: no sequencer mode to choose. An empty pattern runs the clock
  alone, as PLAY did before. The arp and the sequencer take turns (ARP on stops the pattern, REC turns ARP off).
- **16 patterns** of up to 64 steps, not tied to presets (a preset is 96 bytes; 128 patterns would not fit the
  store). A step is a note, a velocity and a tie (legato into the next, with the preset's glide); a pattern has its
  length, rate (1/4 … 1/32, triplets), swing (50–75 %) and gate. One store object, `OBJ_PLAY` at 0xD4000
  (2.2 KB), with the ARP and GENERATE values. Saved by itself 2.5 s after a change, but only once nothing plays: an
  erase silences the sound for 8–17 ms.
- **The first start generates all 16**, each its own root, scale and density, so PLAY makes music at once (as
  FM-PLAITS did).
- **The keys transpose a pattern playing** (latched, from C4), as on the MicroFreak; with an empty pattern they play.
- **REC:** stopped, step recording (a key writes and moves on, a key held into the next ties, a SEL tap writes a
  rest, SELECT moves the cursor); playing, live recording quantized to the nearest step, a held note tied over the
  steps it covers.
- **GENERATE is FM-PLAITS's generator**, taken to 64 steps, with its rolled-once dice. "Roll the dice" became a
  SEED knob: turning back gives a pattern back. Any GENERATE knob rewrites the pattern; DENSITY 0 empties it.
- **ARP:** UP, DOWN, UP/DN, RANDOM, ORDER over 1–4 octaves; rate, gate, swing; HOLD latches a chord until the next.
  Stopped, it starts at the first note; running, on the transport's next pair of steps.
- **Timing:** the transport counts MIDI clocks (24 a quarter) in the audio, once a block (128 frames, 2.9 ms): steps
  land within a block. A sender's clock is followed clock by clock (never more than one clock ahead or behind), its
  Start from the top at its next clock.
- **Patterns colour:** magenta, the fifth section colour.
- **An effect slot** (decided 2026-12-10, before the first flash): one insert between the amp and the delay, at full
  rate, mono in and stereo out (the delay and reverb take stereo in since). FX opens EFFECT, REVERB, DELAY. Cost in
  fm1-emu: chorus about 2 %, phaser about 1 %, drive and crush under 1 %; RAM 4 KB of pool for the chorus/flanger
  line. 4 preset bytes (69 of 80); A, B and MIX are assignable in the matrix and on CCs 94, 95 and 93.

## The look

Black screen. Each section has its own accent, so the colour says where you are; a darker shade of it marks the
second row (SEL) and secondary marks:

| Section | Pages | Accent |
| --- | --- | --- |
| Sound | HOME, OSCILLATOR | acid lime `#C8F03C` |
| Shape | FILTER, AMP ENV, MOD ENV | amber `#FFA62B` |
| Modulation | LFO, MATRIX, CYC ENV | cyan `#34D2F0` |
| Effects | REVERB, DELAY | violet `#B98CFF` |
| Settings | GLOBAL, MIDI, SAVE | ink |

Shared: ink `#EDEAE0` (names, labels), greys, and an alert pink `#FF3D7F` (negative matrix amounts, unsaved edits,
the clock running, the CPU high). Type: Rajdhani (SIL OFL, `app/fonts`, fm1-base's "rajdhani" font set, chosen in
`build.sh`); knob labels and hints in its small size. Inspired by the MicroFreak's character, not copied from
Arturia's colours, type or graphics.

The boot screen (`app/splash.c`) is the palette at full neon: DEVIANT in pixel letters with cyan and pink fringes and
two glitch slices, a faint ASCII data rain behind, a striped sun into a violet perspective grid, scanlines. It animates:
for about 1.25 s after the start the header types itself out and the logo glitches (fringes jittering, slices
torn sideways, blocks of corrupted colour, a channel dropping out), dying down to the clean logo with one last
twitch; it holds to 1.6 s, or until a button, a key or a knob. MIDI is handled meanwhile.

## MIDI

- **In:** notes on the GLOBAL channel (or omni) with velocity; pitch bend; mod wheel (CC 1, a mod source from v0.3);
  channel and polyphonic aftertouch (as the pressure destination); sustain (CC 64); program change → preset;
  clock, Start, Stop, Continue (the arp, the sequencer, synced LFO and delay).
- **Out:** the keys (notes, velocity, pressure as poly aftertouch), and from v0.4 the arp and the sequencer, with
  clock while Deviant runs its own.
- **CC map (draft):** every preset parameter has a CC, so a DAW can automate it and capture a sound:

  | CC | Parameter | CC | Parameter |
  | --- | --- | --- | --- |
  | 5 | Glide | 72 | Amp release |
  | 16 | Harmonics | 73 | Amp attack |
  | 17 | Timbre | 74 | Cutoff |
  | 18 | Morph | 75 | Amp decay |
  | 19 | Engine (0–15 across 0–127) | 76 | Amp sustain |
  | 20 | Coarse | 77 | Filter env amount |
  | 21 | Fine | 78 | Key tracking |
  | 71 | Resonance | 91 / 92 | Reverb mix / delay mix |

## Presets

- A preset is one record of 96 bytes: a name (12 characters), a count, a layout byte, and up to 80 values, one byte
  each (value minus its lowest), in the order of `app/params.c`. The count says how many values a build saved: a later build
  reads an older preset and gives the values it added their defaults. So parameters are only ever added, at the end.
  v0.4 uses 69 of the 80, leaving 11 for what comes later. (v0.2's record was 60 bytes and v0.3's 80; each grew before
  any release, and an older record is not read: its layout byte differs.)
- 128 slots in four fm1-base store objects (`OBJ_BANK0..3`: 40, 40, 40 and 8 presets; 40 x 96 bytes is the store's
  most per object), at 0xD8000, 0xDA000, 0xD6000 and 0xD2000. Saving a preset writes its bank whole, torn-write safe
  (A/B sectors).
- **The matrix has 8 slots** (decided 2026-12-10, before the first flash): slots 1–4 where v0.3 put them, 5–8 at the
  end of the table (`MSLOT_P`). Their amounts take CCs 24–27 and 102–105.
- Factory presets live in the code (`params.c`) until a bank is first saved. v0.3 has 21, at least one for each engine;
  the aim is about 32, designed by ear. A blank slot loads INIT.
- The global settings (MIDI channel, pressure destination, tune …) are a separate record, kept apart from the presets.

## Roadmap

1. **v0.2, playable** (built; tested in the simulator and fm1-emu, not yet on an FM-1). Gated mono voice with glide and legato; filter; amp and mod ADSR (LPG mode kept); keys with
   velocity and pressure; MIDI notes, bend, aftertouch, sustain, program change, the CC map; 128 preset slots with
   SAVE and browsing; the HOME, OSCILLATOR, FILTER, AMP ENV, MOD ENV, REVERB, DELAY, GLOBAL and MIDI pages. The
   generator and its pages leave the default build.
2. **v0.3, modulation** (built; tested in the simulator). LFO: SINE, TRI, SAW, SQUARE, S&H, DRIFT; free (0.02–41 Hz)
   or synced (8 bars–1/32); FREE or KEY retrigger. A 4-slot matrix: sources LFO, MOD ENV, VELOCITY, PRESSURE, WHEEL,
   KEY, RANDOM; destinations PITCH, HARMONICS, TIMBRE, MORPH, CUTOFF, RESONANCE, LEVEL, LFO RATE. LFO button: LFO,
   then MATRIX (K1 the slot, K2–K4 source, destination, amount). CCs 22–29.
   After the MicroFreak, more: a cycling envelope (ENV / LOOP / RUN; rise, fall, hold; ENV's third page, a matrix
   source); assignable destinations (23 preset parameters, each across its whole range, read through the matrix's
   offsets once a block); and MATRIX drawn as a grid, sources by destinations with an ASSIGN column.
3. **v0.4, patterns** (built; tested in the simulator and fm1-emu). Arpeggiator; a 64-step sequencer with 16
   patterns, recorded from the keys (step and live), transposed from the keys; GENERATE (FM-PLAITS's generator, with a
   SEED knob) writes an editable pattern; MIDI clock followed clock by clock; the arp and the sequencer out over MIDI.
   See "Patterns (v0.4)" above.
4. **v0.5, polyphony** (decided 2026-12-10, after the first FM-1 showed 35 % SOUND CPU at worst with one voice). Full
   poly, 4 voices for every engine (MODE: MONO, LEGATO, POLY). In fm1-emu, 4 voices held with the chorus, the delay
   and the reverb: VA 29 %, STRING 25 %, CHORDS 36 %, ADDITIVE 35 % (65 % before its partials were made by a
   recurrence), SWARM 50 %, MODAL 56 %. One ADDITIVE voice reads 29 % there; the FM-1 read 35 % at worst.
   On the FM-1, 4 voices of MALLET (MODAL, the LPG, FLANGER) peaked at 83 % (fm1-emu: 63 %; the FM-1 reads about
   1.3x fm1-emu). MODAL then ran its modes a block at a time, skipping those over 19.8 kHz and those rung out: fm1-emu
   44 % at the strike, 31 % held (the FM-1: about 57 %).
5. **Later.** Bluetooth MIDI (fm1-base's own stack), a companion page for
   presets on a computer, the 32 factory sounds refined.

## To find out

- **CPU on an FM-1.** In fm1-emu (240 MHz), v0.2's render with reverb and delay takes 17 % of its time on VA and
  27 % at worst (ADDITIVE; MODAL 24 %, SWARM 22 %). GLOBAL shows the meter (SOUND CPU, from `plat_ticks24`), so the
  real figure comes with the first FM-1. (It came: 35 % at worst with one voice. v0.5 has 4.) Next: the 4-voice
  figures on the FM-1, MODAL's above all.
- **Factory sounds.** They need listening, on the FM-1's speaker and on headphones.
