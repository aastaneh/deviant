# Deviant — manual

A playable synth for the M-VAVE FM-1, mono or with **four voices**. Sixteen synthesis engines after Mutable
Instruments **Plaits** go through a **filter** and an **amp** with an ADSR envelope (or a **low pass gate**). Then
come an **effect** (chorus, phaser, flanger, drive or crush), a ping-pong **delay** and a black hole **reverb**. An
**LFO**, a **cycling envelope** and an eight-slot **mod matrix** move it. Keep a sound in one of **128 presets**.

Play it:
- from the keys, with velocity and pressure;
- through the **arpeggiator**;
- from the 64-step **sequencer**, which records from the keys or **generates** a pattern in a key;
- over **MIDI**.

Black screen, a colour for each section. This manual is for **v0.5**.

The engines are C ports of the published Plaits source code (© Emilie Gillet, MIT): close in spirit to Plaits, not a
bit-exact copy.

![The HOME page](img/screen-home.png)

## Everywhere

| Control | What it does |
|---|---|
| **Keys** | Play. In MONO and LEGATO (OSCILLATOR's MODE) the last key pressed sounds; let it go and the note under it comes back, with no new attack. In POLY each key sounds, up to four at once. Velocity sets the level and can open the filter. Pressure goes where GLOBAL sends it. While a pattern plays, the keys transpose it (below) |
| **OCT− / OCT+** | The keys' octave, −3 to +3 |
| **PRESETS** | Browse the presets: the next one loads at once. Unsaved edits are dropped: a `*` beside the name says there are some |
| **ALGORITHM** | The engine (16) |
| **SELECT** | Tempo, 30–300 BPM: the sequencer, the arp, the synced LFO and delay, and MIDI clock out. While a sender's MIDI clock arrives, Deviant follows it. While step recording: the step |
| **MASTER** | Volume |
| **SEL** (held) | K1–K4's second row on the page (shown in the page's darker colour). While step recording, a tap writes a rest |
| **SAVE** | A tap saves over the preset loaded; SAVE lights while there are unsaved edits. Held: the SAVE page (below) |
| **PLAY** | Plays the pattern from its first step (or, with the arp on, runs the arp in time), with MIDI Start and clock out when MIDI OUT is on; press again to stop. PLAY blinks with the beat |
| **ARP** | A tap turns the arpeggiator on or off (ARP lights while it is on). Held: the ARP page |
| **SEQ** | The SEQUENCER page, then GENERATE |
| **REC** | Record from the keys into the pattern (REC lights): step by step when stopped, live while it plays |

The header shows the preset's number and name, the page, and the tempo (pink while it plays, EXT while a
sender's clock sets it). Turning a knob shows its new value in the footer. The keys light while held.

## The pages

Each button opens its section's first page; press it again for the second.

| Button | Pages |
|---|---|
| **HOME** | HOME |
| **EDIT** | OSCILLATOR, then FILTER |
| **ENV** | AMP ENV, MOD ENV, then CYC ENV |
| **FX** | EFFECT, REVERB, then DELAY |
| **GLO** | GLOBAL, then MIDI |
| **LFO** | LFO, then MATRIX |
| **ARP** (held) | ARP |
| **SEQ** | SEQUENCER, then GENERATE |

### HOME

The engine, a scope of the sound, the amp envelope's level and the note playing (in POLY, the newest note's).

| | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| | Harmonics | Timbre | Morph | Cutoff |
| SEL + | Resonance | Filter env amount | Glide | Reverb mix |

HARMONICS, TIMBRE and MORPH are the engine's three controls, as on Plaits: what each does depends on the engine.

**Engines:** 1 VA · 2 WAVESHAPE · 3 FM · 4 GRAIN · 5 ADDITIVE · 6 WAVETABLE · 7 CHORDS · 8 VOWEL · 9 SWARM ·
10 NOISE · 11 PARTICLES · 12 STRING · 13 MODAL · 14 PHASE DIST · 15 TERRAIN · 16 CHIPTUNE (14–16 after the Plaits 1.2
engines). The Plaits drum engines are left out.

### OSCILLATOR

| | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| | Coarse (±24 semitones) | Fine (±50 cents) | Glide (OFF, 2 ms – 4 s) | Mode |
| SEL + | Pitch bend range (1–24 semitones) | | | |

Glide slides from the note sounding to the next. Mode **MONO**: every note attacks. **LEGATO**: only a note that
starts a phrase attacks; one played over a held note slides to it. **POLY**: four voices, a note each, every one with
its own filter and envelopes. A fifth note takes the voice of the oldest; letting a key go releases its own note
(with glide, each voice slides from the note it played last). The arp and the sequencer play one note at a time in
POLY too, but each note's release rings on under the next. The modulation is shared: the LFO, the cycling envelope
and the matrix move every voice together, and VELOCITY, KEY and RANDOM are the newest note's.

