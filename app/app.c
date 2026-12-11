/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant: a generative Plaits voice for the M-VAVE FM-1, on fm1-base.
 *
 * Continues FM-PLAITS by @narti_live, which ran on M-VAVE's FM1 Open SDK. The sound (dsp/: the Plaits-derived
 * engines, the low pass gate, the reverb and delay, the step sequencer) and the generator (gen.c) are FM-PLAITS's;
 * this file is new: the clock and transport (FM-PLAITS borrowed M-VAVE's sequencer for them), MIDI, the controls,
 * the saved settings and the screens, on fm1-base's platform (plat.h).
 *
 * Part of the unity build (device/unity.c, host/plat_host.c), after the platform: gfx.c and announce.c are in scope.
 * The DSP units in dsp/ are compiled on their own at -O2 (fm1.toml o2). */
#include <string.h>
#include "gen.h"
#include "fpl_voice.h"
#include "fpl_audio.h"
#include "fpl_port.h"
#include "gen.c"                         /* the generator (FM-PLAITS's), in this unit: plat_ms and the app's hooks */

_Static_assert(APP_BLOCK == FPL_BLOCK, "app.h APP_BLOCK and dsp/fpl_port.h FPL_BLOCK differ");

#define DEVIANT_CREDIT "AFTER FM-PLAITS BY NARTI LIVE"
#define SR 44100u

/* ------------------------------------------------------------------ settings --- */
#define SET_MAGIC 0x44565431u            /* "DVT1": the settings record; another magic loads defaults */
typedef struct {
    uint32_t magic;
    uint16_t tempo;                      /* 30 .. 300 BPM */
    uint8_t rsv[2];
    struct gen_state g;                  /* the generator's seeds, the sound, the groove, the effects */
} settings_t;
static settings_t saved;                 /* as last saved or loaded: SAVE lights while the live state differs */

static volatile uint16_t tempo = 120;    /* BPM, the internal clock's */
static volatile uint8_t running;         /* the transport: PLAY, or MIDI Start / Stop */


/* a loaded record's values brought into range (a record from an older build, or a damaged one) */
static void gen_sanitize(struct gen_state *g)
{
    unsigned i;
    g->root %= 12u;
    g->scale = (uint8_t)clampi(g->scale, 0, GEN_SCALES - 1);
    g->density = (uint8_t)clampi(g->density, 1, 16);
    g->length = (uint8_t)clampi(g->length, 1, 16);
    g->accent = (uint8_t)clampi(g->accent, 0, 100);
    g->slide = (uint8_t)clampi(g->slide, 0, 100);
    g->spread = (uint8_t)clampi(g->spread, 0, 100);
    g->octave = (uint8_t)clampi(g->octave, 1, 5);
    g->engine = (uint8_t)clampi(g->engine, 0, FPL_ENGINES - 1);
    g->harmonics = (uint8_t)clampi(g->harmonics, 0, 100);
    g->timbre = (uint8_t)clampi(g->timbre, 0, 100);
    g->morph = (uint8_t)clampi(g->morph, 0, 100);
    g->freq = (int8_t)clampi(g->freq, -2, 2);
    g->lpg = (int8_t)clampi(g->lpg, -50, 50);
    g->mod_on = g->mod_on != 0;
    g->mod_speed = (uint8_t)clampi(g->mod_speed, 0, 100);
    g->mod_depth = (uint8_t)clampi(g->mod_depth, 0, 100);
    g->evolve = g->evolve != 0;
    g->midi_out = g->midi_out != 0;
    g->speed = (uint8_t)clampi(g->speed, 0, 4);
    g->triplet = g->triplet != 0;
    g->chance = (uint8_t)clampi(g->chance, 0, 100);
    g->rev_mix = (uint8_t)clampi(g->rev_mix, 0, 100);
    g->rev_size = (uint8_t)clampi(g->rev_size, 0, 100);
    g->rev_decay = (uint8_t)clampi(g->rev_decay, 0, 100);
    g->rev_tone = (uint8_t)clampi(g->rev_tone, 0, 100);
    g->del_mix = (uint8_t)clampi(g->del_mix, 0, 100);
    g->del_div = (uint8_t)clampi(g->del_div, 0, 5);
    g->del_fb = (uint8_t)clampi(g->del_fb, 0, 95);
    for (i = 0; i < GEN_STEPS; i++) {
        g->note_r[i] %= 100u;
        g->oct_r[i] %= 100u;
        g->acc_r[i] %= 100u;
        g->sld_r[i] %= 100u;
    }
    /* run-time state, never taken from a record */
    g->ready = 0;
    g->page = NP_SOUND;
    g->playing = g->play_step = g->flash = 0;
    g->flash_until = 0;
}

/* what SAVE keeps, from the live state: the run-time fields zeroed, so two records compare equal when the music does */
static void settings_take(settings_t *s)
{
    memset(s, 0, sizeof *s);
    s->magic = SET_MAGIC;
    s->tempo = tempo;
    s->g = gen;
    s->g.ready = 0;
    s->g.page = NP_SOUND;
    s->g.playing = s->g.play_step = s->g.flash = 0;
    s->g.flash_until = 0;
    memcpy(s->g.live, &s->g.harmonics, 3);   /* (the LFO's wander is not the music) */
}

static int settings_dirty(void)
{
    settings_t now;
    settings_take(&now);
    return memcmp(&now, &saved, sizeof now) != 0;
}

/* the saved settings, or the defaults with a new melody when there are none or they are another firmware's */
static void settings_load(void)
{
    settings_t s;
    if (plat_store_load(OBJ_SETTINGS, &s, sizeof s) == (int)sizeof s && s.magic == SET_MAGIC) {
        gen_sanitize(&s.g);
        tempo = (uint16_t)clampi(s.tempo, 30, 300);
        gen = s.g;
        gen_start(0);
    } else {
        gen_defaults();
        tempo = 120;
        gen_start(1);
    }
    settings_take(&saved);
}

static void settings_save(void)
{
    settings_t s;
    settings_take(&s);
    if (plat_store_save(OBJ_SETTINGS, &s, sizeof s) == 0) {
        saved = s;
        app_say("SAVED", "");
    } else {
        app_say("SAVE", "FAILED");
    }
}

/* ------------------------------------------------------------- the clock --- */
/* The step sequencer (dsp/fpl_seq.c) wants a tick on every 1/16 and places slower divisions and triplets between
 * them itself. The ticks come from the internal clock (tempo), or from MIDI clock in (6 pulses a 1/16) while a
 * sender's clock is arriving; MIDI Start / Stop / Continue drive the transport either way. */
static volatile uint32_t frames;         /* the audio's frames since boot: the time base, and entropy */
static float clk_acc;                    /* the internal clock's frames since its last 1/16 */
static float pulse_acc;                  /* and since its last MIDI clock pulse out (24 a quarter) */
static uint32_t ext_last;                /* frames at the last MIDI clock pulse in */
static uint32_t ext_period;              /* frames between pulses in, smoothed (the sender's tempo) */
static uint8_t ext_pulses;               /* pulses in since the last 1/16 */
static volatile uint8_t ext_on;          /* a sender's clock is arriving: it, not the tempo, ticks the sequencer */
static uint8_t was_running;
static uint8_t ext_tick;                 /* a 1/16 from MIDI clock in, for the next block */

uint32_t gen_entropy(void) { return frames * 2246822519u ^ (uint32_t)clk_acc; }

#define MIDI_TO (TO_USB | TO_BLE)
static void midi_rt_out(uint32_t status) { plat_midi_send(0x0Fu | status << 8, MIDI_TO); }

/* dsp/fpl_seq.c: the melody on MIDI channel 1 (audio context); velocity 0 = note off */
void fpl_midi_emit(unsigned note, unsigned velocity)
{
    if (velocity)
        plat_midi_send(0x09u | 0x90u << 8 | (note & 0x7Fu) << 16 | (velocity & 0x7Fu) << 24, MIDI_TO);
    else
        plat_midi_send(0x08u | 0x80u << 8 | (note & 0x7Fu) << 16, MIDI_TO);
}

static void midi_in(void)                /* audio interrupt: clock and transport in */
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu;
        if (st == 0xF8u) {               /* a clock pulse: 6 make a 1/16 */
            uint32_t d = frames - ext_last;
            if (ext_on && d > 64u && d < SR)
                ext_period = ext_period ? (ext_period * 7u + d) / 8u : d;
            ext_last = frames;
            ext_on = 1;
            if (running && ++ext_pulses >= 6u) {
                ext_pulses = 0;
                ext_tick = 1;
            }
        } else if (st == 0xFAu) {        /* Start: from the top */
            ext_pulses = 0;
            running = 0;                 /* (the sequencer restarts at its next block: fpl_seq.c started) */
            fpl_seq.running = 0;
            fpl_seq_block();
            running = 1;
            ext_tick = 1;
        } else if (st == 0xFBu) {        /* Continue */
            running = 1;
        } else if (st == 0xFCu) {        /* Stop */
            running = 0;
        }
    }
    if (ext_on && frames - ext_last > SR / 2u) {   /* the sender's clock stopped: the internal clock again */
        ext_on = 0;
        ext_period = 0;
    }
}

