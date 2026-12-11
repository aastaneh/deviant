/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant voice: synthesis engines ported to C from Mutable Instruments Plaits (Copyright 2016-2021 Emilie Gillet,
 * MIT license; see fpl_voice.c), then a filter and an amp (ADSR, or a low pass gate), then the reverb and delay
 * (fpl_fx.c). FPL_VOICES voices, each with its own gate, envelopes and filter: the app decides which voice plays which
 * note (app.c: one voice in MONO and LEGATO, all of them in POLY).
 * The engines and the low pass gate come from FM-PLAITS by @narti_live; the gate, filter and envelopes are Deviant's. */
#ifndef FPL_VOICE_H
#define FPL_VOICE_H
#include <stdint.h>

enum {
    FPL_VA, FPL_WSHP, FPL_FM, FPL_GRAIN, FPL_ADD, FPL_WTBL, FPL_CHORD, FPL_VOWEL,
    FPL_SWARM, FPL_NOISE, FPL_PRTCL, FPL_STRING, FPL_MODAL, FPL_PD, FPL_TERRAIN, FPL_CHIP,
    FPL_ENGINES
};
enum { FPL_LP, FPL_BP, FPL_HP };          /* filter types */
enum { FPL_AMP_ADSR, FPL_AMP_LPG };       /* amp modes */
#define FPL_VOICES 4

/* Written by the main loop (app.c, from the preset), read once per audio block. Times in seconds, levels 0..1. */
struct fpl_params {
    volatile float harmonics, timbre, morph; /* 0..1 */
    volatile float transpose;                /* semitones: coarse, fine, octave, tuning */
    volatile float vibrato;                  /* semitones of a 5.5 Hz vibrato (pressure, mod wheel) */
    volatile float glide;                    /* seconds to a new note, 0 = none */
    volatile int engine;
    volatile int active;                     /* 0 silences the voice */
    volatile int filter_type;                /* FPL_LP / BP / HP */
    volatile float cutoff;                   /* semitones above 20 Hz (0 .. 120: 20 Hz .. 20 kHz) */
    volatile float resonance;                /* 0..1 */
    volatile float key_track;                /* 0..1: the cutoff follows the note from C4 */
    volatile float fenv_amount;              /* -1..1: the mod envelope's sweep of the cutoff, up to 8 octaves */
    volatile float fvel_amount;              /* 0..1: velocity opens the cutoff, up to 4 octaves */
    volatile float amp_a, amp_d, amp_s, amp_r;
    volatile float mod_a, mod_d, mod_s, mod_r;
    volatile int amp_mode;                   /* FPL_AMP_ADSR / FPL_AMP_LPG */
    volatile float avel_amount;              /* 0..1: how much velocity sets the level */
    volatile float level;                    /* 0..1: the mod matrix's LEVEL, after the amp (1 = as the envelope says) */
    volatile float mix_gain;                 /* 0..1: the voices' sum (POLY: lower, room for a chord) */
};
extern struct fpl_params fpl;

/* Scope: 240 points of the voice, phase-aligned. The audio side fills it when `fpl_scope_ready` is 0; the panel
 * reads it and clears the flag. */
extern volatile float fpl_scope[240];
extern volatile unsigned fpl_scope_ready;
extern volatile float fpl_env_view; /* the amp envelope's level, for the panel */
extern volatile float fpl_modenv_view; /* the mod envelope's, for the mod matrix (0..1) */
extern volatile float fpl_note_view; /* the pitch sounding (MIDI note, with glide and bend), for the panel */

const char *fpl_engine_name(unsigned engine);
void fpl_voice_init(void); /* main loop, before audio needs it */
/* Audio context. gate_on: voice v (0..FPL_VOICES-1) plays a note, velocity 0..1; retrigger 0 slides to it without
 * restarting the envelopes (legato). gate_off: its release. busy: gated, or still sounding. bend: semitones, held, all
 * voices. The panel's views (note, envelopes, scope) follow the voice started last. */
void fpl_gate_on(unsigned v, float note, float velocity, int retrigger);
void fpl_gate_off(unsigned v);
int fpl_voice_busy(unsigned v);
void fpl_bend(float semitones);
void fpl_render_add(int32_t *stereo_q23);
#endif
