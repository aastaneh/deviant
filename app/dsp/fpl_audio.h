/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant's effects (fpl_fx.c, after FM-PLAITS by @narti_live): a ping-pong delay and a "black hole" reverb.
 * The main loop writes `fpl_fx`; the audio side only reads it. */
#ifndef FPL_AUDIO_H
#define FPL_AUDIO_H
#include <stdint.h>

struct fpl_fx_shared {
    volatile float rev_mix, rev_size, rev_decay, rev_tone;   /* 0..1, decay 1 = FREEZE */
    volatile float del_mix, del_feedback;                     /* 0..1, feedback up to 0.95 */
    volatile float del_seconds;                               /* the delay's time (the app works out synced times) */
};
extern struct fpl_fx_shared fpl_fx;

/* Audio context. */
void fpl_fx_run(const float *mono, float *left, float *right);   /* one block */
#define FPL_DELAY_MAX_S 1.48f                                     /* the longest delay the line holds */
#endif