The factory presets made for chords are POLY: SOFT SAW, FM BELL, GRAIN CHOIR, ORGAN, WAVE SWEEP, SWARM PAD, PLUCKED,
MALLET, PHASE KEYS and PRESSURE PAD.

### FILTER

A state-variable filter after the engine. The picture is a sketch of its response.

| | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| | Type: LP, BP, HP | Cutoff (20 Hz – 20 kHz) | Resonance | Key tracking (100 %: the cutoff follows the keys from C4) |
| SEL + | Mod envelope amount (− closes, + opens, up to 8 octaves) | Velocity amount (up to 4 octaves) | | |

### AMP ENV and MOD ENV

ATTACK, DECAY, SUSTAIN, RELEASE: times from 1 ms to 16 s, sustain as a level. The AMP ENV shapes the level; the MOD
ENV sweeps the filter's cutoff (FILTER, SEL + K1).

On AMP ENV, with SEL held: K1 **AMP**, ADSR or LPG; K2 velocity amount (0: every note at full level).

**LPG** is a low pass gate: the envelope opens and closes the tone with the level, a pluck or a bongo when
SUSTAIN is 0. In LPG mode STRING, MODAL and PARTICLES ring on their own, as physical models do.

### CYC ENV

A cycling envelope, after the MicroFreak's: it rises to the top, holds there, and falls back.

| | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| | Mode | Rise | Fall | Hold (OFF: straight from rise to fall) |

- **ENV** runs once at each new attack.
- **LOOP** starts at each new attack, then repeats on its own.
- **RUN** repeats on its own and ignores notes.

The page draws its shape and shows where it is. Like the LFO, it does nothing until a MATRIX slot uses it (source
CYC ENV).

### EFFECT

![The EFFECT page](img/screen-effect.png)

One effect between the voice and the delay, kept with the preset. K1 picks it; K2 and K3 are its two controls (their
names change with it); K4 is the mix.

| TYPE | K2 | K3 | |
|---|---|---|---|
| OFF | | | The voice straight to the delay |
| CHORUS | Rate, 0.05–6.4 Hz | Depth | Two voices sweeping a quarter cycle apart, left and right: wide |
| PHASER | Rate | Feedback | Four all-pass stages a side, swept from 200 Hz to 3.2 kHz |
| FLANGER | Rate | Feedback | A short echo (0.2–5 ms) swept, fed back |
| DRIVE | Drive, 0–30 dB | Tone, 800 Hz–12.8 kHz | A soft clip, then a low pass; its level kept about the same as you drive it |
| CRUSH | Bits, 16 to 2 | Rate, 44.1 kHz down to 1.4 kHz | Fewer bits, and the sample rate held down |

Up to half way, MIX adds the effect to the voice; past it, the effect takes over (DRIVE and CRUSH: all effect at the
top). FOLD LEAD, WAVE SWEEP, SWARM PAD and CHIP ARP show them off.

### REVERB

MIX, SIZE, DECAY and TONE. DECAY at its top reads FRZ: the reverb freezes and holds what is in it.

### DELAY

MIX, TIME, FEEDBACK and SYNC. With SYNC on, TIME is a division of the tempo (1/32 to 1/2, dotted and triplet ones
too); with it off, 20 ms to 1.47 s.

### LFO

| | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| | Shape: SINE, TRI, SAW, SQUARE, S&H, DRIFT | Rate | Sync | Retrigger: FREE or KEY |

With SYNC off the rate is free, 0.02 to 41 Hz; with it on, one cycle lasts a division of the tempo, from 8 bars to
1/32 (triplets too). **S&H** holds a new random value each cycle; **DRIFT** glides between them. **KEY** starts the
cycle again at each new attack; **FREE** lets it run. The page draws the shape and where the LFO is in it.

The LFO does nothing on its own: route it in the MATRIX.

### MATRIX

Eight slots, each a **source**, a **destination** and an **amount** (−63 to +63). K1 picks the slot; K2, K3 and K4 set
its source, destination and amount. Small amounts are fine (vibrato), the ends are full scale.

The page is a grid: the sources down the side, the destinations across, and each slot a square in its cell, as big as
its amount (cyan up, pink down). The numbered squares under the grid show which slots are in use; the slot being
set is lit, outlined in the grid and spelled out below. The last
column, **ASN**, holds every assignable destination (below).