/* one block's clock: a 1/16 for the sequencer when one falls in it, MIDI clock out while MIDI OUT is on */
static void clock_block(uint32_t n)
{
    uint32_t bpm = tempo;
    float tick_frames = (float)SR * 60.0f / ((float)bpm * 4.0f);
    int tick = 0;
    if (ext_on) {
        tick = ext_tick;
        ext_tick = 0;
        clk_acc = 0.0f;
    } else if (running) {
        clk_acc += (float)n;
        if (clk_acc >= tick_frames) {
            clk_acc -= tick_frames;
            if (clk_acc > tick_frames)   /* (the tempo was turned far down: no burst of ticks) */
                clk_acc = 0.0f;
            tick = 1;
        }
    } else {
        clk_acc = tick_frames;           /* stopped: the first block after PLAY ticks at once */
    }
    if (fpl_midi_out && !ext_on) {
        if (running) {
            pulse_acc += (float)n;
            while (pulse_acc >= tick_frames / 6.0f) {
                pulse_acc -= tick_frames / 6.0f;
                midi_rt_out(0xF8u);
            }
        } else {
            pulse_acc = tick_frames / 6.0f;
        }
    }
    if (running != was_running) {
        if (fpl_midi_out && !ext_on)
            midi_rt_out(running ? 0xFAu : 0xFCu);
        was_running = running;
    }
    if (tick)
        fpl_clock_tick();
}

/* the tempo shown: the sender's while its clock runs */
static uint32_t tempo_now(void)
{
    uint32_t p = ext_period;
    if (ext_on)
        return p ? (SR * 60u + p * 12u) / (p * 24u) : 0;
    return tempo;
}

