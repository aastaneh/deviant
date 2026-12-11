/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant's effects (fpl_fx.c): an insert effect (Deviant's: chorus, phaser, flanger, drive or crush), then a
 * ping-pong delay and a "black hole" reverb (after FM-PLAITS by @narti_live).
 * The main loop writes `fpl_fx`; the audio side only reads it. */
#ifndef FPL_AUDIO_H
#define FPL_AUDIO_H
#include <stdint.h>

struct fpl_fx_shared {
    volatile float rev_mix, rev_size, rev_decay, rev_tone;   /* 0..1, decay 1 = FREEZE */
    volatile float del_mix, del_feedback;                     /* 0..1, feedback up to 0.95 */
    volatile float del_seconds;                               /* the delay's time (the app works out synced times) */
    volatile int ins_type;                                    /* FPL_INS_* */
    volatile float ins_a, ins_b, ins_mix;                     /* 0..1: its two controls (by type), wet */
};
enum { FPL_INS_OFF, FPL_INS_CHORUS, FPL_INS_PHASER, FPL_INS_FLANGER, FPL_INS_DRIVE, FPL_INS_CRUSH, FPL_INS_TYPES };
extern struct fpl_fx_shared fpl_fx;

/* Audio context. */
void fpl_insert_run(const float *mono, float *left, float *right);   /* one block: the insert, mono in, stereo out */
void fpl_fx_run(const float *in_l, const float *in_r, float *left, float *right);   /* one block: delay, reverb */
#define FPL_DELAY_MAX_S 1.48f                                     /* the longest delay the line holds */
#endif