| Sources | |
|---|---|
| LFO | −1 to +1 |
| MOD ENV | The MOD ENV page's envelope, 0 to 1 |
| CYC ENV | The cycling envelope, 0 to 1 |
| VELOCITY | The note's, after GLOBAL's curve |
| PRESSURE | The keys' or MIDI's |
| WHEEL | The mod wheel (CC 1) |
| KEY | The note, from C4: −1 three octaves down, +1 three up |
| RANDOM | A new value at each attack |

| Destinations | At full amount |
|---|---|
| PITCH | ±24 semitones |
| HARMONIC, TIMBRE, MORPH | The whole range |
| CUTOFF | ±8 octaves |
| RESO | The whole range |
| LEVEL | Down to silence (a tremolo with the LFO) |
| LFO RATE | ±4 octaves |
| **Assignable:** GLIDE, FINE, KEY TRK, ENV AMT, VEL>CUT, AMP ATK/DEC/SUS/REL, MOD ATK/DEC/SUS/REL, CYC RISE/FALL/HOLD, REV MIX/SIZE/DEC/TONE, DLY MIX/TIME/FB, FX A, FX B, FX MIX | The parameter's whole range, from where it is set |

Turning DEST past LFO RATE goes on through the assignable destinations. A page still shows a parameter's own value;
the matrix moves the sound from there.

The mod wheel gives a little vibrato by itself, unless a slot takes WHEEL as its source.

### ARP

The arpeggiator plays the notes held, from the keys or over MIDI, one at a time. Turn it on with a tap on ARP; hold
ARP for this page. The page shows the order it plays them in, the note playing lit.

| | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| | Mode: UP, DOWN, UP/DN, RANDOM, ORDER (as played) | Octaves: 1–4 | Rate: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 | Gate: 5–100 % of a step |
| SEL + | HOLD: on, the notes stay when you let go, until the next chord | Swing: 50–75 % | | |

