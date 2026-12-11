/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant: a playable Plaits synth for the M-VAVE FM-1, on fm1-base (DESIGN.md).
 *
 * The sound (dsp/) is FM-PLAITS's (by @narti_live): the Plaits-derived engines, the low pass gate, the reverb and the
 * delay, with Deviant's gate, filter and envelopes added. This file is the rest: the note stack, MIDI, the presets
 * and settings, the controls and the screens, on fm1-base's platform (plat.h). params.c is the parameter table.
 *
 * Two contexts. The audio interrupt (app_render) owns the voice: it reads MIDI in, keeps the held notes, and once a
 * block turns the live values (val[]) into the voice's parameters. The main loop (app_frame) owns the panel, the
 * presets and the store; it sends the keys' notes to the audio side through a queue (evq). Both write val[] (a knob, a
 * MIDI CC): a 16-bit store is whole on this CPU, and the last one wins.
 *
 * Part of the unity build (device/unity.c, host/plat_host.c), after the platform: gfx.c, announce.c and lib/touch.c
 * are in scope. The DSP units in dsp/ are compiled on their own at -O2 (fm1.toml o2). */
#include <string.h>
#include "fpl_voice.h"
#include "fpl_audio.h"
#include "fpl_port.h"
#include "params.c"

_Static_assert(APP_BLOCK == FPL_BLOCK, "app.h APP_BLOCK and dsp/fpl_port.h FPL_BLOCK differ");

#define SR 44100u
#define NSLOTS 128
#define BANK_SLOTS 48                    /* presets in a bank object: 48 x 80 bytes is PLAT_STORE_MAX */
#define NBANKS 3                         /* 48 + 48 + 32 */
#define NAME_LEN 12
#define PRESET_MAGIC 0xD3u               /* a record of this layout (v0.3); v0.2's (60 bytes) never had it */

/* --------------------------------------------------------------- values --- */
static volatile int16_t val[NPARAM];     /* the live values: the edit buffer (0 .. NPR-1), then the global settings */

static int pclamp(int p, int v) { return v < PARAM[p].lo ? PARAM[p].lo : v > PARAM[p].hi ? PARAM[p].hi : v; }

static float e2(float x)                 /* 2^x, about 0.1 % (main loop and audio: no libc) */
{
    int i = (int)x;
    float f;
    union { float f; int32_t i; } u;
    if (x < (float)i)
        i--;
    f = x - (float)i;
    if (i < -126)
        return 0.0f;
    if (i > 127)
        i = 127;
    u.i = (int32_t)(i + 127) << 23;
    return u.f * (1.0f + f * (0.6951786f + f * (0.2261505f + f * 0.0780299f)));
}

static float p_time(float v) { return 0.001f * e2(v * (14.0f / 127.0f)); }            /* 1 ms .. 16 s */
static float p_glide(float v) { return v > 0.5f ? 0.002f * e2(v * (11.0f / 127.0f)) : 0.0f; } /* off, 2 ms .. 4 s */
static float p_dfree(float v) { return 0.02f * e2(v * (6.2f / 127.0f)); }             /* 20 ms .. 1.47 s */
static float p_cut_hz(int v) { return 20.0f * e2((float)v * (120.0f / 127.0f) / 12.0f); }

/* ------------------------------------------------------------- presets --- */
typedef struct {
    char name[NAME_LEN];                 /* not terminated when full */
    uint8_t count;                       /* parameters stored (NPR when saved); 0 = an empty slot (INIT) */
    uint8_t magic;                       /* PRESET_MAGIC */
    uint8_t rsv[2];
    uint8_t p[PRESET_BYTES];             /* value - lo, in params.c's order */
} preset_t;
_Static_assert(sizeof(preset_t) * BANK_SLOTS == PLAT_STORE_MAX, "a bank of presets is one store object");
_Static_assert(BANK_SLOTS * NBANKS >= NSLOTS, "the banks hold every slot");

static uint32_t bank_slots(uint32_t b) { return b + 1u < NBANKS ? BANK_SLOTS : NSLOTS - BANK_SLOTS * (NBANKS - 1u); }

static preset_t bank[NSLOTS];
static uint8_t slot;                     /* the preset loaded (0 .. 127; shown 1 .. 128) */
static char ed_name[NAME_LEN + 1];       /* the edit buffer's name */

static void preset_put(preset_t *r, const char *name, const int16_t *v)   /* values into a record */
{
    uint32_t i;
    memset(r, 0, sizeof *r);
    for (i = 0; i < NAME_LEN && name[i]; i++)
        r->name[i] = name[i];
    r->count = NPR;
    r->magic = PRESET_MAGIC;
    for (i = 0; i < NPR; i++)
        r->p[i] = (uint8_t)(pclamp((int)i, v[i]) - PARAM[i].lo);
}

static void preset_get(const preset_t *r, int16_t *v, char *name)   /* a record into values (and its name) */
{
    uint32_t i;
    if (v)
        for (i = 0; i < NPR; i++)
            v[i] = (int16_t)(r->count > i ? pclamp((int)i, PARAM[i].lo + r->p[i]) : PARAM[i].def);
    if (!name)
        return;
    if (!r->count) {
        memcpy(name, "INIT", 5);
        return;
    }
    for (i = 0; i < NAME_LEN && r->name[i]; i++)
        name[i] = r->name[i];
    name[i] = 0;
}

static void factory_slot(uint32_t s)     /* what a slot holds until it is saved over */
{
    int16_t v[NPR];
    uint32_t i;
    memset(&bank[s], 0, sizeof bank[s]);
    bank[s].magic = PRESET_MAGIC;
    if ((int)s >= NFACTORY)
        return;
    for (i = 0; i < NPR; i++)
        v[i] = PARAM[i].def;
    for (i = 0; i < 24u && FACTORY[s].set[i][0] >= 0; i++)
        v[FACTORY[s].set[i][0]] = (int16_t)FACTORY[s].set[i][1];
    preset_put(&bank[s], FACTORY[s].name, v);
}

static void banks_load(void)
{
    uint32_t b, s;
    for (b = 0; b < NBANKS; b++) {
        int len = (int)(bank_slots(b) * sizeof(preset_t)),
            n = plat_store_size(OBJ_BANK0 + b) == len ? plat_store_load(OBJ_BANK0 + b, &bank[b * BANK_SLOTS], (uint32_t)len)
                                                      : -1;
        for (s = 0; s < bank_slots(b); s++) {
            const preset_t *r = &bank[b * BANK_SLOTS + s];
            uint32_t i, ok = n == len && r->magic == PRESET_MAGIC && r->count <= PRESET_BYTES;
            for (i = 0; ok && i < NAME_LEN && r->name[i]; i++)   /* (another firmware's object is not ours) */
                ok = r->name[i] >= ' ' && r->name[i] <= 'Z';
            if (!ok)
                factory_slot(b * BANK_SLOTS + s);
        }
    }
}

static void slot_load(uint32_t s)        /* a slot into the edit buffer (its unsaved edits are dropped) */
{
    int16_t v[NPR];
    uint32_t i;
    slot = (uint8_t)(s % NSLOTS);
    preset_get(&bank[slot], v, ed_name);
    for (i = 0; i < NPR; i++)
        val[i] = v[i];
}

static int edits_differ(void)            /* the edit buffer is not what its slot holds */
{
    int16_t v[NPR];
    char n[NAME_LEN + 1];
    uint32_t i;
    preset_get(&bank[slot], v, n);
    for (i = 0; i < NPR; i++)
        if (v[i] != val[i])
            return 1;
    for (i = 0; i <= NAME_LEN; i++)
        if (n[i] != ed_name[i])
            return 1;
        else if (!n[i])
            break;
    return 0;
}

static int slot_save(uint32_t s)         /* the edit buffer into slot s, and its bank to the store */
{
    int16_t v[NPR];
    uint32_t i, b = s / BANK_SLOTS;
    for (i = 0; i < NPR; i++)
        v[i] = val[i];
    preset_put(&bank[s], ed_name, v);
    slot = (uint8_t)s;
    return plat_store_save(OBJ_BANK0 + b, &bank[b * BANK_SLOTS], bank_slots(b) * sizeof(preset_t));
}

/* ------------------------------------------------------------ settings --- */
#define SET_MAGIC 0x44565432u            /* "DVT2" (DVT1 was the generative v0.1's: defaults instead) */
typedef struct {
    uint32_t magic;
    uint16_t tempo;
    uint8_t slot;
    int8_t octave;
    int16_t gl[NGL];
} settings_t;
static settings_t saved_set;

static volatile uint16_t tempo = 120;    /* BPM, the internal clock's (30 .. 300) */
static int8_t octave;                    /* the keys' octave, -3 .. +3 (key 0 is F3) */

static void settings_take(settings_t *s)
{
    uint32_t i;
    memset(s, 0, sizeof *s);
    s->magic = SET_MAGIC;
    s->tempo = tempo;
    s->slot = slot;
    s->octave = octave;
    for (i = 0; i < NGL; i++)
        s->gl[i] = val[NPR + i];
}

static void settings_load(void)
{
    settings_t s;
    uint32_t i;
    for (i = NPR; i < NPARAM; i++)
        val[i] = PARAM[i].def;
    if (plat_store_load(OBJ_SETTINGS, &s, sizeof s) == (int)sizeof s && s.magic == SET_MAGIC) {
        tempo = (uint16_t)clamp(s.tempo, 30, 300);
        octave = (int8_t)clamp(s.octave, -3, 3);
        for (i = 0; i < NGL; i++)
            val[NPR + i] = (int16_t)pclamp((int)(NPR + i), s.gl[i]);
        slot_load(s.slot);
    } else {
        slot_load(0);
    }
    settings_take(&saved_set);
}