/* ------------------------------------------------------------- the sound --- */
static int32_t block[2 * FPL_BLOCK];
static float gain_now;

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t at, i;
    float gain = (float)master_q12 / 4096.0f;   /* MASTER, read once a block */
    midi_in();
    for (at = 0; at < n; at += FPL_BLOCK) {
        uint32_t m = n - at < FPL_BLOCK ? n - at : FPL_BLOCK;
        fpl_seq.running = running;
        clock_block(m);
        fpl_seq_block();
        memset(block, 0, sizeof block);
        fpl_render_add(block);
        for (i = 0; i < m; i++) {
            gain_now += (gain - gain_now) * 0.004f;    /* ~5 ms: turning MASTER does not click */
            lr[2 * (at + i)] = (int32_t)((float)block[2 * i] * gain_now);
            lr[2 * (at + i) + 1] = (int32_t)((float)block[2 * i + 1] * gain_now);
        }
        frames += m;
    }
}

void app_panic(void)
{
    running = 0;
    fpl.active = 0;
}

void app_init(void)
{
    fpl_voice_init();
    settings_load();
}

/* ------------------------------------------------------------------- UI --- */
/* Black screen, white / yellow / orange / red: FM-PLAITS's colours. */
#define D_YELLOW RGB(255, 214, 0)
#define D_ORANGE RGB(255, 120, 0)
#define D_RED RGB(235, 28, 32)
#define D_GRAY RGB(128, 128, 128)
#define D_DIM RGB(64, 64, 64)
#define D_CELL RGB(24, 24, 24)
#define D_LANE RGB(8, 12, 8)

