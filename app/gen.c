/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant — generative melody sequencer and sound control.
 * After FM-PLAITS by @narti_live. Generator inspired by the Sting Max for Live device:
 * every step gets a rank and random thresholds once, so DENSITY, SLIDE and
 * the scale can be turned live without re-rolling the melody.
 * Integer-only, allocation-free, main loop only. Part of app.c's unity build: plat.h is in scope; the app owns the
 * clock, the transport and MIDI (app.c), and tells the generator through gen.playing / fpl_seq.running. */
#include "gen.h"
#include "fpl_voice.h"
#include "fpl_audio.h"
#include <string.h>

struct gen_state gen;
extern volatile unsigned fpl_midi_out;
#define COLD __attribute__((cold))

static const uint8_t scales[GEN_SCALES][13] = {
    {7, 0, 2, 3, 5, 7, 8, 10},  {7, 0, 1, 3, 5, 7, 8, 10}, {7, 0, 2, 3, 5, 7, 9, 10},
    {7, 0, 2, 4, 5, 7, 9, 11},  {5, 0, 3, 5, 7, 10},       {5, 0, 2, 4, 7, 9},
    {6, 0, 2, 4, 6, 8, 10},     {12, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
static const char *const scale_names[GEN_SCALES] = {"MINOR", "PHRYG", "DORIAN", "MAJOR", "PENTA-", "PENTA+", "WHOLE", "CHROM"};
static const char *const note_names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
/* Melodic interval wishes, most consonant first; quantized to the scale. */
static const uint8_t intervals[12] = {7, 12, 3, 5, 10, 4, 15, 19, 2, 9, 14, 24};

static uint32_t seed = 0x706c6169U; /* "plai" */
static struct {
    uint8_t rank[GEN_STEPS], note_r[GEN_STEPS], oct_r[GEN_STEPS], acc_r[GEN_STEPS], sld_r[GEN_STEPS];
    uint8_t valid;
} history;
static struct { int32_t from, to, elapsed, period; } lfo[3];
static uint32_t lfo_ms;
static unsigned bars_mark, was_playing;

static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static unsigned rnd_below(unsigned n) { return n ? (rnd() >> 8) % n : 0; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static void stir(void)
{
    seed ^= plat_ms() * 2654435761U ^ gen_entropy();
    if (!seed) seed = 0x706c6169U;
    (void)rnd();
}
const char *gen_scale_name(unsigned s) { return s < GEN_SCALES ? scale_names[s] : ""; }
const char *gen_note_name(unsigned pc) { return note_names[pc % 12]; }

/* ------------------------------------------------------------ sound */
static void sound_push(void)
{
    const uint8_t *v = gen.mod_on ? gen.live : &gen.harmonics;
    fpl.harmonics = (float)v[0] * 0.01f;
    fpl.timbre = (float)v[1] * 0.01f;
    fpl.morph = (float)v[2] * 0.01f;
    fpl.transpose = (float)(gen.freq * 12); /* FREQ in octaves */
    fpl.lpg = (float)gen.lpg * 0.02f;
    fpl.engine = gen.engine;
}
void gen_sound_edit(unsigned p, int delta)
{
    if (!delta) return;
    if (p == NS_FREQ) gen.freq = (int8_t)clampi((int)gen.freq + delta, -2, 2);
    else if (p <= NS_MORPH) {
        uint8_t *v = &gen.harmonics + p;
        *v = (uint8_t)clampi((int)*v + delta, 0, 100);
        if (!gen.mod_on) gen.live[p] = *v;
    }
    sound_push();
}
void gen_engine_edit(int delta)
{
    gen.engine = (uint8_t)clampi((int)gen.engine + delta, 0, FPL_ENGINES - 1);
    sound_push();
}
void gen_lpg_edit(int delta)
{
    gen.lpg = (int8_t)clampi((int)gen.lpg + delta, -50, 50);
    sound_push();
}
static void flash(void) { gen.flash = 1; gen.flash_until = plat_ms() + 220U; }
void gen_random_sound(void)
{
    stir();
    gen.harmonics = (uint8_t)rnd_below(101);
    gen.timbre = (uint8_t)rnd_below(101);
    gen.morph = (uint8_t)rnd_below(101);
    gen.lpg = (int8_t)((int)rnd_below(81) - 30);
    memcpy(gen.live, &gen.harmonics, 3);
    memset(lfo, 0, sizeof lfo);
    sound_push();
    flash();
}
void gen_mod_toggle(void)
{
    gen.mod_on ^= 1U;
    memset(lfo, 0, sizeof lfo);
    memcpy(gen.live, &gen.harmonics, 3);
    sound_push();
}
void gen_mod_edit(unsigned p, int delta)
{
    if (p == NM_SPEED) gen.mod_speed = (uint8_t)clampi((int)gen.mod_speed + delta, 0, 100);
    else gen.mod_depth = (uint8_t)clampi((int)gen.mod_depth + delta, 0, 100);
}
static void mod_poll(uint32_t now)
{
    uint32_t dt = now - lfo_ms;
    if (dt < 15U) return;
    lfo_ms = now;
    if (dt > 200U) dt = 200U;
    if (!gen.mod_on) return;
    /* Exponential: 100 ms glides at 100 down to 90 s at 0 (10x slower than v1). */
    float octs = (float)(100 - gen.mod_speed) * 0.098137f;
    int whole = (int)octs;
    float frac = octs - (float)whole;
    unsigned base = (unsigned)(100.0f * (float)(1U << whole) * (1.0f + frac * (0.6951786f + frac * (0.2262058f + frac * 0.0782133f))));
    static const uint8_t rate[3] = {16, 23, 13};
    for (unsigned t = 0; t < 3; ++t) {
        if (!lfo[t].period || lfo[t].elapsed >= lfo[t].period) {
            lfo[t].from = lfo[t].period ? lfo[t].to : 0;
            lfo[t].to = (int16_t)((int)rnd_below(2049) - 1024);
            lfo[t].elapsed = 0;
            unsigned p = base * rate[t] / 16U * (80U + rnd_below(41)) / 100U;
            lfo[t].period = (int32_t)(p < 40U ? 40U : p > 200000U ? 200000U : p);
        }
        lfo[t].elapsed = lfo[t].elapsed + (int32_t)dt > lfo[t].period ? lfo[t].period : lfo[t].elapsed + (int32_t)dt;
        int x = (int)((int64_t)lfo[t].elapsed * 1024 / lfo[t].period);
        int s = x * x / 1024 * (3072 - 2 * x) / 1024;
        int cur = lfo[t].from + (lfo[t].to - lfo[t].from) * s / 1024;
        int offset = cur * 50 * (int)gen.mod_depth / (1024 * 100);
        gen.live[t] = (uint8_t)clampi((int)(&gen.harmonics)[t] + offset, 0, 100);
    }
    sound_push();
}

/* ------------------------------------------------------------ generator */
static unsigned quantize(unsigned scale, int semitone)
{
    int octave = semitone / 12, pc = semitone - octave * 12, best = 0, distance = 99;
    const uint8_t *s = scales[scale % GEN_SCALES];
    for (unsigned i = 1; i <= s[0]; ++i) {
        int d = pc - (int)s[i], a = d < 0 ? -d : d;
        if (a < distance || (a == distance && (int)s[i] > best)) { distance = a; best = s[i]; }
        d = pc - (int)s[i] - 12; a = d < 0 ? -d : d;
        if (a < distance) { distance = a; best = s[i] + 12; }
    }
    return (unsigned)(octave * 12 + best);
}
static COLD void render(void)
{
    unsigned length = gen.length ? gen.length : 16, count = (gen.density * length + 8U) / 16U;
    if (count < 1) count = 1;
    if (count > length) count = length;
    memset(gen.on, 0, sizeof gen.on);
    for (unsigned i = 0; i < length; ++i) {
        unsigned better = 0;
        for (unsigned j = 0; j < length; ++j)
            better += gen.rank[j] < gen.rank[i] || (gen.rank[j] == gen.rank[i] && j < i);
        gen.on[i] = better < count;
    }
    for (unsigned i = 0; i < GEN_STEPS; ++i) {
        gen.acc[i] = gen.sld[i] = 0;
        if (i >= length || !gen.on[i]) { gen.note[i] = 0; continue; }
        unsigned r = gen.note_r[i], semis = 0;
        if (r < 30U + gen.spread * 3U / 5U) {
            unsigned usable = 3U + gen.spread * 9U / 100U;
            semis = intervals[(r * 7U) % (usable > 12U ? 12U : usable)];
        }
        if (gen.oct_r[i] < gen.spread / 5U) semis += 12;
        unsigned pitch = 12U * (gen.octave + 1U) + gen.root + quantize(gen.scale, (int)semis);
        gen.note[i] = (uint8_t)clampi((int)pitch, 0, 120);
        gen.acc[i] = gen.acc_r[i] < gen.accent;
    }
    for (unsigned i = 0; i < length; ++i) {
        unsigned next = (i + 1U) % length;
        gen.sld[i] = gen.on[i] && gen.on[next] && length > 1 && gen.sld_r[i] < gen.slide;
    }
    /* Hand the pattern to the tick-locked audio sequencer (fpl_seq.c). */
    for (unsigned i = 0; i < GEN_STEPS; ++i) {
        fpl_seq.note[i] = gen.note[i]; fpl_seq.acc[i] = gen.acc[i];
        fpl_seq.sld[i] = gen.sld[i]; fpl_seq.on[i] = gen.on[i];
    }
    fpl_seq.length = (uint8_t)length;
}
static void fx_push(void)
{
    fpl_seq.speed = gen.speed; fpl_seq.triplet = gen.triplet; fpl_seq.chance = gen.chance;
    static const float quarters[6] = {0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 2.0f};
    fpl_fx.rev_mix = (float)gen.rev_mix * 0.01f;
    fpl_fx.rev_size = (float)gen.rev_size * 0.01f;
    fpl_fx.rev_decay = (float)gen.rev_decay * 0.01f;
    fpl_fx.rev_tone = (float)gen.rev_tone * 0.01f;
    fpl_fx.del_mix = (float)gen.del_mix * 0.01f;
    fpl_fx.del_feedback = (float)gen.del_fb * 0.01f;
    fpl_fx.del_quarters = quarters[gen.del_div % 6U];
}
void gen_groove_edit(unsigned p, int delta)
{
    if (!delta) return;
    switch (p) {
    case NQ_SPEED: gen.speed = (uint8_t)clampi((int)gen.speed + delta, 0, 4); break;
    case NQ_TRIPLET: gen.triplet = delta > 0; break;
    case NQ_CHANCE: gen.chance = (uint8_t)clampi((int)gen.chance + delta, 0, 100); break;
    case NQ_REV_MIX: gen.rev_mix = (uint8_t)clampi((int)gen.rev_mix + delta, 0, 100); break;
    case NQ_REV_SIZE: gen.rev_size = (uint8_t)clampi((int)gen.rev_size + delta, 0, 100); break;
    case NQ_REV_DECAY: gen.rev_decay = (uint8_t)clampi((int)gen.rev_decay + delta, 0, 100); break;
    case NQ_REV_TONE: gen.rev_tone = (uint8_t)clampi((int)gen.rev_tone + delta, 0, 100); break;
    case NQ_DEL_MIX: gen.del_mix = (uint8_t)clampi((int)gen.del_mix + delta, 0, 100); break;
    case NQ_DEL_TIME: gen.del_div = (uint8_t)clampi((int)gen.del_div + delta, 0, 5); break;
    case NQ_DEL_FB: gen.del_fb = (uint8_t)clampi((int)gen.del_fb + delta, 0, 95); break;
    default: return;
    }
    fx_push();
}
static void remember(void)
{
    memcpy(history.rank, gen.rank, GEN_STEPS); memcpy(history.note_r, gen.note_r, GEN_STEPS);
    memcpy(history.oct_r, gen.oct_r, GEN_STEPS); memcpy(history.acc_r, gen.acc_r, GEN_STEPS);
    memcpy(history.sld_r, gen.sld_r, GEN_STEPS);
    history.valid = 1;
}
static void seeds(void)
{
    for (unsigned i = 0; i < GEN_STEPS; ++i) {
        unsigned pos = i & 3U, bias = pos == 0 ? 20 : pos == 2 ? 30 : 50;
        unsigned r = bias + rnd_below(150);
        gen.rank[i] = (uint8_t)(r > 255 ? 255 : r);
        gen.note_r[i] = (uint8_t)rnd_below(100);
        gen.oct_r[i] = (uint8_t)rnd_below(100);
        gen.acc_r[i] = (uint8_t)rnd_below(100);
        gen.sld_r[i] = (uint8_t)rnd_below(100);
    }
    if (rnd_below(100) < 75) { gen.rank[0] = 0; gen.note_r[0] = 99; } /* anchor on the root */
}
COLD void gen_generate(void) { stir(); remember(); seeds(); render(); flash(); }
COLD void gen_mutate(unsigned amount)
{
    stir();
    remember();
    for (unsigned n = 0; n < amount; ++n) {
        unsigned i = rnd_below(GEN_STEPS);
        switch (rnd_below(4)) {
        case 0: gen.rank[i] = (uint8_t)rnd_below(200); break;
        case 1: gen.note_r[i] = (uint8_t)rnd_below(100); break;
        case 2: gen.oct_r[i] = (uint8_t)rnd_below(100); break;
        default: gen.sld_r[i] = (uint8_t)rnd_below(100); break;
        }
    }
    render();
    flash();
}
COLD void gen_undo(void)
{
    if (!history.valid) return;
    uint8_t t[GEN_STEPS];
#define SWAP(f) memcpy(t, gen.f, GEN_STEPS); memcpy(gen.f, history.f, GEN_STEPS); memcpy(history.f, t, GEN_STEPS)
    SWAP(rank); SWAP(note_r); SWAP(oct_r); SWAP(acc_r); SWAP(sld_r);
#undef SWAP
    render();
    flash();
}
void gen_seq_edit(unsigned p, int delta)
{
    if (!delta) return;
    switch (p) {
    case NG_ROOT: gen.root = (uint8_t)(((int)gen.root + delta % 12 + 12) % 12); break;
    case NG_SCALE: gen.scale = (uint8_t)clampi((int)gen.scale + delta, 0, GEN_SCALES - 1); break;
    case NG_DENSITY: gen.density = (uint8_t)clampi((int)gen.density + delta, 1, 16); break;
    case NG_LENGTH: gen.length = (uint8_t)clampi((int)gen.length + delta, 1, 16); break;
    case NG_SLIDE: gen.slide = (uint8_t)clampi((int)gen.slide + delta, 0, 100); break;
    case NG_OCTAVE: gen.octave = (uint8_t)clampi((int)gen.octave + delta, 1, 5); break;
    default: return;
    }
    render();
}
void gen_transpose(unsigned key)
{
    gen.root = (uint8_t)((key + 5U) % 12U); /* key 0 is F3 */
    render();
}
void gen_evolve_toggle(void) { gen.evolve ^= 1U; bars_mark = fpl_seq_bars; }

/* ------------------------------------------------------------ MIDI out */
void gen_midi_set(unsigned on)
{
    gen.midi_out = (uint8_t)(on != 0);
    fpl_midi_out = gen.midi_out;   /* fpl_seq.c sends the notes (app.c fpl_midi_emit), app.c the clock */
}

/* ------------------------------------------------------------ setup */
COLD void gen_defaults(void)
{
    memset(&gen, 0, sizeof gen);
    gen.root = 9; gen.scale = 0; gen.density = 9; gen.length = 16;
    gen.accent = 25; gen.slide = 15; gen.spread = 55; gen.octave = 3;
    gen.engine = 0; gen.harmonics = 45; gen.timbre = 40; gen.morph = 35;
    gen.freq = 0; gen.lpg = 12;
    gen.mod_speed = 30; gen.mod_depth = 50;
    gen.speed = 4; gen.triplet = 0; gen.chance = 100;
    gen.rev_mix = 30; gen.rev_size = 70; gen.rev_decay = 60; gen.rev_tone = 35;
    gen.del_mix = 20; gen.del_div = 3; gen.del_fb = 45;
    memcpy(gen.live, &gen.harmonics, 3);
}
/* fresh: new seeds (a new melody); else the seeds already in gen (a saved one) are played */
COLD void gen_start(unsigned fresh)
{
    if (fresh) {
        stir();
        seeds();
        history.valid = 0;
    }
    memcpy(gen.live, &gen.harmonics, 3);
    memset(lfo, 0, sizeof lfo);
    fpl_midi_out = gen.midi_out;
    sound_push();
    fx_push();
    fpl.active = 1;
    render();
    gen.ready = 1;
}

/* ------------------------------------------------------------ poll */
void gen_poll(uint32_t now)
{
    if (!gen.ready) return;
    if (gen.flash && (int32_t)(now - gen.flash_until) >= 0) gen.flash = 0;
    mod_poll(now);
    int step = fpl_seq_step;
    gen.play_step = (uint8_t)(step < 0 ? 0 : step);
    if (!gen.playing || !was_playing) bars_mark = fpl_seq_bars;
    was_playing = gen.playing;
    /* EVOLVE: mutate every 8 pattern loops. */
    if (gen.evolve && fpl_seq_bars - bars_mark >= 8U) { bars_mark = fpl_seq_bars; gen_mutate(2); }
}