static int settings_save(void)           /* when they changed: 0 = saved or the same */
{
    settings_t s;
    settings_take(&s);
    if (!memcmp(&s, &saved_set, sizeof s))
        return 0;
    if (plat_store_save(OBJ_SETTINGS, &s, sizeof s))
        return -1;
    saved_set = s;
    return 0;
}

/* --------------------------------------------------------- the clock --- */
/* No sequencer yet (v0.4): the clock times the synced delay, and PLAY runs it for MIDI clock out. A sender's clock
 * (MIDI clock in, CLOCK AUTO) sets the tempo while it arrives; Start / Stop / Continue drive the transport. */
static volatile uint32_t frames;         /* the audio's frames since boot */
static float pulse_acc;                  /* frames since the last MIDI clock pulse out (24 a quarter) */
static uint32_t ext_last, ext_period;    /* frames at the last pulse in; between pulses, smoothed */
static volatile uint8_t ext_on;          /* a sender's clock is arriving */
static volatile uint8_t running;
static uint8_t was_running;

#define MIDI_TO (TO_USB | TO_BLE)
static void midi_rt_out(uint32_t status) { plat_midi_send(0x0Fu | status << 8, MIDI_TO); }

static uint32_t tempo_now(void)          /* the sender's while its clock runs */
{
    uint32_t p = ext_period;
    if (ext_on)
        return p ? (SR * 60u + p * 12u) / (p * 24u) : tempo;
    return tempo;
}

static void clock_block(uint32_t n)
{
    float pulse = (float)SR * 60.0f / ((float)tempo * 24.0f);
    if (ext_on && frames - ext_last > SR / 2u) {   /* the sender stopped: the internal clock again */
        ext_on = 0;
        ext_period = 0;
    }
    if (val[GL_MIDIOUT] && !ext_on) {
        if (running) {
            pulse_acc += (float)n;
            while (pulse_acc >= pulse) {
                pulse_acc -= pulse;
                midi_rt_out(0xF8u);
            }
        } else {
            pulse_acc = pulse;           /* the first pulse with Start */
        }
    }
    if (running != was_running) {
        if (val[GL_MIDIOUT] && !ext_on)
            midi_rt_out(running ? 0xFAu : 0xFCu);
        was_running = running;
    }
}

/* ------------------------------------------------------ notes (audio) --- */
/* The held notes, last on top: mono, last-note priority. Letting the top one go returns to the one under it
 * (legato, no new attack); the sustain pedal keeps let-go notes until it is lifted. */
#define HELD 16
static struct { uint8_t note, vel, let_go; } held[HELD];
static volatile uint8_t nheld;
static uint8_t sustain;
static volatile float midi_press, key_press, wheel;   /* 0..1 */
static volatile uint8_t last_vel;
static float note_vel, note_rand;        /* the sounding note's velocity (curved, 0..1) and RANDOM (-1..1) */
static uint32_t rand_state = 0x9E3779B9u;
static uint8_t lfo_restart;              /* a new attack: RETRIG KEY starts the LFO again */
static uint8_t cyc_restart;              /* and the cycling envelope, in ENV and LOOP */
static volatile uint8_t pc_pending;      /* a program change in, + 1, for the main loop */

/* the main loop's notes (the keys) for the audio side: a single-producer queue */
#define EVQ 32u
static volatile uint32_t evq[EVQ];
static volatile uint8_t evq_w, evq_r;
enum { NQ_ON = 1, NQ_OFF, NQ_ALL_OFF };
static void ev_push(uint32_t type, uint32_t note, uint32_t vel)
{
    uint8_t w = evq_w;
    if ((uint8_t)((w + 1u) % EVQ) == evq_r)
        return;                          /* full: dropped (the audio is not running) */
    evq[w] = type << 16 | note << 8 | vel;
    evq_w = (uint8_t)((w + 1u) % EVQ);
}

static float vel_curve(uint32_t v)       /* 1..127 to 0..1, by GLOBAL VEL CURVE */
{
    float x = (float)v / 127.0f;
    if (val[GL_VCURVE] == 0)
        return 1.0f - (1.0f - x) * (1.0f - x);   /* SOFT: loud sooner */
    if (val[GL_VCURVE] == 2)
        return x * x;                    /* HARD */
    return x;
}

static void sound_top(int retrigger)
{
    if (!nheld) {
        fpl_gate_off();
        return;
    }
    note_vel = vel_curve(held[nheld - 1u].vel);
    if (retrigger) {
        rand_state ^= rand_state << 13;
        rand_state ^= rand_state >> 17;
        rand_state ^= rand_state << 5;
        note_rand = (float)(int32_t)rand_state * 4.656613e-10f;
        lfo_restart = 1;
        cyc_restart = 1;
    }
    fpl_gate_on((float)held[nheld - 1u].note, note_vel, retrigger);
}

static void held_drop(uint32_t i)
{
    for (; i + 1u < nheld; i++)
        held[i] = held[i + 1u];
    nheld--;
}

static void note_on(uint32_t note, uint32_t vel)
{
    uint32_t i, was = nheld;
    for (i = 0; i < nheld; i++)
        if (held[i].note == note) {
            held_drop(i);
            break;
        }
    if (nheld == HELD)
        held_drop(0);
    held[nheld].note = (uint8_t)note;
    held[nheld].vel = (uint8_t)(vel ? vel : 1u);
    held[nheld].let_go = 0;
    nheld++;
    last_vel = (uint8_t)vel;
    /* MONO: every note attacks; LEGATO: only one that starts a phrase */
    sound_top(val[PR_VMODE] == 0 || was == 0);
}

static void note_off(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < nheld; i++)
        if (held[i].note == note) {
            if (sustain) {
                held[i].let_go = 1;
                return;
            }
            if (i + 1u == nheld) {
                held_drop(i);
                sound_top(0);            /* back to the note under it, or the release */
            } else {
                held_drop(i);
            }
            return;
        }
}

static void sustain_set(int on)
{
    uint32_t i, top;
    sustain = (uint8_t)on;
    if (on || !nheld)
        return;
    top = held[nheld - 1u].note;
    for (i = nheld; i-- > 0;)
        if (held[i].let_go)
            held_drop(i);
    if (!nheld)
        fpl_gate_off();
    else if (held[nheld - 1u].note != top)
        sound_top(0);
}

static void all_off(void)
{
    nheld = 0;
    sustain = 0;
    midi_press = 0.0f;
    fpl_gate_off();
}

static void midi_cc(uint32_t cc, uint32_t v)
{
    uint32_t i;
    if (cc == 1u)
        wheel = (float)v / 127.0f;
    else if (cc == 64u)
        sustain_set(v >= 64u);
    else if (cc == 120u || cc == 123u)
        all_off();
    else
        for (i = 0; i < NPR; i++)
            if (PARAM[i].cc == cc) {
                int lo = PARAM[i].lo, span = PARAM[i].hi - lo;
                val[i] = (int16_t)(lo + ((int)v * span + 63) / 127);
                break;
            }
}

static void midi_in(void)                /* audio interrupt: everything MIDI in */
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, ch = st & 0x0Fu;
        if (st == 0xF8u) {               /* clock: 24 a quarter */
            uint32_t d = frames - ext_last;
            if (val[GL_CLOCK] != 0)
                continue;                /* CLOCK INT: ours */
            if (ext_on && d > 64u && d < SR)
                ext_period = ext_period ? (ext_period * 7u + d) / 8u : d;
            ext_last = frames;
            ext_on = 1;
            continue;
        }
        if (st == 0xFAu || st == 0xFBu) {
            running = 1;
            continue;
        }
        if (st == 0xFCu) {
            running = 0;
            continue;
        }
        if (st < 0x80u || st >= 0xF0u || (val[GL_CH] && ch != (uint32_t)(val[GL_CH] - 1)))
            continue;
        switch (st & 0xF0u) {
        case 0x90u:                      /* (velocity 0 is a note off) */
            if (d2)
                note_on(d1, d2);
            else
                note_off(d1);
            break;
        case 0x80u:
            note_off(d1);
            break;
        case 0xA0u:                      /* poly pressure: the note sounding's */
            if (nheld && held[nheld - 1u].note == d1)
                midi_press = (float)d2 / 127.0f;
            break;
        case 0xB0u:
            midi_cc(d1, d2);
            break;
        case 0xC0u:
            if (val[GL_PC])
                pc_pending = (uint8_t)(d1 + 1u);
            break;
        case 0xD0u:
            midi_press = (float)d1 / 127.0f;
            break;
        case 0xE0u: {
            int32_t b = (int32_t)(d1 | d2 << 7) - 8192;
            fpl_bend((float)b * (float)val[PR_BEND] / 8192.0f);
            break;
        }
        default:
            break;
        }
    }
}

static void keys_in(void)                /* the main loop's queue */
{
    while (evq_r != evq_w) {
        uint32_t e = evq[evq_r], type = e >> 16;
        evq_r = (uint8_t)((evq_r + 1u) % EVQ);
        if (type == NQ_ON)
            note_on(e >> 8 & 0x7Fu, e & 0x7Fu);
        else if (type == NQ_OFF)
            note_off(e >> 8 & 0x7Fu);
        else
            all_off();
    }
}

/* The live values into the voice's and the effects' parameters, once a block. A parameter the matrix modulates
 * (ASSIGN) is read through pv: its value plus the matrix's offset, in its own range. */
static float add[NPR];                   /* the matrix's ASSIGN offsets this block */
static volatile float eff_view[NPR];     /* (the host's checks) */
static float pv(int p)
{
    float v = (float)val[p] + add[p];
    return v < (float)PARAM[p].lo ? (float)PARAM[p].lo : v > (float)PARAM[p].hi ? (float)PARAM[p].hi : v;
}

static float delay_seconds(void)
{
    float v = pv(PR_DTIME);
    if (val[PR_DSYNC]) {
        uint32_t bpm = tempo_now();
        float s = DIV_Q[(int)v * NDIV / 128] * 60.0f / (float)(bpm ? bpm : 120u);
        while (s > FPL_DELAY_MAX_S)
            s *= 0.5f;
        return s;
    }
    return p_dfree(v);
}