static struct {
    char msg[2][24];                     /* a short message in the footer */
    uint32_t msg_until;
    uint32_t btn, keys;                  /* held at the last input */
    uint32_t sig[3];                     /* what each band shows: drawn again when it changes */
    int8_t scope[224];                   /* the SOUND page's oscilloscope, scaled */
    uint32_t scope_rev, scope_ms;
    uint8_t dirty;                       /* the live state differs from the saved one: SAVE lit */
    uint8_t redraw;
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

static uint32_t text_len(const char *s)
{
    uint32_t n = 0;
    while (s[n])
        n++;
    return n;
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

static uint32_t sig_mix(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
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
    if (ann_on()) {                          /* and to a screen reader (announce.c, fm1-reader) */
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static const char *const PAGE_NAME[GEN_PAGES] = {"SOUND", "SEQ", "GROOVE", "REVERB", "DELAY", "MENU"};
static const char *const SPEED_NAME[5] = {"/16", "/8", "/4", "/2", "X1"};
static const char *const TIME_NAME[6] = {"1/16", "1/8T", "1/8", "3/16", "1/4", "1/2"};

/* the four knobs' labels and values on this page */
static void knob_texts(char lab[4][12], char val[4][12], uint16_t col[4])
{
    const uint8_t *v = gen.mod_on ? gen.live : &gen.harmonics;
    uint32_t i;
    for (i = 0; i < 4; i++) {
        text_cpy(lab[i], "-");
        text_cpy(val[i], "-");
        col[i] = D_DIM;
    }
    switch (gen.page) {
    case NP_SOUND:
        text_cpy(lab[0], "HARMONIC");
        text_cpy(lab[1], "TIMBRE");
        text_cpy(lab[2], "MORPH");
        text_cpy(lab[3], "FREQ");
        for (i = 0; i < 3; i++) {
            int_text(v[i], val[i]);
            col[i] = gen.mod_on ? D_ORANGE : D_YELLOW;
        }
        val[3][0] = 0;
        if (gen.freq > 0)
            text_cpy(val[3], "+");
        int_text(gen.freq, val[3] + text_len(val[3]));
        text_cat(val[3], " OCT");
        col[3] = C_WHITE;
        break;
    case NP_SEQ:
        text_cpy(lab[0], "ROOT");
        text_cpy(lab[1], "SCALE");
        text_cpy(lab[2], "DENSITY");
        text_cpy(lab[3], "LENGTH");
        text_cpy(val[0], gen_note_name(gen.root));
        text_cpy(val[1], gen_scale_name(gen.scale));
        int_text(gen.density, val[2]);
        int_text(gen.length, val[3]);
        col[0] = col[1] = D_YELLOW;
        col[2] = col[3] = D_ORANGE;
        break;
    case NP_GROOVE:
        text_cpy(lab[0], "SPEED");
        text_cpy(lab[1], "TRIPLET");
        text_cpy(lab[2], "CHANCE");
        text_cpy(lab[3], "SLIDE");
        text_cpy(val[0], SPEED_NAME[gen.speed % 5u]);
        text_cpy(val[1], gen.triplet ? "ON" : "OFF");
        int_text(gen.chance, val[2]);
        text_cat(val[2], "%");
        int_text(gen.slide, val[3]);
        col[0] = col[2] = D_YELLOW;
        col[1] = gen.triplet ? D_RED : D_GRAY;
        col[3] = D_ORANGE;
        break;
    case NP_REVERB:
        text_cpy(lab[0], "MIX");
        text_cpy(lab[1], "SIZE");
        text_cpy(lab[2], "DECAY");
        text_cpy(lab[3], "TONE");
        int_text(gen.rev_mix, val[0]);
        int_text(gen.rev_size, val[1]);
        if (gen.rev_decay >= 99u)
            text_cpy(val[2], "FRZ");
        else
            int_text(gen.rev_decay, val[2]);
        if (gen.rev_tone < 35u)
            text_cpy(val[3], "DARK");
        else
            int_text(gen.rev_tone, val[3]);
        col[0] = col[1] = col[2] = D_RED;
        col[3] = D_ORANGE;
        break;
    case NP_DELAY:
        text_cpy(lab[0], "MIX");
        text_cpy(lab[1], "TIME");
        text_cpy(lab[2], "FEEDBACK");
        int_text(gen.del_mix, val[0]);
        text_cpy(val[1], TIME_NAME[gen.del_div % 6u]);
        int_text(gen.del_fb, val[2]);
        col[0] = col[2] = D_ORANGE;
        col[1] = D_YELLOW;
        break;
    default:
        text_cpy(lab[0], "MIDI OUT");
        text_cpy(lab[1], "LFO SPEED");
        text_cpy(lab[2], "LFO DEPTH");
        text_cpy(val[0], gen.midi_out ? "ON" : "OFF");
        int_text(gen.mod_speed, val[1]);
        int_text(gen.mod_depth, val[2]);
        col[0] = D_YELLOW;
        col[1] = col[2] = D_ORANGE;
        break;
    }
}

/* a screen reader that has just started listening (or asks) hears the page */
static void speak(void)
{
    char t[160], lab[4][12], val[4][12], n[12];
    uint16_t col[4];
    uint32_t i;
    if (ann_on() && ann_where()) {
        knob_texts(lab, val, col);
        t[0] = 0;
        text_cat(t, APP_NAME ". ");
        text_cat(t, PAGE_NAME[gen.page % GEN_PAGES]);
        text_cat(t, ". ");
        text_cat(t, fpl_engine_name(gen.engine));
        text_cat(t, ". ");
        int_text((int32_t)tempo_now(), n);
        text_cat(t, n);
        text_cat(t, " BPM");
        for (i = 0; i < 4; i++)
            if (lab[i][0] != '-') {
                text_cat(t, ". ");
                text_cat(t, lab[i]);
                text_cat(t, " ");
                text_cat(t, val[i]);
            }
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

/* ------------------------------------------------------------- controls --- */
/* detents since the last frame, faster when turned fast (for the 0..100 values) */
static int accel(int32_t e)
{
    int32_t a = e < 0 ? -e : e;
    return (int)(a >= 4 ? e * 4 : a >= 2 ? e * 2 : e);
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), pressed = btn & ~ui.btn, down = keys & ~ui.keys, k;
    int32_t e[NE];
    char t[24];
    for (k = 0; k < NE; k++)
        e[k] = plat_enc((int)k);
    if (pressed >> B_HOME & 1u)
        gen.page = NP_SOUND;
    if (pressed >> B_SEQ & 1u)
        gen.page = (uint8_t)((gen.page + 1u) % GEN_PAGES);
    if (pressed >> B_PLAY & 1u) {
        running = !running;
        app_say(running ? "PLAY" : "STOP", ext_on ? "EXT CLOCK" : "");
    }
    if (pressed >> B_FX & 1u) {
        gen_generate();
        app_say("NEW MELODY", "");
    }
    if (pressed >> B_EDIT & 1u) {
        gen_mutate(3);
        app_say("MUTATE", "");
    }
    if (pressed >> B_REC & 1u) {
        gen_undo();
        app_say("BACK TO", "PREVIOUS");
    }
    if (pressed >> B_ENV & 1u) {
        gen_random_sound();
        app_say("RANDOM SOUND", "");
    }
    if (pressed >> B_LFO & 1u) {
        gen_mod_toggle();
        app_say("RANDOM LFO", gen.mod_on ? "ON" : "OFF");
    }
    if (pressed >> B_ARP & 1u) {
        gen_evolve_toggle();
        app_say("EVOLVE", gen.evolve ? "8 BARS" : "OFF");
    }
    if (pressed >> B_SAVE & 1u)
        settings_save();
    if (pressed >> B_OCTUP & 1u)
        gen_seq_edit(NG_OCTAVE, 1);
    if (pressed >> B_OCTDN & 1u)
        gen_seq_edit(NG_OCTAVE, -1);
    /* everywhere: SELECT tempo, PRESET engine, ALGORITHM low pass gate */
    if (e[EN_SELECT] && !ext_on) {
        tempo = (uint16_t)clampi(tempo + accel(e[EN_SELECT]), 30, 300);
        fpl_fx.tempo = tempo;
    }
    if (e[EN_PRESET]) {
        gen_engine_edit(e[EN_PRESET]);
        app_say("ENGINE", fpl_engine_name(gen.engine));
    }
    if (e[EN_ALGO])
        gen_lpg_edit(accel(e[EN_ALGO]));
    switch (gen.page) {
    case NP_SOUND:
        for (k = 0; k < 3; k++)
            if (e[EN_K1 + k])
                gen_sound_edit(NS_HARMONICS + k, accel(e[EN_K1 + k]));
        if (e[EN_K4])
            gen_sound_edit(NS_FREQ, e[EN_K4]);
        break;
    case NP_SEQ:
        if (e[EN_K1])
            gen_seq_edit(NG_ROOT, e[EN_K1]);
        if (e[EN_K2])
            gen_seq_edit(NG_SCALE, e[EN_K2]);
        if (e[EN_K3])
            gen_seq_edit(NG_DENSITY, e[EN_K3]);
        if (e[EN_K4])
            gen_seq_edit(NG_LENGTH, e[EN_K4]);
        break;
    case NP_GROOVE:
        if (e[EN_K1])
            gen_groove_edit(NQ_SPEED, e[EN_K1]);
        if (e[EN_K2])
            gen_groove_edit(NQ_TRIPLET, e[EN_K2]);
        if (e[EN_K3])
            gen_groove_edit(NQ_CHANCE, accel(e[EN_K3]));
        if (e[EN_K4])
            gen_seq_edit(NG_SLIDE, accel(e[EN_K4]));
        break;
    case NP_REVERB:
        for (k = 0; k < 4; k++)
            if (e[EN_K1 + k])
                gen_groove_edit(NQ_REV_MIX + k, accel(e[EN_K1 + k]));
        break;
    case NP_DELAY:
        if (e[EN_K1])
            gen_groove_edit(NQ_DEL_MIX, accel(e[EN_K1]));
        if (e[EN_K2])
            gen_groove_edit(NQ_DEL_TIME, e[EN_K2]);
        if (e[EN_K3])
            gen_groove_edit(NQ_DEL_FB, accel(e[EN_K3]));
        break;
    default:
        if (e[EN_K1]) {
            gen_midi_set(e[EN_K1] > 0);
            app_say("MIDI OUT", gen.midi_out ? "ON" : "OFF");
        }
        if (e[EN_K2])
            gen_mod_edit(NM_SPEED, accel(e[EN_K2]));
        if (e[EN_K3])
            gen_mod_edit(NM_DEPTH, accel(e[EN_K3]));
        break;
    }
    /* the keys: the key pressed becomes the root (key 0 is F3) */
    if (down && gen.page != NP_MENU)
        for (k = 0; k < NKEYS; k++)
            if (down >> k & 1u) {
                gen_transpose(k);
                t[0] = 0;
                text_cat(t, gen_note_name(gen.root));
                text_cat(t, " ");
                text_cat(t, gen_scale_name(gen.scale));
                app_say("ROOT", t);
                break;
            }
    ui.btn = btn;
    ui.keys = keys;
}

void app_input_only(void) { input(); }

static void leds(void)
{
    static const uint8_t WK[16] = PLAT_WHITE_KEYS;
    uint32_t b = 1u << B_SEQ, k = 0, i, len = gen.length ? gen.length : 16u;
    if (running)
        b |= 1u << B_PLAY;
    if (gen.mod_on)
        b |= 1u << B_LFO;
    if (gen.evolve)
        b |= 1u << B_ARP;
    if (gen.flash)
        b |= 1u << B_FX;
    if (ui.dirty)
        b |= 1u << B_SAVE;
    if (gen.page != NP_MENU) {           /* the white keys: the steps with notes, the playhead toggled */
        for (i = 0; i < len && i < 16u; i++)
            if (gen.on[i])
                k |= 1u << WK[i];
        if (running && fpl_seq_step >= 0)
            k ^= 1u << WK[(uint32_t)fpl_seq_step % len];
    }
    plat_glow(1);
    plat_leds(b | ui.btn, k | ui.keys);
}

/* ------------------------------------------------------------ the screen --- */
/* three bands: the header (0..31), the page (34..189), the knobs and the footer (190..239) */
#define MID_Y 34
#define MID_H 156
#define LOW_Y 190

static void scope_take(void)             /* the voice's last 240 points, auto-scaled: always the shape */
{
    uint32_t i, now = plat_ms();
    float peak = 0.0f;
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
    {
        float g = peak > 0.002f ? 0.95f / peak : 0.0f;
        for (i = 0; i < 224u; i++) {
            int y = (int)(fpl_scope[i * 240u / 224u] * g * 32.0f);
            ui.scope[i] = (int8_t)(y > 33 ? 33 : y < -33 ? -33 : y);
        }
    }
    ui.scope_rev++;
    fpl_scope_ready = 0;
}

static void header(void)
{
    char t[12];
    uint32_t i, bpm = tempo_now();
    int32_t x;
    cv_begin(240, 32, C_BLACK);
    cv_text(8, 1, &FONT_M, "DEVIANT", C_WHITE);
    for (i = 0; i < GEN_PAGES; i++)
        cv_rect(118 + (int32_t)i * 7, 9, 5, 5, i == gen.page ? D_YELLOW : D_DIM);
    if (gen.mod_on)
        cv_text(118, 17, &FONT_XS, "LFO", D_RED);
    if (gen.evolve)
        cv_text(140, 17, &FONT_XS, "EVO", D_YELLOW);
    /* the transport: a red triangle playing, a grey square stopped */
    if (running)
        for (i = 0; i < 11u; i++) {
            uint32_t w = i <= 5u ? i + 1u : 11u - i;
            cv_rect(164, 5 + (int32_t)i, (int32_t)(w * 2u > 10u ? 10u : w * 2u), 1, D_RED);
        }
    else
        cv_rect(165, 6, 9, 9, D_DIM);
    if (ext_on && !bpm)
        text_cpy(t, "EXT");
    else
        int_text((int32_t)bpm, t);
    x = 236 - text_w(&FONT_B, t);
    cv_text(x, 2, &FONT_B, t, gen.flash ? D_ORANGE : ext_on ? C_WHITE : D_YELLOW);
    cv_text(236 - text_w(&FONT_XS, ext_on ? "EXT BPM" : "BPM"), 18, &FONT_XS, ext_on ? "EXT BPM" : "BPM", D_GRAY);
    cv_rect(0, 31, 240, 1, D_CELL);
    cv_blit(0, 0);
}

/* the melody as a piano roll: yellow notes, red accents, orange slide wires, the playhead under them in white */
static void roll(int32_t y0, int32_t h)
{
    uint32_t len = gen.length ? gen.length : 16u, i, lo = 127, hi = 0, span, play;
    int32_t inner = h - 8;
    for (i = 0; i < len; i++)
        if (gen.on[i]) {
            if (gen.note[i] < lo)
                lo = gen.note[i];
            if (gen.note[i] > hi)
                hi = gen.note[i];
        }
    if (lo > hi)
        lo = hi = 60;
    if (hi - lo < 12u) {
        uint32_t pad = (12u - (hi - lo)) / 2u;
        lo = lo > pad ? lo - pad : 0;
        hi = lo + 12u;
    }
    span = hi - lo;
    for (i = 0; i < 16u; i++) {
        int32_t x = 8 + (int32_t)i * 14;
        cv_rect(x, y0, 12, h, i < len ? D_LANE : C_BLACK);
        if (!(i & 3u))
            cv_rect(x - 1, y0, 1, h, D_CELL);
    }
    for (i = 0; i < len; i++) {
        int32_t x = 8 + (int32_t)i * 14, y;
        if (!gen.on[i])
            continue;
        y = y0 + inner - (int32_t)((gen.note[i] - lo) * (uint32_t)inner / span);
        cv_rect(x, y, 12, 7, gen.acc[i] ? D_RED : D_YELLOW);
        if (gen.sld[i] && i + 1u < len) {
            int32_t ny = y0 + inner - (int32_t)((gen.note[i + 1] - lo) * (uint32_t)inner / span);
            cv_rect(x + 12, y + 3, 2, 1, D_ORANGE);
            if (ny != y)
                cv_rect(x + 13, (ny < y ? ny : y) + 3, 1, (ny > y ? ny - y : y - ny) + 1, D_ORANGE);
        }
    }
    play = running && fpl_seq_step >= 0 ? (uint32_t)fpl_seq_step % len : 255u;
    for (i = 0; i < 16u; i++) {
        int32_t x = 8 + (int32_t)i * 14;
        cv_rect(x, y0 + h + 4, 12, 5, i >= len ? C_BLACK : gen.on[i] ? (gen.acc[i] ? D_RED : D_ORANGE) : D_CELL);
        cv_rect(x, y0 + h + 10, 12, 2, i == play ? C_WHITE : C_BLACK);
    }
}

static void bar(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t v, uint32_t max, uint16_t c)
{
    int32_t f = max ? (int32_t)(v * (uint32_t)w / max) : 0;
    if (f > w)
        f = w;
    cv_rect(x, y, f, h, c);
    cv_rect(x + f, y, w - f, h, D_CELL);
}

static void page_sound(void)
{
    char t[24];
    uint32_t x;
    int32_t prev, lpg = gen.lpg, attack, decay;
    int_text(gen.engine + 1, t);
    text_cat(t, "/16");
    cv_text(8, 0, &FONT_XS, t, D_GRAY);
    cv_text(8, 12, &FONT_L, fpl_engine_name(gen.engine), D_YELLOW);
    /* the oscilloscope */
    cv_rect(8, 77, 224, 1, D_CELL);
    prev = ui.scope[0];
    for (x = 0; x < 224u; x++) {
        int32_t y = ui.scope[x], a = prev < y ? prev : y, b = prev < y ? y : prev;
        cv_rect(8 + (int32_t)x, 77 - b, 1, b - a + 1, C_WHITE);
        prev = y;
    }
    /* the low pass gate's shape: the attack ramp in red, the decay in orange */
    attack = lpg < 0 ? 4 - lpg : 2;
    decay = lpg >= 0 ? 10 + lpg * 90 / 50 : 30 - lpg * 20 / 50;
    cv_rect(8, 152, 112, 1, D_DIM);
    for (x = 0; x < 112u; x++) {
        int32_t lv, d = (int32_t)x - attack;
        if ((int32_t)x < attack)
            lv = 30 * (int32_t)x / attack;
        else
            lv = d >= decay * 3 ? 0 : 30 * (decay * 3 - d) * (decay * 3 - d) / (decay * decay * 9);
        if (lv)
            cv_rect(8 + (int32_t)x, 152 - lv, 1, lv, (int32_t)x < attack ? D_RED : D_ORANGE);
    }
    cv_text(130, 118, &FONT_XS, "LPG", C_WHITE);
    t[0] = 0;
    if (lpg > 2) {
        text_cpy(t, "DECAY +");
        int_text(lpg, t + text_len(t));
    } else if (lpg < -2) {
        text_cpy(t, "ATTACK +");
        int_text(-lpg, t + text_len(t));
    } else {
        text_cpy(t, "PLUCK");
    }
    cv_text(130, 131, &FONT_XS, t, D_YELLOW);
    {
        uint32_t lv = (uint32_t)(fpl_env_view * 100.0f);
        bar(130, 147, 100, 5, lv > 100u ? 100u : lv, 100, D_RED);
    }
}

static void page_seq(void)
{
    char t[40];
    uint32_t i, len = gen.length ? gen.length : 16u, notes = 0;
    for (i = 0; i < len; i++)
        notes += gen.on[i];
    text_cpy(t, gen_note_name(gen.root));
    text_cat(t, " ");
    text_cat(t, gen_scale_name(gen.scale));
    text_cat(t, "  OCT ");
    int_text(gen.octave, t + text_len(t));
    text_cat(t, "  ");
    int_text((int32_t)notes, t + text_len(t));
    text_cat(t, " NOTES");
    cv_text(8, 2, &FONT_XS, t, C_WHITE);
    roll(18, 122);
}

static void page_groove(void)
{
    char t[16];
    cv_text(8, 4, &FONT_XS, "SPEED", D_GRAY);
    cv_text(8, 16, &FONT_L, SPEED_NAME[gen.speed % 5u], D_YELLOW);
    cv_rect(84, 16, 26, 26, gen.triplet ? D_RED : D_CELL);
    cv_text(91, 21, &FONT_B, "3", C_WHITE);
    cv_text(116, 24, &FONT_XS, gen.triplet ? "TRIPLET" : "STRAIGHT", gen.triplet ? D_RED : D_DIM);
    text_cpy(t, "CHANCE ");
    int_text(gen.chance, t + text_len(t));
    text_cat(t, "%");
    cv_text(170, 4, &FONT_XS, t, C_WHITE);
    bar(170, 18, 62, 6, gen.chance, 100, D_YELLOW);
    roll(50, 90);
}

static void page_reverb(void)
{
    uint32_t x, start = 2u + gen.rev_size / 8u, freeze = gen.rev_decay >= 99u;
    float level = 0.15f + 0.85f * (float)gen.rev_mix * 0.01f, decay_px = 6.0f * (float)(1u << (gen.rev_decay / 15u));
    float k = 1.0f - 1.0f / (decay_px + 1.0f);
    cv_text(8, 2, &FONT_B, "REVERB", D_RED);
    cv_text(80, 6, &FONT_XS, "BLACK HOLE", D_GRAY);
    if (freeze)
        cv_text(182, 6, &FONT_XS, "FREEZE", D_RED);
    /* the tail: the pre-delay from SIZE, the length from DECAY, the height from MIX */
    cv_rect(8, 26, 224, 126, D_LANE);
    for (x = start; x < 224u; x += 3u) {
        int32_t h = (int32_t)(level * 118.0f);
        uint16_t c = x < 40u ? D_RED : x < 120u ? D_ORANGE : D_YELLOW;
        if (h < 1)
            break;
        if (gen.rev_tone < 35u && x > 40u)
            c = D_RED;
        cv_rect(8 + (int32_t)x, 150 - h, 2, h, c);
        if (!freeze)
            level *= k * k * k;
    }
}

static void page_delay(void)
{
    static const uint8_t SPACING[6] = {12, 16, 22, 32, 42, 84};
    float level = 0.25f + 0.75f * (float)gen.del_mix * 0.01f, fb = (float)gen.del_fb * 0.01f;
    uint32_t step = SPACING[gen.del_div % 6u], x, n = 0;
    cv_text(8, 2, &FONT_B, "DELAY", D_ORANGE);
    cv_text(66, 6, &FONT_XS, "PING-PONG, BPM SYNC", D_GRAY);
    cv_rect(8, 26, 224, 126, D_LANE);
    cv_rect(8, 89, 224, 1, D_CELL);
    cv_rect(10, 30, 4, 58, C_WHITE);                          /* the dry note */
    for (x = 10u + step; x < 228u && level > 0.03f; x += step, n++) {
        int32_t h = (int32_t)(level * 58.0f);
        if (n & 1u)
            cv_rect((int32_t)x, 90, 4, h, D_YELLOW);         /* right */
        else
            cv_rect((int32_t)x, 89 - h, 4, h, D_ORANGE);     /* left */
        level *= fb;
    }
    cv_text(220, 28, &FONT_XS, "L", D_ORANGE);
    cv_text(220, 136, &FONT_XS, "R", D_YELLOW);
}

static void page_menu(void)
{
    cv_text(8, 6, &FONT_XS, "MIDI OUT", C_WHITE);
    cv_text(100, 6, &FONT_XS, gen.midi_out ? "ON - CH 1 + CLOCK" : "OFF", gen.midi_out ? D_YELLOW : D_GRAY);
    cv_text(8, 24, &FONT_XS, "LFO SPEED", C_WHITE);
    bar(100, 27, 130, 5, gen.mod_speed, 100, gen.mod_on ? D_RED : D_ORANGE);
    cv_text(8, 40, &FONT_XS, "LFO DEPTH", C_WHITE);
    bar(100, 43, 130, 5, gen.mod_depth, 100, gen.mod_on ? D_RED : D_ORANGE);
    cv_text(8, 60, &FONT_XS, gen.mod_on ? "LFO: RANDOM LFO IS ON" : "LFO: RANDOM LFO IS OFF", gen.mod_on ? D_RED : D_DIM);
    cv_text(8, 74, &FONT_XS, gen.evolve ? "ARP: EVOLVE EVERY 8 BARS" : "ARP: EVOLVE OFF", gen.evolve ? D_YELLOW : D_DIM);
    cv_text(8, 88, &FONT_XS, "SAVE: KEEP THIS MELODY AND SOUND", ui.dirty ? D_ORANGE : D_DIM);
    cv_text(8, 116, &FONT_B, "DEVIANT " APP_VERSION, D_YELLOW);
    cv_text(8, 136, &FONT_XS, DEVIANT_CREDIT, C_WHITE);
}

static uint32_t mid_sig(void)
{
    uint32_t h = 2166136261u ^ gen.page;
    h = sig_mix(h, &gen, sizeof gen);
    if (gen.page == NP_SOUND) {
        uint32_t lv = (uint32_t)(fpl_env_view * 25.0f);
        h = sig_mix(h, &ui.scope_rev, sizeof ui.scope_rev);
        h = sig_mix(h, &lv, sizeof lv);
    } else if (gen.page == NP_SEQ || gen.page == NP_GROOVE) {
        int32_t s = running ? fpl_seq_step : -1;
        h = sig_mix(h, &s, sizeof s);
    }
    h = sig_mix(h, &ui.dirty, 1);
    return h;
}

static void middle(void)
{
    cv_begin(240, MID_H, C_BLACK);
    switch (gen.page) {
    case NP_SOUND: page_sound(); break;
    case NP_SEQ: page_seq(); break;
    case NP_GROOVE: page_groove(); break;
    case NP_REVERB: page_reverb(); break;
    case NP_DELAY: page_delay(); break;
    default: page_menu(); break;
    }
    cv_blit(0, MID_Y);
}

static const char *const HINT[GEN_PAGES] = {"PRESET ENGINE  ALGO LPG", "FX NEW  KEYS ROOT", "K1 SPEED  K2 TRIPLET",
                                            "DECAY 100 = FREEZE", "TIME FOLLOWS THE BPM", "SEQ: NEXT PAGE"};

static void lower(int msg)
{
    char lab[4][12], val[4][12];
    uint16_t col[4];
    uint32_t i;
    knob_texts(lab, val, col);
    cv_begin(240, 50, C_BLACK);
    for (i = 0; i < 4u; i++) {
        int32_t x = (int32_t)i * 60;
        cv_rect(x + 2, 2, 56, 2, col[i]);
        cv_text(x + 4, 6, &FONT_XS, lab[i], D_GRAY);
        cv_text(x + 4, 19, &FONT_B, val[i], col[i]);
    }
    if (msg) {
        int32_t x = cv_text(6, 38, &FONT_XS, ui.msg[0], D_YELLOW);
        cv_text(x + 6, 38, &FONT_XS, ui.msg[1], C_WHITE);
    } else {
        cv_text(6, 38, &FONT_XS, HINT[gen.page % GEN_PAGES], D_DIM);
        cv_text(236 - text_w(&FONT_XS, "DEVIANT"), 38, &FONT_XS, "DEVIANT", D_GRAY);
    }
    cv_blit(0, LOW_Y);
}

static void draw(void)
{
    uint32_t now = plat_ms(), s[3], bpm = tempo_now();
    int msg = ui.msg_until && now < ui.msg_until;
    if (gen.page == NP_SOUND)
        scope_take();
    s[0] = sig_mix(2166136261u, &bpm, sizeof bpm) ^ (gen.page | (uint32_t)gen.mod_on << 4 | (uint32_t)gen.evolve << 5 |
                                                     (uint32_t)gen.flash << 6 | (uint32_t)running << 7 |
                                                     (uint32_t)ext_on << 8);
    s[1] = mid_sig();
    s[2] = sig_mix(sig_mix(2166136261u ^ (uint32_t)msg, &gen, sizeof gen), ui.msg, msg ? sizeof ui.msg : 0);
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
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    uint32_t now = plat_ms();
    input();
    gen.playing = running;
    fpl_fx.tempo = tempo_now() ? tempo_now() : tempo;
    gen_poll(now);
    ui.dirty = (uint8_t)settings_dirty();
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
    uint32_t i, n = 0;
    if (!strcmp(what, "page"))
        *got = gen.page;
    else if (!strcmp(what, "engine"))
        *got = gen.engine;
    else if (!strcmp(what, "root"))
        *got = gen.root;
    else if (!strcmp(what, "octave"))
        *got = gen.octave;
    else if (!strcmp(what, "tempo"))
        *got = (int)tempo_now();
    else if (!strcmp(what, "running"))
        *got = running;
    else if (!strcmp(what, "ext"))
        *got = ext_on;
    else if (!strcmp(what, "step"))
        *got = fpl_seq_step;
    else if (!strcmp(what, "bars"))
        *got = (int)fpl_seq_bars;
    else if (!strcmp(what, "notes")) {
        for (i = 0; i < GEN_STEPS; i++)
            n += gen.on[i];
        *got = (int)n;
    } else if (!strcmp(what, "pattern")) {   /* the melody's fingerprint: a new one differs */
        *got = (int)(sig_mix(2166136261u, gen.note, sizeof gen.note) ^ sig_mix(7u, gen.on, sizeof gen.on));
    } else if (!strcmp(what, "dirty"))
        *got = ui.dirty;
    else if (!strcmp(what, "midi"))
        *got = gen.midi_out;
    else if (!strcmp(what, "lfo"))
        *got = gen.mod_on;
    else if (!strcmp(what, "evolve"))
        *got = gen.evolve;
    else if (!strcmp(what, "harmonics"))
        *got = gen.harmonics;
    else if (!strcmp(what, "lpg"))
        *got = gen.lpg;
    else if (!strcmp(what, "rev_mix"))
        *got = gen.rev_mix;
    else
        return 0;
    return 1;
}
#endif

