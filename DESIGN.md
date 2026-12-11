# Deviant — design

Deviant is a playable synth for the M-VAVE FM-1, built around ports of the Mutable Instruments Plaits engines. You
shape a sound, save it as a preset, and play it from the FM-1's keys or from a sequencer over MIDI. FM-PLAITS's
generative melody stays on as one way to fill the step sequencer.

Decided 2026-12-10:

| Question | Decision |
| --- | --- |
| Voices | Mono (last note wins, legato, glide) first. Paraphonic 2–4 voices later, once the CPU cost is measured on an FM-1 (the second core, fm1-base `cpu2`, is the reserve) |
| Shaping | Engine → filter → amp. An ADSR shapes the amp; the Plaits low pass gate stays on as an amp mode |
| The generator | A "generate" fill for the step sequencer (v0.4), not the main way to play |
| Presets | 128 slots, about 32 factory sounds |

## The voice

    engine ──► filter ──► amp ──► reverb ──► delay ──► out
    (16 types,   (LP/BP/HP,   (ADSR, or
     H / T / M)   cutoff, res)  the LPG)
       ▲              ▲            ▲
       └── pitch, glide, bend      └── amp envelope, velocity
                      └── mod envelope, key tracking, velocity
    (v0.3: LFO and a 4-slot mod matrix: velocity, pressure, mod wheel, LFO, mod envelope → any of these)

- **Engine:** today's 16 (VA … CHIPTUNE), with HARMONICS, TIMBRE, MORPH. Pitch: coarse (±24 semitones), fine
  (±50 cents), glide, pitch bend (range in GLOBAL).
- **Filter:** a state-variable filter after the engine: type (LP / BP / HP), cutoff, resonance, key tracking, mod
  envelope amount, velocity amount.
- **Amp:** ADSR, with velocity amount. The LPG mode is today's sound: one decay opens the level and the tone together.
  The physical engines (STRING, MODAL, PARTICLES) still ring on their own, as they do now.
- **Gates:** notes are held now. The voice gets a gate (note on / note off) in place of FM-PLAITS's triggers, so
  sustain and release work and the keyboard plays legato.
- **Effects:** today's reverb and delay, per preset. With the RAM there is (178 of 336 KB of pool used), the delay can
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
| ARP | Arpeggiator on / off; held: its page (v0.4) |
| SEQ | The step sequencer (v0.4) |
| REC / PLAY | Record into the sequencer from the keys / play it (v0.4) |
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
| GLOBAL | MIDI channel (1–16, omni) | Pressure → (off, timbre, morph, cutoff, vibrato) | Velocity curve | Tune (A4 Hz) | — | — | — | — |
| MIDI | MIDI out on / off | Clock (auto / internal) | Program change in on / off | Local on / off | — | — | — | — |

HOME shows the preset's number and name, the engine, the scope and the four values. Every page keeps the header
(preset, engine, BPM, held notes) and the knob row from today's screens.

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

- A preset is one record of about 64 bytes: a name (12 characters), the engine and its three values, pitch, filter,
  both envelopes, voice mode, velocity amounts, the effects, and from v0.3 the LFO and the mod matrix. Values are
  0–127, so each maps onto a CC without rounding. A version byte lets later builds read older presets.
- 128 slots (about 8 KB) in flash. The store layout (which of fm1-base's objects or its data area holds them) is
  settled while building v0.2.
- About 32 factory presets, designed by ear across the engines. A blank slot loads an INIT sound.
- The global settings (MIDI channel, pressure destination, tune …) are a separate record, kept apart from the presets.

## Roadmap

1. **v0.2, playable.** Gated mono voice with glide and legato; filter; amp and mod ADSR (LPG mode kept); keys with
   velocity and pressure; MIDI notes, bend, aftertouch, sustain, program change, the CC map; 128 preset slots with
   SAVE and browsing; the HOME, OSCILLATOR, FILTER, AMP ENV, MOD ENV, REVERB, DELAY, GLOBAL and MIDI pages. The
   generator and its pages leave the default build.
2. **v0.3, modulation.** LFO (shapes, free or synced), the 4-slot mod matrix, pressure and mod wheel as sources.
3. **v0.4, patterns.** Arpeggiator; a 16–64 step sequencer recorded from the keys (REC / PLAY), with a GENERATE
   action (FM-PLAITS's generator) that writes an editable pattern; MIDI clock sync; the sequencer and arp out over MIDI.
4. **Later.** Paraphony (2–4 voices sharing the filter), Bluetooth MIDI (fm1-base's own stack), a companion page for
   presets on a computer, the 32 factory sounds refined.

## To find out

- **CPU on an FM-1.** In fm1-emu, one voice with reverb and delay spends about a fifth of the CPU in the audio
  interrupt (a rough figure). The filter and envelopes add little. Paraphony needs measuring per engine on hardware.
- **The store.** How fm1-base's store and data area best hold 128 presets: size, wear, atomic writes.
- **Factory sounds.** They need listening, on the FM-1's speaker and on headphones.