static float c01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }

/* ---- the LFO (audio, once a block) */
static float lfo_phase, lfo_out, lfo_sh, lfo_from, lfo_to;   /* lfo_out: -1..1 */
static volatile float lfo_view, lfo_phase_view, lfo_hz_view;
static float lfo_lo = 1.0f, lfo_hi = -1.0f;                  /* (the host's checks: how far it has swung) */

static uint32_t lfo_rand(void)
{
    rand_state ^= rand_state << 13;
    rand_state ^= rand_state >> 17;
    rand_state ^= rand_state << 5;
    return rand_state;
}

static float lfo_rate_hz(void)           /* free: 0.02 .. 41 Hz; synced: a division of the tempo */
{
    int v = val[PR_LRATE];
    if (val[PR_LSYNC]) {
        uint32_t bpm = tempo_now();
        return (float)(bpm ? bpm : 120u) / (60.0f * LDIV_Q[v * NLDIV / 128]);
    }
    return 0.02f * e2((float)v * (11.0f / 127.0f));
}

static void lfo_block(uint32_t n, float rate_mod)   /* rate_mod: octaves, from the matrix's LFO RATE */
{
    float hz = lfo_rate_hz() * e2(rate_mod), p, out;
    int shape = val[PR_LSHAPE], wrapped = 0;
    lfo_hz_view = hz;
    if (lfo_restart) {
        lfo_restart = 0;
        if (val[PR_LRETRIG]) {
            lfo_phase = 0.0f;
            wrapped = 1;
        }
    }
    lfo_phase += hz * (float)n / (float)SR;
    if (lfo_phase >= 1.0f) {
        lfo_phase -= (float)(int)lfo_phase;
        wrapped = 1;
    }
    if (wrapped) {                       /* a new cycle: S&H and DRIFT take their next value */
        lfo_from = lfo_to;
        lfo_to = (float)(int32_t)lfo_rand() * 4.656613e-10f;
        lfo_sh = lfo_to;
    }
    p = lfo_phase;
    switch (shape) {
    case LS_SINE: {                      /* a parabola pair: close to a sine, no tables */
        float x = p < 0.5f ? p * 4.0f - 1.0f : 3.0f - p * 4.0f;   /* triangle -1..1 */
        out = x * (1.5f - 0.5f * x * x);
        break;
    }
    case LS_TRI: out = p < 0.5f ? p * 4.0f - 1.0f : 3.0f - p * 4.0f; break;
    case LS_SAW: out = 1.0f - p * 2.0f; break;
    case LS_SQUARE: out = p < 0.5f ? 1.0f : -1.0f; break;
    case LS_SH: out = lfo_sh; break;
    default: {                           /* DRIFT: S&H's values joined smoothly */
        float t = p * p * (3.0f - 2.0f * p);
        out = lfo_from + (lfo_to - lfo_from) * t;
        break;
    }
    }
    lfo_out = out;
    lfo_view = out;
    lfo_phase_view = p;
    if (out < lfo_lo)
        lfo_lo = out;
    if (out > lfo_hi)
        lfo_hi = out;
}

/* ---- the cycling envelope (audio, once a block): RISE to 1, HOLD, FALL to 0. ENV: once a note; LOOP: again and
 * again from each note; RUN: again and again, the notes aside */
static float cyc_out, cyc_held;
static uint8_t cyc_stage = 3;            /* 0 rise, 1 hold, 2 fall, 3 done */
static volatile float cyc_view;
static volatile uint32_t cyc_rises;      /* (the host's checks) */

static void cyc_block(uint32_t n)
{
    int mode = val[PR_CMODE];
    float dt = (float)n / (float)SR;
    if (cyc_restart) {
        cyc_restart = 0;
        if (mode != CM_RUN) {
            cyc_stage = 0;
            cyc_rises++;
        }
    }
    if (mode == CM_RUN && cyc_stage == 3) {
        cyc_stage = 0;
        cyc_rises++;
    }
    if (cyc_stage == 0) {                /* (from where it is: a new note mid-fall rises from there) */
        cyc_out += dt / p_time(pv(PR_CRISE));
        if (cyc_out >= 1.0f) {
            cyc_out = 1.0f;
            cyc_stage = 1;
            cyc_held = 0.0f;
        }
    } else if (cyc_stage == 1) {
        cyc_held += dt;
        if (cyc_held >= p_time(pv(PR_CHOLD)) || val[PR_CHOLD] == 0)
            cyc_stage = 2;
    } else if (cyc_stage == 2) {
        cyc_out -= dt / p_time(pv(PR_CFALL));
        if (cyc_out <= 0.0f) {
            cyc_out = 0.0f;
            cyc_stage = 3;
            if (mode != CM_ENV) {        /* LOOP, RUN: round again */
                cyc_stage = 0;
                cyc_rises++;
            }
        }
    }
    cyc_view = cyc_out;
}

/* ---- the mod matrix: each slot's source times its amount, summed by destination (in that destination's units) */
static float mod_src(int src, float press)
{
    switch (src) {
    case MS_LFO: return lfo_out;
    case MS_MODENV: return fpl_modenv_view;
    case MS_VEL: return note_vel;
    case MS_PRESS: return press;
    case MS_WHEEL: return wheel;
    case MS_KEY: {
        float k = nheld ? ((float)held[nheld - 1u].note - 60.0f) / 36.0f : 0.0f;
        return k < -1.0f ? -1.0f : k > 1.0f ? 1.0f : k;
    }
    case MS_RANDOM: return note_rand;
    case MS_CYC: return cyc_out;
    default: return 0.0f;
    }
}

static const float MOD_RANGE[NMD] = {24.0f, 1.0f, 1.0f, 1.0f, 96.0f, 1.0f, 1.0f, 4.0f};   /* semitones, levels, octaves */
static volatile float mod_view[NMD];
static uint8_t wheel_routed;             /* a slot takes the mod wheel: its own vibrato is off */

static void mod_matrix(float *m, float press)
{
    uint32_t i;
    wheel_routed = 0;
    for (i = 0; i < NMD; i++)
        m[i] = 0.0f;
    for (i = 0; i < NPR; i++)
        add[i] = 0.0f;
    for (i = 0; i < NSLOT_MOD; i++) {
        int src = val[PR_M1S + 3 * i], dst = val[PR_M1D + 3 * i];
        float a = (float)val[PR_M1A + 3 * i] / 63.0f;
        if (src == MS_WHEEL)
            wheel_routed = 1;
        if (src == MS_OFF || dst < 0 || dst >= NMDST || a == 0.0f)
            continue;
        a *= a < 0.0f ? -a : a;          /* a curve: fine amounts near the middle (vibrato), full at the ends */
        if (dst < NMD)
            m[dst] += mod_src(src, press) * a * MOD_RANGE[dst];
        else {                           /* ASSIGN: the parameter's whole range */
            int pp = MODP[dst - NMD].p;
            add[pp] += mod_src(src, press) * a * (float)(PARAM[pp].hi - PARAM[pp].lo);
        }
    }
    for (i = 0; i < NMD; i++)
        mod_view[i] = m[i];
}

static void voice_params(uint32_t n)
{
    float press = midi_press > key_press ? midi_press : key_press, m[NMD];
    int pd = val[GL_PRESS];
    float vib;
    mod_matrix(m, press);
    lfo_block(n, m[MD_LRATE]);
    cyc_block(n);
    vib = wheel_routed ? 0.0f : wheel * 0.6f;
    if (pd == 4 && press * 0.6f > vib)
        vib = press * 0.6f;
    fpl.engine = val[PR_ENGINE];
    fpl.harmonics = c01((float)val[PR_HARM] / 127.0f + m[MD_HARM]);
    fpl.timbre = c01((float)val[PR_TIMB] / 127.0f + (pd == 1 ? press * 0.5f : 0.0f) + m[MD_TIMB]);
    fpl.morph = c01((float)val[PR_MORPH] / 127.0f + (pd == 2 ? press * 0.5f : 0.0f) + m[MD_MORPH]);
    fpl.transpose = (float)val[PR_COARSE] + pv(PR_FINE) * 0.01f + (float)(val[GL_TUNE] - 440) * 0.03935f +
                    m[MD_PITCH];
    fpl.vibrato = vib;
    fpl.glide = p_glide(pv(PR_GLIDE));
    fpl.filter_type = val[PR_FTYPE];
    fpl.cutoff = (float)val[PR_CUTOFF] * (120.0f / 127.0f) + (pd == 3 ? press * 48.0f : 0.0f) + m[MD_CUTOFF];
    fpl.resonance = c01((float)val[PR_RES] / 127.0f + m[MD_RES]);
    fpl.level = c01(1.0f + m[MD_LEVEL]);
    fpl.key_track = pv(PR_KEYTRK) / 127.0f;
    fpl.fenv_amount = pv(PR_FENV) / 64.0f;
    fpl.fvel_amount = pv(PR_FVEL) / 127.0f;
    fpl.amp_a = p_time(pv(PR_AA));
    fpl.amp_d = p_time(pv(PR_AD));
    fpl.amp_s = pv(PR_AS) / 127.0f;
    fpl.amp_r = p_time(pv(PR_AR));
    fpl.amp_mode = val[PR_AMODE];
    fpl.avel_amount = (float)val[PR_AVEL] / 127.0f;
    fpl.mod_a = p_time(pv(PR_MA));
    fpl.mod_d = p_time(pv(PR_MD));
    fpl.mod_s = pv(PR_MS) / 127.0f;
    fpl.mod_r = p_time(pv(PR_MR));
    fpl_fx.rev_mix = pv(PR_RMIX) / 127.0f;
    fpl_fx.rev_size = pv(PR_RSIZE) / 127.0f;
    fpl_fx.rev_decay = pv(PR_RDECAY) >= 126.5f ? 1.0f : pv(PR_RDECAY) * (0.98f / 127.0f);
    fpl_fx.rev_tone = pv(PR_RTONE) / 127.0f;
    fpl_fx.del_mix = pv(PR_DMIX) / 127.0f;
    fpl_fx.del_feedback = pv(PR_DFB) * (0.95f / 127.0f);
    fpl_fx.del_seconds = delay_seconds();
#ifdef PLAT_HOST
    {
        uint32_t i;
        for (i = 0; i < NPR; i++)
            eff_view[i] = pv((int)i);
    }
#endif
}

