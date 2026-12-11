/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant: the generative melody and the sound's controls (after FM-PLAITS by @narti_live).
 * A Sting-style generator (gen.c) hands its 16 steps to the audio side's step sequencer (dsp/fpl_seq.c), which
 * plays the Plaits-derived voice (dsp/fpl_voice.c) through a low pass gate. No drums. Main loop only. */
#ifndef GEN_H
#define GEN_H
#include <stdint.h>

enum { GEN_STEPS = 16, GEN_SCALES = 8 };
enum { NP_SOUND, NP_SEQ, NP_GROOVE, NP_REVERB, NP_DELAY, NP_MENU, GEN_PAGES };

struct gen_state {
    uint8_t ready, page;
    /* Generator: ranked steps (Sting style), so DENSITY is continuous. */
    uint8_t root, scale, density, length, accent, slide, spread, octave;
    uint8_t rank[GEN_STEPS], note_r[GEN_STEPS], oct_r[GEN_STEPS];
    uint8_t acc_r[GEN_STEPS], sld_r[GEN_STEPS];
    uint8_t on[GEN_STEPS], note[GEN_STEPS], acc[GEN_STEPS], sld[GEN_STEPS];
    /* Sound: Plaits controls 0..100, FREQ in semitones, LPG -50..+50. */
    uint8_t engine, harmonics, timbre, morph;
    int8_t freq, lpg;                   /* freq in octaves -2..+2 */
    uint8_t live[3];                    /* H/T/M after the random LFO */
    uint8_t mod_on, mod_speed, mod_depth, evolve, midi_out;
    uint8_t speed, triplet, chance;                       /* speed 0..4 = /16 /8 /4 /2 X1 */
    uint8_t rev_mix, rev_size, rev_decay, rev_tone, del_mix, del_div, del_fb;
    uint8_t playing, play_step, flash;
    uint32_t flash_until;
};
extern struct gen_state gen;

const char *gen_scale_name(unsigned scale);
const char *gen_note_name(unsigned pitch_class);

void gen_defaults(void);
void gen_start(unsigned fresh);
uint32_t gen_entropy(void);              /* app.c: something that changes (the audio's sample count) */
void gen_poll(uint32_t now);

void gen_generate(void);
void gen_mutate(unsigned amount);
void gen_undo(void);
void gen_random_sound(void);
void gen_mod_toggle(void);
void gen_evolve_toggle(void);

enum { NG_ROOT, NG_SCALE, NG_DENSITY, NG_LENGTH, NG_SLIDE, NG_OCTAVE };
void gen_seq_edit(unsigned parameter, int delta);
enum { NS_HARMONICS, NS_TIMBRE, NS_MORPH, NS_FREQ };
void gen_sound_edit(unsigned parameter, int delta);
void gen_engine_edit(int delta);
void gen_lpg_edit(int delta);
enum { NM_SPEED, NM_DEPTH };
void gen_mod_edit(unsigned parameter, int delta);
void gen_midi_set(unsigned on);
enum { NQ_SPEED, NQ_TRIPLET, NQ_CHANCE, NQ_REV_MIX, NQ_REV_SIZE, NQ_REV_DECAY, NQ_REV_TONE, NQ_DEL_MIX, NQ_DEL_TIME, NQ_DEL_FB };
void gen_groove_edit(unsigned parameter, int delta);
void gen_transpose(unsigned key);
#endif