Stopped, the arp starts with the first note. While PLAY runs (or a sender's clock), it keeps to the beat.

### SEQUENCER

![The SEQUENCER page](img/screen-seq.png)

A pattern of up to 64 steps, 16 to a row; each note is a bar as high as its pitch, a tied note reaching into the next
step, an accented one brighter. PLAY plays it from the top, the step playing lit. There are 16 patterns; the first
start fills them with generated ones, so PLAY makes music at once.

| | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| | Length: 1–64 steps | Rate: 1/4 … 1/32 (as the arp's) | Swing: 50–75 % | Gate: 5–100 % of a step |
| SEL + | Pattern: 1–16 | Transpose: ±24 semitones | | |

**Transposing.** While a pattern plays, a key transposes it rather than playing: C4 (the eighth key, octave 0) is no
change, each key up or down a semitone from it. It stays transposed when you let go.

**Recording.** Press REC (the SEQUENCER page opens):

- **Stopped:** step recording, from step 1. Each key writes its note (and velocity) at the outlined step and moves on.
  Hold a key while you press the next and the first ties into it (legato, with the preset's glide). A tap on SEL
  writes a rest. Turn SELECT to move to a step.
- **Playing:** live recording. A key writes its note at the nearest step as the pattern goes round; holding it fills
  the steps it is held over, tied. The note is heard as you play it.

Press REC again to stop recording. Patterns are kept by themselves a couple of seconds after a change, once nothing
plays.

### GENERATE

![The GENERATE page](img/screen-gen.png)

Writes the pattern for you, in a key. Turning any knob here rewrites the pattern playing (its length, rate, swing and
gate stay). Each step's dice are rolled once from the SEED, so turning the others changes the melody gradually rather
than starting again, and turning SEED back brings an earlier pattern back.

| | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| | Root: C–B | Scale: MINOR, PHRYGIAN, DORIAN, MAJOR, PENTA MIN, PENTA MAJ, WHOLE, CHROMATIC | Density: how many steps play (0: none, an empty pattern) | Seed: 1–999 |
| SEL + | Spread: how far the notes leap | Slide: how many tie into the next | Accent: how many play louder | Octave: 1–5 |

GENERATE comes from FM-PLAITS's generative sequencer. Generate, then record over the steps you want to change.

### GLOBAL and MIDI

The FM-1's settings, not the preset's. They are kept when you leave these pages.

| GLOBAL | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| | MIDI channel (OMNI, 1–16), in and out | Pressure to: OFF, TIMBRE, MORPH, CUTOFF, VIBRATO | Velocity curve: SOFT, LINEAR, HARD | Tune: A4 = 430–450 Hz |
| SEL + | SPEAKER: ON or OFF | | | |

**SPEAKER OFF** is for recording over USB: the FM-1 itself goes silent, and the computer still gets the sound. It
silences the headphones too, and anything the computer plays through the FM-1. MASTER still sets the level the computer
records, so leave it up. While it is off, the header shows **SPK OFF**. It is kept when you switch the FM-1 off.

| MIDI | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| | MIDI OUT: the keys, pressure, clock and Start / Stop | CLOCK: AUTO (follow a sender's) or INT (ignore it) | PROG CHG: program changes in load presets | LOCAL: OFF, the keys only send MIDI |

These pages also show **SOUND CPU**: how much of its time the sound takes, now and at its peak (red from 80 %). Four
voices held cost the most: MODAL (MALLET), with the low pass gate and the FLANGER, peaks in the high 60s % on an
FM-1. SWARM and ADDITIVE come next, and the other engines take far less.

## Presets

There are 128 slots. Slots 1–21 hold factory sounds, at least one for each engine; 18–21 show off the LFO, the
cycling envelope and the matrix. The rest start as INIT, a plain
sound with the filter open.

- **Browse:** turn PRESETS. A MIDI program change does the same.
- **Save over:** tap SAVE.
- **Save as:** hold SAVE until the SAVE page opens. Turn PRESETS for the slot (the name of what is there is shown),
  K1 to move along the name, K2 to change a letter. Press SAVE to save, or HOME to leave without saving.
- **Rename:** Save as, onto the preset's own slot (leave PRESETS where it is), with the new name. A name has up to 12
  characters: capitals, digits, spaces and punctuation such as `- & . / :`.

Saving writes the whole bank the slot is in: that bank keeps the factory sounds as they were then, so a later
update's new versions of them reach only the banks you have not saved to.

The preset loaded, the octave and the tempo are kept when you save, and the GLOBAL settings when you leave their
pages, so Deviant starts where you left it.

## MIDI

Over USB, on the GLOBAL channel (OMNI: any).

**In:**
- notes, with velocity;
- pitch bend (the preset's range);
- mod wheel (CC 1: vibrato, or a matrix source);
- channel and poly pressure (to GLOBAL's destination);
- sustain (CC 64);
- all notes off (CC 120, 123);
- program change (presets 1–128);
- clock, Start, Stop and Continue.

**Out:** the keys' notes, velocity and pressure (as poly pressure); the arp's and the sequencer's notes, in place
of the keys'; and clock with Start / Stop while PLAY runs it.

**Clock in.** With CLOCK AUTO, a sender's Start plays the pattern from the top at its next clock, and Deviant follows
it clock by clock; Stop stops it, Continue goes on from where it was.

**CCs in.** Each sets the preset's value, so a DAW can play the sound and record its changes:

| CC | Parameter | CC | Parameter |
|---|---|---|---|
| 5 | Glide | 72 | Amp release |
| 16 | Harmonics | 73 | Amp attack |
| 17 | Timbre | 74 | Cutoff |
| 18 | Morph | 75 | Amp decay |
| 19 | Engine | 76 | Amp sustain |
| 20 | Coarse | 77 | Filter env amount |
| 21 | Fine | 78 | Key tracking |
| 71 | Resonance | 91 / 92 | Reverb mix / delay mix |
| 93 | Effect mix | 94 / 95 | Effect controls A / B |
| 22 | LFO rate | 23 | LFO shape |
| 24–27 | Matrix amounts, slots 1–4 | 28 / 29 | Cycling envelope rise / fall |
| 102–105 | Matrix amounts, slots 5–8 | | |

## Saved data and other firmwares

Deviant keeps:
- **Settings:** in Felucca's settings sectors (0xFC000).
- **Presets:** in four banks (40, 40, 40 and 8 slots) at 0xD8000, 0xDA000, 0xD6000 and 0xD2000.
- **Patterns:** with the ARP and GENERATE settings, at 0xD4000.

Each takes two 4 KiB sectors, written whole and safely. Deviant reads only its own data. What another firmware left
there is ignored, and Deviant starts from its factory presets.

When you switch firmware (tested on an FM-1 for v0.5):

- **Updating Deviant** keeps your presets, patterns and settings.
- **Another fm1-base firmware** (tested with Bodhi) leaves them alone: they are all there when Deviant is installed
  again. Deviant's settings take the place where such a firmware keeps its own, so it starts with its defaults when
  it comes back. The panel's calibration is shared, and kept.
- **M-VAVE's official firmware** (V15) erases them.

Back up what you want to keep before you switch.

## Going back

Install another firmware the way you installed Deviant: from the FM-1 Firmware Hub (its "Back to official V15"
button puts M-VAVE's V15 back), with `fm1_install.py`, or with another firmware's installer. Deviant starts the
next firmware's update loader when asked.

- **An install cut off:** the FM-1 waits in update mode. Plug it in again and install the same package: the write
  is finished.
- **If the FM-1 does not start at all:** hold OCT− while you switch it on. It then waits for an update over USB.