/* ------------------------------------------------------------ the sound --- */
static int32_t block[2 * FPL_BLOCK];
static float gain_now;
static volatile uint8_t cpu_now, cpu_peak;   /* the render's share of its time, %: the last, and the most (decaying) */

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t at, i;
    float gain = (float)master_q12 / 4096.0f;   /* MASTER, read once a block */
    uint32_t t0 = plat_ticks24(), pct;
    midi_in();
    keys_in();
    for (at = 0; at < n; at += FPL_BLOCK) {
        uint32_t m = n - at < FPL_BLOCK ? n - at : FPL_BLOCK;
        clock_block(m);
        voice_params(m);
        memset(block, 0, sizeof block);
        fpl_render_add(block);
        for (i = 0; i < m; i++) {
            gain_now += (gain - gain_now) * 0.004f;    /* ~5 ms: turning MASTER does not click */
            lr[2 * (at + i)] = (int32_t)((float)block[2 * i] * gain_now);
            lr[2 * (at + i) + 1] = (int32_t)((float)block[2 * i + 1] * gain_now);
        }
        frames += m;
    }
    /* the time it took, against the time the frames last (24 ticks a microsecond) */
    pct = (plat_ticks24() - t0) * 100u / (n * (PLAT_TICKS_PER_US * 1000000u / SR) + 1u);
    cpu_now = (uint8_t)(pct > 255u ? 255u : pct);
    if (cpu_now >= cpu_peak)
        cpu_peak = cpu_now;
    else if (!(frames & 0x3FFFu) && cpu_peak)
        cpu_peak--;                      /* (a point every 0.37 s) */
}

void app_panic(void)
{
    running = 0;
    fpl.active = 0;
}

static uint8_t boot_hold;                /* app_init ran: app_ui_init keeps the boot screen up a moment */

void app_init(void)
{
    boot_hold = 1;
    fpl_voice_init();
    banks_load();
    settings_load();
    touch_on(1);                         /* velocity and pressure: the keys' readings on */
}

/* -------------------------------------------------------------------- UI --- */
/* Colour by section (DESIGN.md): each section's accent (D_ACC) and a darker one for the second row and secondary
 * marks (D_ACC2), set for the page drawn (section_colours); ink, greys and an alert pink (D_ALERT: negative amounts,
 * unsaved edits, the clock running, the CPU high) are shared. Type: Rajdhani (build.sh) */
static uint16_t acc1 = RGB(200, 240, 60), acc2 = RGB(128, 168, 38);
#include "splash.c"                      /* the boot screen */
#define SPLASH_MS 1600u                  /* how long it holds after the start (its animation settles by 1.25 s) */
#define D_ACC acc1
#define D_ACC2 acc2
#define D_ALERT RGB(255, 61, 127)
#define D_INK RGB(237, 234, 224)
#define D_GRAY RGB(140, 138, 132)
#define D_DIM RGB(92, 92, 92)
#define D_CELL RGB(26, 26, 26)

static struct {
    uint8_t page, back;                  /* the page shown; the one SAVE returns to */
    char msg[2][24];                     /* a short message in the footer */
    uint32_t msg_until;
    uint32_t btn, keys;                  /* held at the last input */
    int8_t key_note[NKEYS];              /* the note each held key plays */
    int8_t last_key;                     /* the key played last: its pressure counts */
    uint32_t save_ms;                    /* SAVE went down (held: the SAVE page) */
    uint8_t save_held;
    uint8_t target, cursor;              /* the SAVE page: the slot it saves to; the name's character being set */
    uint32_t sig[3];                     /* what each band shows: drawn again when it changes */
    int8_t scope[224];
    uint32_t scope_rev, scope_ms;
    uint8_t dirty;
    uint8_t redraw;
    uint8_t shift;                       /* SEL held: K1..K4's second row */
    uint8_t mslot;                       /* MATRIX: the slot K2..K4 set (0..3) */
    uint32_t boot_until;                 /* the boot screen stays until then, or a button, a key or a knob */
    uint32_t boot_frame;                 /* its last animation frame (splash_frame) */
    uint8_t boot_frame0;                 /* splash_frame's first frame still to draw */
} ui;

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void text_cpy(char *d, const char *s)   /* (the FM-1's libc has no strcpy / strlen) */
{
    *d = 0;
    text_cat(d, s);
}

static void int_text(int32_t v, char *b)     /* signed, no padding */
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void signed_text(int32_t v, char *b)  /* "+1", "0", "-1" */
{
    if (v > 0) {
        *b++ = '+';
    }
    int_text(v, b);
}

static void slot_text(uint32_t s, char *b)   /* "001" .. "128" */
{
    s++;
    b[0] = (char)('0' + s / 100u);
    b[1] = (char)('0' + s / 10u % 10u);
    b[2] = (char)('0' + s % 10u);
    b[3] = 0;
}

static void note_text(int n, char *b)
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (n < 0)
        n = 0;
    text_cpy(b, NN[n % 12]);
    int_text(n / 12 - 1, b + (NN[n % 12][1] ? 2 : 1));
}

static uint32_t sig_mix(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}

/* a value as the screen shows it */
static void param_text(int p, char *b)
{
    int v = val[p];
    char t[12];
    switch (PARAM[p].fmt) {
    case F_SIGNED: signed_text(v, b); break;
    case F_SEMI:
        signed_text(v, b);
        text_cat(b, " ST");
        break;
    case F_CENT:
        signed_text(v, b);
        text_cat(b, " CT");
        break;
    case F_ENGINE: text_cpy(b, fpl_engine_name((unsigned)v)); break;
    case F_GLIDE:
        if (!v) {
            text_cpy(b, "OFF");
            break;
        }
        /* fall through */
    case F_TIME: {
        float s;
        if (p == PR_CHOLD && !v) {       /* (no hold: straight from rise to fall) */
            text_cpy(b, "OFF");
            break;
        }
        s = PARAM[p].fmt == F_GLIDE ? p_glide((float)v) : p_time((float)v);
        if (s < 1.0f) {
            int_text((int32_t)(s * 1000.0f + 0.5f), b);
            text_cat(b, " MS");
        } else {
            int_text((int32_t)s, b);
            text_cat(b, ".");
            int_text((int32_t)(s * 10.0f) % 10, t);
            text_cat(b, t);
            text_cat(b, " S");
        }
        break;
    }
    case F_VMODE: text_cpy(b, VMODE_NAME[v & 1]); break;
    case F_FTYPE: text_cpy(b, FTYPE_NAME[v % 3]); break;
    case F_HZ: {
        float hz = p_cut_hz(v);
        if (hz >= 1000.0f) {
            int_text((int32_t)(hz / 1000.0f), b);
            text_cat(b, ".");
            int_text((int32_t)(hz / 100.0f) % 10, t);
            text_cat(b, t);
            text_cat(b, "K");
        } else {
            int_text((int32_t)(hz + 0.5f), b);
        }
        break;
    }
    case F_PCT:
        int_text((v * 100 + 63) / 127, b);
        text_cat(b, "%");
        break;
    case F_AMODE: text_cpy(b, AMODE_NAME[v & 1]); break;
    case F_RDECAY:
        if (v >= 127)
            text_cpy(b, "FRZ");
        else
            int_text(v, b);
        break;
    case F_DTIME:
        if (val[PR_DSYNC])
            text_cpy(b, DIV_NAME[v * NDIV / 128]);
        else {
            int_text((int32_t)(p_dfree((float)v) * 1000.0f + 0.5f), b);
            text_cat(b, " MS");
        }
        break;
    case F_ONOFF: text_cpy(b, v ? "ON" : "OFF"); break;
    case F_CH:
        if (!v)
            text_cpy(b, "OMNI");
        else
            int_text(v, b);
        break;
    case F_PRESS: text_cpy(b, PRESS_NAME[v % 5]); break;
    case F_CURVE: text_cpy(b, CURVE_NAME[v % 3]); break;
    case F_HZ_A4:
        int_text(v, b);
        text_cat(b, " HZ");
        break;
    case F_CLOCK: text_cpy(b, CLOCK_NAME[v & 1]); break;
    case F_LSHAPE: text_cpy(b, LSHAPE_NAME[v % 6]); break;
    case F_RETRIG: text_cpy(b, RETRIG_NAME[v & 1]); break;
    case F_MSRC: text_cpy(b, MSRC_NAME[v % NMS]); break;
    case F_MDST: text_cpy(b, v < NMD ? MDST_NAME[v] : MODP[(v - NMD) % NMODP].name); break;
    case F_CMODE: text_cpy(b, CMODE_NAME[v % 3]); break;
    case F_LRATE:
        if (val[PR_LSYNC])
            text_cpy(b, LDIV_NAME[v * NLDIV / 128]);
        else {
            float hz = 0.02f * e2((float)v * (11.0f / 127.0f));
            if (hz < 10.0f) {
                int_text((int32_t)hz, b);
                text_cat(b, ".");
                int_text((int32_t)(hz * 100.0f + 0.5f) % 100 / 10, t);
                text_cat(b, t);
                int_text((int32_t)(hz * 100.0f + 0.5f) % 10, t);
                text_cat(b, t);
            } else {
                int_text((int32_t)(hz + 0.5f), b);
            }
            text_cat(b, " HZ");
        }
        break;
    default: int_text(v, b); break;
    }
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1400u;
    ui.redraw = 1;
    if (ann_on()) {                      /* and to a screen reader (announce.c, fm1-reader) */
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static int knob_param(uint32_t k)        /* the parameter on knob k now (-1: none) */
{
    const page_t *pg = &PAGE[ui.page];
    int p = ui.shift ? pg->s[k] : pg->k[k];
    if (ui.page == PG_MATRIX && p >= 0)
        p += 3 * ui.mslot;               /* the slot's own */
    return p;
}

static void say_param(int p)
{
    char t[16];
    param_text(p, t);
    app_say(PARAM[p].label, t);
}

/* a screen reader that has just started listening (or asks) hears the page */
static void speak(void)
{
    char t[200], v[16], n[8];
    uint32_t k;
    if (ann_on() && ann_where()) {
        t[0] = 0;
        text_cat(t, APP_NAME ". ");
        text_cat(t, PAGE[ui.page].name);
        text_cat(t, ". PRESET ");
        int_text(slot + 1, n);
        text_cat(t, n);
        text_cat(t, " ");
        text_cat(t, ed_name);
        text_cat(t, ". ");
        text_cat(t, fpl_engine_name((unsigned)val[PR_ENGINE]));
        for (k = 0; k < 4u; k++) {
            int p = knob_param(k);
            if (p < 0)
                continue;
            param_text(p, v);
            text_cat(t, ". ");
            text_cat(t, PARAM[p].label);
            text_cat(t, " ");
            text_cat(t, v);
        }
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

/* ------------------------------------------------------------ controls --- */
static int accel(int32_t e)              /* detents since the last frame, faster when turned fast */
{
    int32_t a = e < 0 ? -e : e;
    return (int)(a >= 4 ? e * 4 : a >= 2 ? e * 2 : e);
}

static void param_turn(int p, int32_t e)
{
    int span = PARAM[p].hi - PARAM[p].lo;
    int v = pclamp(p, val[p] + (span > 24 ? accel(e) : (int)e));
    if (v == val[p])
        return;
    val[p] = (int16_t)v;
    say_param(p);
}

static void page_show(uint32_t pg)
{
    if (ui.page == PG_SAVE && pg != PG_SAVE)
        app_say("SAVE", "CANCELLED");
    if ((ui.page == PG_GLOBAL || ui.page == PG_MIDI) && pg != PG_GLOBAL && pg != PG_MIDI)
        settings_save();                 /* the global settings keep when their pages close */
    ui.page = (uint8_t)pg;
    ui.redraw = 1;
    if (ann_on())
        ann_say(PAGE[pg].name, 0, ANN_NOW);
}

static void page_button(uint32_t first, uint32_t second)   /* a section's button: its first page, then the next */
{
    page_show(ui.page == first ? second : first);
}

static void page_button3(uint32_t a, uint32_t b, uint32_t c)   /* three pages, in turn */
{
    page_show(ui.page == a ? b : ui.page == b ? c : a);
}

static uint32_t out_ch(void) { return val[GL_CH] ? (uint32_t)(val[GL_CH] - 1) : 0u; }

static void key_note_out(uint32_t on, uint32_t note, uint32_t vel)
{
    if (!val[GL_MIDIOUT])
        return;
    if (on)
        plat_midi_send(0x09u | (0x90u | out_ch()) << 8 | note << 16 | vel << 24, MIDI_TO);
    else
        plat_midi_send(0x08u | (0x80u | out_ch()) << 8 | note << 16, MIDI_TO);
}

static void save_open(void)
{
    ui.back = ui.page;
    ui.target = slot;
    ui.cursor = 0;
    page_show(PG_SAVE);
}

static void save_do(uint32_t s)
{
    char t[24];
    int r = slot_save(s);
    settings_save();
    slot_text(s, t);
    text_cat(t, " ");
    text_cat(t, ed_name);
    app_say(r ? "SAVE FAILED" : "SAVED", t);
}

static void name_char(int32_t e)         /* the SAVE page: the character at the cursor */
{
    static const char CH[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-#.";
    int32_t n = (int32_t)sizeof CH - 1, i;
    uint32_t at = ui.cursor, len = 0;
    while (ed_name[len])
        len++;
    while (len <= at) {                  /* (the cursor past the end: spaces up to it) */
        ed_name[len++] = ' ';
        ed_name[len] = 0;
    }
    for (i = 0; i < n && CH[i] != ed_name[at]; i++)
        ;
    if (i >= n)
        i = 0;
    ed_name[at] = CH[((i + e) % n + n) % n];
    for (len = NAME_LEN; len > 0 && (ed_name[len - 1u] == ' ' || !ed_name[len - 1u]); len--)
        ed_name[len - 1u] = 0;           /* trailing spaces off */
}

static void input(void)
{
    uint32_t btn = plat_buttons(), pressed = btn & ~ui.btn, released = ui.btn & ~btn, keys, k, now = plat_ms();
    int32_t e[NE];
    for (k = 0; k < NE; k++)
        e[k] = plat_enc((int)k);

    /* the keys: notes with their velocity, the last one's pressure */
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            int32_t note = clamp(53 + (int32_t)k + 12 * octave, 0, 127);
            uint32_t v = touch_vel(k);
            if (v < 1u)
                v = 1u;
            ui.key_note[k] = (int8_t)note;
            ui.last_key = (int8_t)k;
            if (val[GL_LOCAL])
                ev_push(NQ_ON, (uint32_t)note, v);
            key_note_out(1, (uint32_t)note, v);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            if (val[GL_LOCAL])
                ev_push(NQ_OFF, (uint32_t)ui.key_note[k], 0);
            key_note_out(0, (uint32_t)ui.key_note[k], 0);
        }
    }
    if (keys && ui.last_key >= 0 && (keys >> ui.last_key & 1u)) {
        uint32_t pr = touch_pressure((uint32_t)ui.last_key);
        if (pr != (uint32_t)(key_press * 127.0f + 0.5f) && val[GL_MIDIOUT])
            plat_midi_send(0x0Au | (0xA0u | out_ch()) << 8 | (uint32_t)ui.key_note[ui.last_key] << 16 | pr << 24,
                           MIDI_TO);
        key_press = (float)pr / 127.0f;
    } else {
        key_press = 0.0f;
    }
    ui.keys = keys;

    /* the buttons */
    ui.shift = (uint8_t)(btn >> B_SEL & 1u);
    if (pressed >> B_HOME & 1u)
        page_show(PG_HOME);
    if (pressed >> B_EDIT & 1u)
        page_button(PG_OSC, PG_FILTER);
    if (pressed >> B_ENV & 1u)
        page_button3(PG_AMP, PG_MOD, PG_CYC);
    if (pressed >> B_FX & 1u)
        page_button(PG_REVERB, PG_DELAY);
    if (pressed >> B_GLO & 1u)
        page_button(PG_GLOBAL, PG_MIDI);
    if (pressed >> B_LFO & 1u)
        page_button(PG_LFO, PG_MATRIX);
    if ((pressed >> B_ARP & 1u) || (pressed >> B_SEQ & 1u) || (pressed >> B_REC & 1u))
        app_say("PATTERNS", "COME IN V0.4");
    if (pressed >> B_PLAY & 1u) {
        running = (uint8_t)!running;
        app_say("CLOCK", running ? "RUNNING" : "STOPPED");
    }
    if ((pressed >> B_OCTDN & 1u) || (pressed >> B_OCTUP & 1u)) {
        char t[8];
        octave = (int8_t)clamp(octave + ((pressed >> B_OCTUP & 1u) ? 1 : -1), -3, 3);
        signed_text(octave, t);
        app_say("OCTAVE", t);
    }
    if (pressed >> B_SAVE & 1u) {
        ui.save_ms = now;
        ui.save_held = 0;
        if (ui.page == PG_SAVE) {        /* the SAVE page: SAVE saves */
            save_do(ui.target);
            ui.save_held = 1;            /* (its release does nothing more) */
            ui.page = ui.back;
            ui.redraw = 1;
        }
    }
    if ((btn >> B_SAVE & 1u) && !ui.save_held && now - ui.save_ms >= 500u) {
        ui.save_held = 1;                /* held: choose a slot and a name */
        save_open();
    }
    if ((released >> B_SAVE & 1u) && !ui.save_held)
        save_do(slot);                   /* a tap: over the preset loaded */
    ui.btn = btn;

    /* the encoders */
    if (ui.page == PG_SAVE) {
        if (e[EN_PRESET])
            ui.target = (uint8_t)(((int32_t)ui.target + NSLOTS + accel(e[EN_PRESET]) % NSLOTS) % NSLOTS);
        if (e[EN_K1])
            ui.cursor = (uint8_t)clamp(ui.cursor + e[EN_K1], 0, NAME_LEN - 1);
        if (e[EN_K2])
            name_char(e[EN_K2]);
        return;
    }
    if (e[EN_PRESET]) {                  /* browse: the next preset loads at once */
        char t[24];
        slot_load((uint32_t)(((int32_t)slot + NSLOTS + accel(e[EN_PRESET]) % NSLOTS) % NSLOTS));
        slot_text(slot, t);
        text_cat(t, " ");
        text_cat(t, ed_name);
        app_say("PRESET", t);
    }
    if (e[EN_ALGO])
        param_turn(PR_ENGINE, e[EN_ALGO]);
    if (e[EN_SELECT]) {
        char t[12];
        tempo = (uint16_t)clamp(tempo + accel(e[EN_SELECT]), 30, 300);
        int_text(tempo, t);
        app_say("TEMPO", t);
    }
    if (ui.page == PG_MATRIX && !ui.shift && e[EN_K1]) {   /* MATRIX: K1 the slot */
        char t[4] = {0};
        ui.mslot = (uint8_t)clamp(ui.mslot + e[EN_K1], 0, NSLOT_MOD - 1);
        t[0] = (char)('1' + ui.mslot);
        app_say("SLOT", t);
    }
    for (k = 0; k < 4u; k++)
        if (e[EN_K1 + k]) {
            int p = knob_param(k);
            if (p >= 0)
                param_turn(p, e[EN_K1 + k]);
        }
}

void app_input_only(void) { input(); }

static void leds(void)
{
    static const uint8_t PAGE_BTN[NPAGES] = {B_HOME, B_EDIT, B_EDIT, B_ENV, B_ENV, B_FX, B_FX, B_GLO, B_GLO,
                                             B_LFO, B_LFO, B_ENV, B_SAVE};
    uint32_t b = 1u << PAGE_BTN[ui.page];
    if (running)
        b |= 1u << B_PLAY;
    if (ui.dirty)
        b |= 1u << B_SAVE;
    plat_glow(1);
    plat_leds(b | ui.btn, ui.keys);
}

/* ---------------------------------------------------------- the screen --- */
/* three bands: the header (0..31), the page (34..189), the knobs and the footer (190..239) */
#define MID_Y 34
#define MID_H 156
#define LOW_Y 190

static void scope_take(void)             /* the voice's last 240 points, auto-scaled: always the shape */
{
    uint32_t i, now = plat_ms();
    float peak = 0.0f, g;
    if (!fpl_scope_ready || now - ui.scope_ms < 50u)
        return;
    ui.scope_ms = now;
    for (i = 0; i < 240u; i++) {
        float v = fpl_scope[i];
        if (v < 0.0f)
            v = -v;
        if (v > peak)
            peak = v;
    }
    g = peak > 0.002f ? 0.95f / peak : 0.0f;
    for (i = 0; i < 224u; i++) {
        int y = (int)(fpl_scope[i * 240u / 224u] * g * 40.0f);
        ui.scope[i] = (int8_t)(y > 41 ? 41 : y < -41 ? -41 : y);
    }
    ui.scope_rev++;
    fpl_scope_ready = 0;
}

static void header(void)
{
    char t[24];
    uint32_t i, bpm = tempo_now();
    int32_t x;
    cv_begin(240, 32, C_BLACK);
    slot_text(slot, t);
    x = cv_text(6, 1, &FONT_B, t, D_ACC);
    x = cv_text(x + 6, 1, &FONT_B, ed_name, D_INK);
    if (ui.dirty)
        cv_text(x + 2, 1, &FONT_B, "*", D_ALERT);
    cv_text(6, 19, &FONT_XS, PAGE[ui.page].name, D_GRAY);
    for (i = 0; i < NPAGES - 1u; i++)
        cv_rect(86 + (int32_t)i * 7, 22, 5, 5, i == ui.page ? D_ACC : D_DIM);
    int_text((int32_t)bpm, t);
    text_cat(t, ext_on ? " EXT" : " BPM");
    cv_text(236 - text_w(&FONT_XS, t), 19, &FONT_XS, t, running ? D_ALERT : ext_on ? D_INK : D_GRAY);
    cv_rect(0, 31, 240, 1, D_CELL);
    cv_blit(0, 0);
}

static void bar(int32_t x, int32_t y, int32_t w, int32_t h, int32_t v, int32_t lo, int32_t hi, uint16_t c)
{
    int32_t f = hi > lo ? (v - lo) * w / (hi - lo) : 0;
    f = f < 0 ? 0 : f > w ? w : f;
    cv_rect(x, y, f, h, c);
    cv_rect(x + f, y, w - f, h, D_CELL);
}

static void page_home(void)
{
    char t[16];
    uint32_t i;
    int32_t prev = 0;
    cv_text(8, 2, &FONT_M, fpl_engine_name((unsigned)val[PR_ENGINE]), D_ACC);
    for (i = 0; i < 224u; i++) {         /* the scope */
        int32_t y = 92 - ui.scope[i], a = i ? prev : y, lo = a < y ? a : y, hi = a < y ? y : a;
        cv_rect(8 + (int32_t)i, lo, 1, hi - lo + 1, D_ACC);
        prev = y;
    }
    cv_rect(8, 92, 224, 1, D_CELL);
    bar(8, 142, 160, 6, (int32_t)(fpl_env_view * 100.0f), 0, 100, D_ACC2);   /* the amp envelope */
    if (nheld) {
        note_text((int)(fpl_note_view + 0.5f), t);
        cv_text(232 - text_w(&FONT_B, t), 132, &FONT_B, t, D_INK);
    }
    text_cpy(t, "OCT ");
    signed_text(octave, t + 4);
    cv_text(232 - text_w(&FONT_XS, t), 6, &FONT_XS, t, D_GRAY);
}

static void page_env(int a, int d, int s, int r, int lpg)   /* the envelope's shape */
{
    int32_t x0 = 8, y0 = 120, h = 100, w_a = 4 + val[a] * 50 / 127, w_d = 4 + val[d] * 50 / 127, w_s = 40,
            w_r = 4 + val[r] * 50 / 127, ys = y0 - val[s] * h / 127, x, i;
    uint16_t c = lpg ? D_ACC2 : D_ACC;
    for (i = 0; i < w_a; i++)
        cv_rect(x0 + i, y0 - i * h / w_a, 1, i * h / w_a + 1, c);
    x = x0 + w_a;
    for (i = 0; i < w_d; i++) {
        int32_t y = y0 - h + (ys - (y0 - h)) * i / w_d;
        cv_rect(x + i, y, 1, y0 - y + 1, c);
    }
    x += w_d;
    cv_rect(x, ys, w_s, y0 - ys + 1, c);
    x += w_s;
    for (i = 0; i < w_r; i++) {
        int32_t y = ys + (y0 - ys) * i / w_r;
        cv_rect(x + i, y, 1, y0 - y + 1, c);
    }
    cv_rect(x0, y0 + 1, 224, 1, D_DIM);
    if (lpg)
        cv_text(8, 132, &FONT_XS, "LPG: TONE AND LEVEL CLOSE TOGETHER", D_GRAY);
}

static void page_filter(void)            /* an idea of the response: the type, cutoff and peak */
{
    int32_t i, xc = 8 + val[PR_CUTOFF] * 220 / 127, peak = val[PR_RES] * 50 / 127, t = val[PR_FTYPE];
    for (i = 0; i < 224; i++) {
        int32_t x = 8 + i, d = x - xc, ad = d < 0 ? -d : d, y;
        if (t == FPL_LP)
            y = d <= 0 ? 0 : d * 2;
        else if (t == FPL_HP)
            y = d >= 0 ? 0 : -d * 2;
        else
            y = ad * 2;
        if (ad < 14)
            y -= peak * (14 - ad) / 14;
        y += 70;
        if (y < 10)
            y = 10;
        if (y < 130)
            cv_rect(x, y, 1, 130 - y, D_ACC);
    }
    cv_rect(xc, 4, 1, 126, D_ACC2);
    cv_text(8, 136, &FONT_XS, "SEL HELD: ENV AMOUNT, VELOCITY", D_DIM);
}

static void page_list(void)              /* the page's parameters, both rows */
{
    const page_t *pg = &PAGE[ui.page];
    uint32_t i, shift_row = 0;
    int32_t y = 4;
    for (i = 0; i < 8u; i++) {
        int p = i < 4u ? pg->k[i] : pg->s[i - 4u];
        char t[16];
        if (p < 0)
            continue;
        if (i >= 4u)
            shift_row = 1;
        param_text(p, t);
        cv_text(8, y, &FONT_XS, PARAM[p].label, i < 4u ? D_INK : D_GRAY);
        cv_text(84, y, &FONT_XS, t, i < 4u ? D_ACC : D_ACC2);
        bar(150, y + 4, 82, 5, val[p], PARAM[p].lo, PARAM[p].hi, i < 4u ? D_ACC : D_ACC2);
        y += 18;
    }
    if (ui.page == PG_GLOBAL || ui.page == PG_MIDI) {
        char t[32], n[8];
        text_cpy(t, "SOUND CPU ");
        int_text(cpu_now, n);
        text_cat(t, n);
        text_cat(t, "%  PEAK ");
        int_text(cpu_peak, n);
        text_cat(t, n);
        text_cat(t, "%");
        cv_text(8, 100, &FONT_XS, t, cpu_peak >= 80u ? D_ALERT : D_GRAY);
        cv_text(8, 136, &FONT_XS, "KEPT WHEN YOU LEAVE THESE PAGES", D_DIM);
    }
    else if (shift_row)
        cv_text(8, 136, &FONT_XS, "SEL HELD: THE SECOND ROW (GREY)", D_DIM);
}

static float lfo_shape_at(int shape, float p)   /* the screen's: one cycle of the shape (S&H, DRIFT: a pattern) */
{
    static const float SH[8] = {0.6f, -0.3f, 0.9f, -0.8f, 0.1f, -0.5f, 0.4f, -0.1f};
    float x = p < 0.5f ? p * 4.0f - 1.0f : 3.0f - p * 4.0f;
    switch (shape) {
    case LS_SINE: return x * (1.5f - 0.5f * x * x);
    case LS_TRI: return x;
    case LS_SAW: return 1.0f - p * 2.0f;
    case LS_SQUARE: return p < 0.5f ? 1.0f : -1.0f;
    case LS_SH: return SH[(int)(p * 8.0f) & 7];
    default: {
        int i = (int)(p * 8.0f) & 7;
        float t = p * 8.0f - (float)(int)(p * 8.0f);
        t = t * t * (3.0f - 2.0f * t);
        return SH[i] + (SH[(i + 1) & 7] - SH[i]) * t;
    }
    }
}

static void page_lfo(void)
{
    int32_t i, prev = 0, shape = val[PR_LSHAPE], px = 8 + (int32_t)(lfo_phase_view * 223.0f);
    char t[24];
    for (i = 0; i < 224; i++) {          /* one cycle, and where the LFO is in it */
        int32_t y = 60 - (int32_t)(lfo_shape_at(shape, (float)i / 224.0f) * 44.0f), a = i ? prev : y,
                lo = a < y ? a : y, hi = a < y ? y : a;
        cv_rect(8 + i, lo, 1, hi - lo + 1, D_ACC);
        prev = y;
    }
    cv_rect(8, 60, 224, 1, D_CELL);
    cv_rect(px - 2, 58 - (int32_t)(lfo_view * 44.0f), 5, 5, D_ALERT);
    text_cpy(t, val[PR_LSYNC] ? "SYNCED TO THE TEMPO" : "FREE RATE");
    cv_text(8, 112, &FONT_XS, t, D_GRAY);
    cv_text(8, 130, &FONT_XS, val[PR_LRETRIG] ? "RESTARTS AT EACH NEW NOTE" : "RUNS ON ITS OWN", D_GRAY);
}

/* MATRIX, as a grid: the sources down, the destinations across (ASSIGN: any of the others), each slot's amount in its
 * cell: a square as big as the amount, yellow up, red down; the slot K2..K4 set outlined, and spelled out below */
static const uint8_t GRID_ROW[NMS] = {0, 0, 1, 3, 4, 5, 6, 7, 2};    /* by source: LFO, MOD ENV, CYC ENV, VEL, ... */
static const char *const GRID_SRC[8] = {"LFO", "MENV", "CYC", "VEL", "PRES", "WHL", "KEY", "RND"};
static const char *const GRID_DST[9] = {"PIT", "HAR", "TIM", "MOR", "CUT", "RES", "LVL", "RAT", "ASN"};
#define GRID_X 38
#define GRID_Y 14
#define GRID_W 22
#define GRID_H 12

static void page_matrix(void)
{
    int32_t r, c, i;
    char t[32], n[8];
    for (c = 0; c < 9; c++)
        cv_text(GRID_X + c * GRID_W + (GRID_W - text_w(&FONT_T, GRID_DST[c])) / 2, 0, &FONT_T, GRID_DST[c],
                c == 8 ? D_ACC2 : D_GRAY);
    for (r = 0; r < 8; r++) {
        cv_text(4, GRID_Y + r * GRID_H, &FONT_T, GRID_SRC[r], D_GRAY);
        for (c = 0; c < 9; c++)
            cv_rect(GRID_X + c * GRID_W + 1, GRID_Y + r * GRID_H + 1, GRID_W - 2, GRID_H - 2, D_CELL);
    }
    for (i = 0; i < NSLOT_MOD; i++) {    /* the routes */
        int s = val[PR_M1S + 3 * i], d = val[PR_M1D + 3 * i], a = val[PR_M1A + 3 * i];
        int32_t x, y, w, h;
        if (s == MS_OFF)
            continue;
        r = GRID_ROW[s % NMS];
        c = d < NMD ? d : 8;
        x = GRID_X + c * GRID_W;
        y = GRID_Y + r * GRID_H;
        w = 4 + (a < 0 ? -a : a) * (GRID_W - 8) / 63;
        h = 2 + (a < 0 ? -a : a) * (GRID_H - 4) / 63;
        if ((uint32_t)i == ui.mslot) {
            cv_rect(x, y, GRID_W, 1, D_ACC2);
            cv_rect(x, y + GRID_H - 1, GRID_W, 1, D_ACC2);
            cv_rect(x, y, 1, GRID_H, D_ACC2);
            cv_rect(x + GRID_W - 1, y, 1, GRID_H, D_ACC2);
        }
        if (a)
            cv_rect(x + (GRID_W - w) / 2, y + (GRID_H - h) / 2, w, h, a > 0 ? D_ACC : D_ALERT);
    }
    for (i = 0; i < NSLOT_MOD; i++) {    /* the slots: which is which, the one being set in orange */
        int s = val[PR_M1S + 3 * i];
        n[0] = (char)('1' + i);
        n[1] = 0;
        cv_rect(8 + i * 20, 116, 16, 16, (uint32_t)i == ui.mslot ? D_ACC2 : s == MS_OFF ? D_CELL : D_DIM);
        cv_text(13 + i * 20, 117, &FONT_XS, n, (uint32_t)i == ui.mslot ? C_BLACK : D_INK);
    }
    {
        int s = val[PR_M1S + 3 * ui.mslot], d = val[PR_M1D + 3 * ui.mslot], a = val[PR_M1A + 3 * ui.mslot];
        if (s == MS_OFF)
            text_cpy(t, "OFF");
        else {
            text_cpy(t, MSRC_NAME[s % NMS]);
            text_cat(t, " > ");
            text_cat(t, d < NMD ? MDST_NAME[d] : MODP[(d - NMD) % NMODP].name);
            text_cat(t, " ");
            signed_text(a, n);
            text_cat(t, n);
        }
        cv_text(94, 117, &FONT_XS, t, s == MS_OFF ? D_DIM : D_ACC);
    }
    cv_text(8, 138, &FONT_T, "K1 SLOT  K2 SOURCE  K3 DEST  K4 AMOUNT", D_DIM);
}

static void page_cyc(void)               /* the cycling envelope's shape, and where it is */
{
    int32_t x0 = 8, y0 = 100, h = 90, wr = 6 + val[PR_CRISE] * 60 / 127, wh = val[PR_CHOLD] ? 4 + val[PR_CHOLD] * 40 / 127 : 0,
            wf = 6 + val[PR_CFALL] * 60 / 127, i, x, reps = val[PR_CMODE] == CM_ENV ? 1 : 2;
    int k;
    x = x0;
    for (k = 0; k < reps; k++) {
        uint16_t c = k ? D_DIM : D_ACC;
        for (i = 0; i < wr; i++)
            cv_rect(x + i, y0 - i * h / wr, 1, i * h / wr + 1, c);
        x += wr;
        if (wh)
            cv_rect(x, y0 - h, wh, h + 1, c);
        x += wh;
        for (i = 0; i < wf; i++)
            cv_rect(x + i, y0 - h + i * h / wf, 1, h - i * h / wf + 1, c);
        x += wf;
    }
    cv_rect(x0, y0 + 1, 224, 1, D_DIM);
    bar(8, 110, 160, 6, (int32_t)(cyc_view * 100.0f), 0, 100, D_ACC2);
    cv_text(8, 124, &FONT_XS,
            val[PR_CMODE] == CM_ENV    ? "ENV: ONCE AT EACH NOTE"
            : val[PR_CMODE] == CM_LOOP ? "LOOP: FROM EACH NOTE, ON REPEAT"
                                       : "RUN: ON REPEAT, NOTES ASIDE",
            D_GRAY);
    cv_text(8, 138, &FONT_XS, "A MATRIX SOURCE: CYC ENV", D_DIM);
}

static void page_save(void)
{
    char t[24], n[NAME_LEN + 2];
    uint32_t i, ended = 0;
    cv_text(8, 4, &FONT_XS, "SAVE TO", D_GRAY);
    slot_text(ui.target, t);
    cv_text(8, 18, &FONT_M, t, D_ACC);
    preset_get(&bank[ui.target], 0, n);
    cv_text(80, 30, &FONT_XS, ui.target == slot ? "THIS PRESET" : n, D_GRAY);
    for (i = 0; i < NAME_LEN; i++) {     /* the name, a cell a character */
        int32_t x = 6 + (int32_t)i * 19;
        char c[2] = {' ', 0};
        if (!ed_name[i])
            ended = 1;
        if (!ended)
            c[0] = ed_name[i];
        cv_rect(x, 70, 18, 26, i == ui.cursor ? D_ACC2 : D_CELL);
        cv_text(x + 3, 72, &FONT_B, c, i == ui.cursor ? C_BLACK : D_INK);
    }
    cv_text(8, 110, &FONT_T, "PRESET: SLOT   K1: MOVE   K2: LETTER", D_GRAY);
    cv_text(8, 128, &FONT_XS, "SAVE: SAVE IT   HOME: CANCEL", D_ACC);
}

static uint32_t mid_sig(void)
{
    int16_t v[NPARAM];
    uint32_t h = 2166136261u ^ ui.page, i;
    for (i = 0; i < NPARAM; i++)
        v[i] = val[i];
    h = sig_mix(h, v, sizeof v);
    if (ui.page == PG_GLOBAL || ui.page == PG_MIDI) {
        uint8_t c[2] = {cpu_now, cpu_peak};
        h = sig_mix(h, c, 2);
    }
    if (ui.page == PG_HOME) {
        int32_t lv = (int32_t)(fpl_env_view * 100.0f), n = nheld ? (int32_t)(fpl_note_view + 0.5f) : -1;
        h = sig_mix(h, &ui.scope_rev, sizeof ui.scope_rev);
        h = sig_mix(h, &lv, sizeof lv);
        h = sig_mix(h, &n, sizeof n);
        h = sig_mix(h, &octave, 1);
    } else if (ui.page == PG_LFO) {
        int32_t lv = (int32_t)(lfo_view * 40.0f), lp = (int32_t)(lfo_phase_view * 100.0f);
        h = sig_mix(h, &lv, sizeof lv);
        h = sig_mix(h, &lp, sizeof lp);
    } else if (ui.page == PG_MATRIX) {
        h = sig_mix(h, &ui.mslot, 1);
    } else if (ui.page == PG_CYC) {
        int32_t cv = (int32_t)(cyc_view * 100.0f);
        h = sig_mix(h, &cv, sizeof cv);
    } else if (ui.page == PG_SAVE) {
        h = sig_mix(h, ed_name, sizeof ed_name);
        h = sig_mix(h, &ui.target, 1);
        h = sig_mix(h, &ui.cursor, 1);
    }
    return h;
}

static void middle(void)
{
    cv_begin(240, MID_H, C_BLACK);
    switch (ui.page) {
    case PG_HOME: page_home(); break;
    case PG_AMP: page_env(PR_AA, PR_AD, PR_AS, PR_AR, val[PR_AMODE] == FPL_AMP_LPG); break;
    case PG_MOD: page_env(PR_MA, PR_MD, PR_MS, PR_MR, 0); break;
    case PG_FILTER: page_filter(); break;
    case PG_SAVE: page_save(); break;
    case PG_LFO: page_lfo(); break;
    case PG_MATRIX: page_matrix(); break;
    case PG_CYC: page_cyc(); break;
    default: page_list(); break;
    }
    cv_blit(0, MID_Y);
}

static void lower(int msg)
{
    uint32_t k;
    cv_begin(240, 50, C_BLACK);
    for (k = 0; k < 4u; k++) {
        int32_t x = (int32_t)k * 60;
        int p = knob_param(k);
        uint16_t c = ui.shift ? D_ACC2 : D_ACC;
        char t[16];
        if (ui.page == PG_SAVE) {
            static const char *const L[4] = {"CURSOR", "LETTER", "", ""};
            if (L[k][0]) {
                cv_rect(x + 2, 2, 56, 2, D_ACC);
                cv_text(x + 4, 6, &FONT_T, L[k], D_GRAY);
            }
            continue;
        }
        if (ui.page == PG_MATRIX && k == 0u && !ui.shift) {
            t[0] = (char)('1' + ui.mslot);
            t[1] = 0;
            cv_rect(x + 2, 2, 56, 2, D_ACC);
            cv_text(x + 4, 6, &FONT_T, "SLOT", D_GRAY);
            cv_text(x + 4, 19, &FONT_B, t, D_ACC);
            continue;
        }
        if (p < 0) {
            cv_rect(x + 2, 2, 56, 2, D_CELL);
            continue;
        }
        param_text(p, t);
        cv_rect(x + 2, 2, 56, 2, c);
        cv_text(x + 4, 6, &FONT_T, PARAM[p].label, D_GRAY);
        cv_text(x + 4, 19, text_w(&FONT_B, t) > 54 ? &FONT_T : &FONT_B, t, c);
    }
    if (msg) {
        int32_t x = cv_text(6, 38, &FONT_T, ui.msg[0], D_ACC);
        cv_text(x + 6, 38, &FONT_T, ui.msg[1], D_INK);
    } else {
        cv_text(6, 38, &FONT_T, ui.shift ? "SEL: SECOND ROW" : "PRESET BROWSE  ALGO ENGINE", D_DIM);
        cv_text(236 - text_w(&FONT_T, "DEVIANT"), 38, &FONT_T, "DEVIANT", D_GRAY);
    }
    cv_blit(0, LOW_Y);
}

static void section_colours(void)
{
    switch (ui.page) {
    case PG_HOME:
    case PG_OSC: acc1 = RGB(200, 240, 60), acc2 = RGB(128, 168, 38); break;                 /* sound: acid lime */
    case PG_FILTER:
    case PG_AMP:
    case PG_MOD: acc1 = RGB(255, 166, 43), acc2 = RGB(192, 112, 24); break;                 /* shape: amber */
    case PG_LFO:
    case PG_MATRIX:
    case PG_CYC: acc1 = RGB(52, 210, 240), acc2 = RGB(30, 136, 166); break;                 /* modulation: cyan */
    case PG_REVERB:
    case PG_DELAY: acc1 = RGB(185, 140, 255), acc2 = RGB(120, 88, 176); break;              /* effects: violet */
    default: acc1 = RGB(237, 234, 224), acc2 = RGB(150, 148, 140); break;                   /* settings: ink */
    }
}

static void draw(void)
{
    section_colours();
    uint32_t now = plat_ms(), s[3], bpm = tempo_now(), i;
    int msg = ui.msg_until && now < ui.msg_until;
    int16_t v[NPARAM];
    for (i = 0; i < NPARAM; i++)
        v[i] = val[i];
    if (ui.page == PG_HOME)
        scope_take();
    s[0] = sig_mix(sig_mix(2166136261u, &bpm, sizeof bpm), ed_name, sizeof ed_name) ^
           (ui.page | (uint32_t)running << 4 | (uint32_t)ext_on << 5 | (uint32_t)ui.dirty << 6 | (uint32_t)slot << 8);
    s[1] = mid_sig();
    s[2] = sig_mix(sig_mix(2166136261u ^ (uint32_t)msg ^ (uint32_t)ui.shift << 1 ^ (uint32_t)ui.page << 2 ^
                               (uint32_t)ui.mslot << 8, v, sizeof v),
                   ui.msg, msg ? sizeof ui.msg : 0);
    if (ui.redraw || s[0] != ui.sig[0])
        header();
    if (ui.redraw || s[1] != ui.sig[1])
        middle();
    if (ui.redraw || s[2] != ui.sig[2])
        lower(msg);
    ui.sig[0] = s[0];
    ui.sig[1] = s[1];
    ui.sig[2] = s[2];
    ui.redraw = 0;
}

void app_ui_init(void)
{
    if (boot_hold) {                     /* a start: the boot screen a moment longer (app_frame) */
        boot_hold = 0;
        ui.boot_until = plat_ms() + SPLASH_MS;
        ui.boot_frame = plat_ms() - 33u;
        ui.boot_frame0 = 1;
        ui.last_key = -1;
        return;
    }
    ui.boot_until = 0;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.last_key = -1;
    ui.redraw = 1;
}

void app_frame(void)
{
    uint32_t now = plat_ms();
    input();
    if (pc_pending) {                    /* a program change in */
        char t[24];
        slot_load(pc_pending - 1u);
        pc_pending = 0;
        slot_text(slot, t);
        text_cat(t, " ");
        text_cat(t, ed_name);
        app_say("PRESET", t);
    }
    ui.dirty = (uint8_t)edits_differ();
    if (ui.boot_until) {                 /* the boot screen, until its time is up or a hand on the panel (or a
                                          * program change's message): the work above goes on, the pages wait */
        if ((int32_t)(ui.boot_until - now) > 0 && !ui.btn && !ui.keys && !ui.msg_until) {
            if (now - ui.boot_frame >= 33u) {    /* about 30 frames a second */
                ui.boot_frame = now;
                splash_frame(now - (ui.boot_until - SPLASH_MS), ui.boot_frame0);
                ui.boot_frame0 = 0;
            }
            leds();
            return;
        }
        ui.boot_until = 0;
        lcd_fill(0, 0, 240, 240, C_BLACK);
        ui.redraw = 1;
    }
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw = 1;
    }
    speak();
    leds();
    draw();
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    uint32_t i;
    for (i = 0; i < NPARAM; i++)
        if (!strcmp(what, PARAM[i].id)) {
            *got = val[i];
            return 1;
        }
    if (!strcmp(what, "page"))
        *got = ui.page;
    else if (!strcmp(what, "slot"))
        *got = slot + 1;
    else if (!strcmp(what, "dirty"))
        *got = ui.dirty;
    else if (!strcmp(what, "octave"))
        *got = octave;
    else if (!strcmp(what, "tempo"))
        *got = (int)tempo_now();
    else if (!strcmp(what, "running"))
        *got = running;
    else if (!strcmp(what, "ext"))
        *got = ext_on;
    else if (!strcmp(what, "held"))
        *got = nheld;
    else if (!strcmp(what, "note"))      /* the pitch sounding, in MIDI notes (with glide and bend) */
        *got = (int)(fpl_note_view + (fpl_note_view < 0.0f ? -0.5f : 0.5f));
    else if (!strcmp(what, "env"))       /* the amp envelope, 0..1000 */
        *got = (int)(fpl_env_view * 1000.0f);
    else if (!strcmp(what, "lfo_hz"))      /* the LFO's rate, Hz x 100 */
        *got = (int)(lfo_hz_view * 100.0f + 0.5f);
    else if (!strcmp(what, "lfo_phase"))   /* 0..1000 */
        *got = (int)(lfo_phase_view * 1000.0f);
    else if (!strcmp(what, "lfo_span"))    /* how far it has swung since the last check, x 1000 (then reset) */
        *got = (int)((lfo_hi - lfo_lo) * 1000.0f), lfo_lo = 1.0f, lfo_hi = -1.0f;
    else if (!strcmp(what, "mod_pitch"))   /* the matrix's pitch offset, semitones x 100 */
        *got = (int)(mod_view[MD_PITCH] * 100.0f + (mod_view[MD_PITCH] < 0.0f ? -0.5f : 0.5f));
    else if (!strcmp(what, "mod_cutoff"))
        *got = (int)(mod_view[MD_CUTOFF] * 100.0f + (mod_view[MD_CUTOFF] < 0.0f ? -0.5f : 0.5f));
    else if (!strcmp(what, "cyc"))         /* the cycling envelope, 0..1000 */
        *got = (int)(cyc_view * 1000.0f);
    else if (!strcmp(what, "cyc_rises"))
        *got = (int)cyc_rises;
    else if (!strncmp(what, "eff_", 4)) {  /* eff_ID: a parameter with the matrix's ASSIGN offset, rounded */
        for (i = 0; i < NPR; i++)
            if (!strcmp(what + 4, PARAM[i].id)) {
                *got = (int)(eff_view[i] + (eff_view[i] < 0.0f ? -0.5f : 0.5f));
                return 1;
            }
        return 0;
    } else if (!strcmp(what, "boot"))      /* the boot screen is still up */
        *got = ui.boot_until != 0;
    else if (!strcmp(what, "mslot"))
        *got = ui.mslot + 1;
    else if (!strcmp(what, "cpu_peak"))
        *got = cpu_peak;
    else if (!strcmp(what, "vel"))
        *got = last_vel;
    else if (!strcmp(what, "pressure"))
        *got = (int)((midi_press > key_press ? midi_press : key_press) * 127.0f + 0.5f);
    else if (!strcmp(what, "name"))      /* the first two letters, as a number: 'S' * 256 + 'O' */
        *got = (uint8_t)ed_name[0] << 8 | (uint8_t)ed_name[1];
    else
        return 0;
    return 1;
}
#endif
