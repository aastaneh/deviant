/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant's patterns (v0.4, DESIGN.md): the transport, the arpeggiator, the step sequencer and its 16 patterns, and
 * GENERATE. Part of app.c's unity build, after the notes: the audio side (transport_block, once a block from
 * app_render, and everything it calls) plays through the notes' voice_on / voice_off; the main loop's (play_sync,
 * gen_current, the recording in app.c's input) writes the patterns.
 *
 * GENERATE is FM-PLAITS's generator (by @narti_live, after the Sting Max for Live device), taken to 64 steps: every
 * step's dice are rolled once from the SEED, so DENSITY, SPREAD, SLIDE, ACCENT, the root and the scale can be turned
 * without the melody changing under them, and turning SEED back brings a pattern back. */

/* ------------------------------------------------------------ the patterns --- */
#define NPAT 16u
#define NSTEP 64u
#define ST_TIE 0x80u                     /* a step's vel: tied into the next (legato: no new attack, the glide) */
typedef struct {
    uint8_t len, rate, swing, gate;      /* steps (1..64); a step's length (SDIV); swing, gate (%) */
    uint8_t note[NSTEP];
    uint8_t vel[NSTEP];                  /* 1..127, and ST_TIE; 0: a rest */
} pattern_t;
#define PLAY_MAGIC 0x44565031u           /* "DVP1" */
#define NPL (NPARAM - PL_FIRST)
typedef struct {
    uint32_t magic;
    uint8_t cur, rsv[3];                 /* the pattern playing (0..15) */
    int16_t pl[NPL];                     /* the ARP, SEQUENCER and GENERATE values (LEN .. GATE: the pattern's) */
    pattern_t pat[NPAT];
} play_t;
_Static_assert(sizeof(play_t) <= PLAT_STORE_MAX, "the patterns fit one store object");
static play_t play;                      /* kept in OBJ_PLAY */
static uint8_t play_dirty;
static uint32_t play_changed;            /* ms */
#define CUR_PAT (&play.pat[play.cur])

static uint32_t pat_notes(const pattern_t *pt)   /* the notes in its length */
{
    uint32_t i, n = 0;
    for (i = 0; i < pt->len && i < NSTEP; i++)
        n += (pt->vel[i] & 0x7Fu) != 0;
    return n;
}

static void play_touch(void)
{
    play_dirty = 1;
    play_changed = plat_ms();
}

/* ------------------------------------------------------------- GENERATE --- */
static const uint8_t GEN_INTERVAL[12] = {7, 12, 3, 5, 10, 4, 15, 19, 2, 9, 14, 24};   /* most consonant first */

static int gen_quantize(uint32_t scale, int semis)   /* to the scale's nearest degree */
{
    int oct = semis / 12, pc = semis - oct * 12, best = 0, dist = 99;
    const uint8_t *s = GSCALE[scale % NGSCALE];
    uint32_t i;
    for (i = 1; i <= s[0]; i++) {
        int d = pc - (int)s[i], a = d < 0 ? -d : d;
        if (a < dist || (a == dist && (int)s[i] > best)) {
            dist = a;
            best = s[i];
        }
        d = pc - (int)s[i] - 12;
        a = d < 0 ? -d : d;
        if (a < dist) {
            dist = a;
            best = s[i] + 12;
        }
    }
    return oct * 12 + best;
}

/* the pattern from GENERATE's values: its length kept, its notes all new */
static void gen_render(pattern_t *pt, int root, int scale, int dens, int seed, int spread, int slide, int acc, int oct)
{
    uint8_t rank[NSTEP], nr[NSTEP], orr[NSTEP], ar[NSTEP], sr[NSTEP], on[NSTEP];
    uint32_t s = (uint32_t)seed * 2654435761u ^ 0x706C6169u, i, j, len = pt->len, count;
    if (len < 1u || len > NSTEP)
        len = 16u;
    count = ((uint32_t)dens * len + 50u) / 100u;
    for (i = 0; i < NSTEP; i++) {        /* the dice: the same for a seed, whatever the length */
        uint8_t *d[5] = {&rank[i], &nr[i], &orr[i], &ar[i], &sr[i]};
        for (j = 0; j < 5u; j++) {
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            *d[j] = (uint8_t)((s >> 8) % 100u);
        }
    }
    for (i = 0; i < len; i++) {          /* the steps that play: the COUNT best-ranked */
        uint32_t better = 0;
        for (j = 0; j < len; j++)
            better += rank[j] < rank[i] || (rank[j] == rank[i] && j < i);
        on[i] = better < count;
    }
    for (i = 0; i < NSTEP; i++) {
        int semis = 0, pitch;
        pt->note[i] = 0;
        pt->vel[i] = 0;
        if (i >= len || !on[i])
            continue;
        if (nr[i] < 30 + spread * 3 / 5) {
            int usable = 3 + spread * 9 / 100;
            semis = GEN_INTERVAL[(nr[i] * 7) % (usable > 12 ? 12 : usable)];
        }
        if (orr[i] < spread / 5)
            semis += 12;
        pitch = 12 * (oct + 1) + root + gen_quantize((uint32_t)scale, semis);
        pt->note[i] = (uint8_t)clamp(pitch, 0, 120);
        pt->vel[i] = ar[i] < acc ? 120u : 88u;
    }
    for (i = 0; i < len; i++)
        if (on[i] && on[(i + 1u) % len] && len > 1u && sr[i] < slide)
            pt->vel[i] |= ST_TIE;
}

static void gen_current(void)            /* a GENERATE knob turned: the pattern playing, rewritten */
{
    gen_render(CUR_PAT, val[PL_GROOT], val[PL_GSCALE], val[PL_GDENS], val[PL_GSEED], val[PL_GSPREAD], val[PL_GSLIDE],
               val[PL_GACC], val[PL_GOCT]);
    play_touch();
}

/* ------------------------------------------------------- kept and loaded --- */
static void pat_to_val(void)             /* the pattern's own values onto the SEQUENCER page */
{
    pattern_t *pt = CUR_PAT;
    val[PL_SLEN] = (int16_t)pclamp(PL_SLEN, pt->len);
    val[PL_SRATE] = (int16_t)pclamp(PL_SRATE, pt->rate);
    val[PL_SSWING] = (int16_t)pclamp(PL_SSWING, pt->swing);
    val[PL_SGATE] = (int16_t)pclamp(PL_SGATE, pt->gate);
    pt->len = (uint8_t)val[PL_SLEN];
    pt->rate = (uint8_t)val[PL_SRATE];
    pt->swing = (uint8_t)val[PL_SSWING];
    pt->gate = (uint8_t)val[PL_SGATE];
    val[PL_SPAT] = (int16_t)(play.cur + 1u);
}

static void play_defaults(void)          /* a first start: the 16 patterns generated, each its own */
{
    uint32_t i;
    memset(&play, 0, sizeof play);
    play.magic = PLAY_MAGIC;
    for (i = 0; i < NPL; i++)
        play.pl[i] = PARAM[PL_FIRST + i].def;
    for (i = 0; i < NPAT; i++) {
        pattern_t *pt = &play.pat[i];
        pt->len = i % 4u == 3u ? 32u : 16u;
        pt->rate = 3;                    /* 1/16 */
        pt->swing = i % 3u == 1u ? 58u : 50u;
        pt->gate = 60;
        gen_render(pt, (int)(9u + i * 7u) % 12, (int)(i % 6u), 45 + (int)(i * 7u % 40u), (int)i + 1,
                   25 + (int)(i * 13u % 55u), 15 + (int)(i * 5u % 25u), 30, i % 2u ? 2 : 3);
    }
}

static void play_load(void)
{
    uint32_t i;
    if (plat_store_load(OBJ_PLAY, &play, sizeof play) != (int)sizeof play || play.magic != PLAY_MAGIC)
        play_defaults();
    play.cur %= NPAT;
    for (i = 0; i < NPL; i++)
        val[PL_FIRST + i] = (int16_t)pclamp((int)(PL_FIRST + i), play.pl[i]);
    pat_to_val();
    play_dirty = 0;
}

/* every frame: a pattern chosen, the pattern's values set, anything changed kept a moment later, when nothing plays
 * (an erase silences the sound for 8-17 ms) */
static void play_sync(uint32_t now)
{
    pattern_t *pt;
    uint32_t i, ch = 0;
    if ((uint32_t)(val[PL_SPAT] - 1) != play.cur) {
        play.cur = (uint8_t)((uint32_t)(val[PL_SPAT] - 1) % NPAT);
        pat_to_val();
        ch = 1;
    }
    pt = CUR_PAT;
    if (pt->len != val[PL_SLEN] || pt->rate != val[PL_SRATE] || pt->swing != val[PL_SSWING] ||
        pt->gate != val[PL_SGATE]) {
        pt->len = (uint8_t)val[PL_SLEN];
        pt->rate = (uint8_t)val[PL_SRATE];
        pt->swing = (uint8_t)val[PL_SSWING];
        pt->gate = (uint8_t)val[PL_SGATE];
        ch = 1;
    }
    for (i = 0; i < NPL; i++)
        if (play.pl[i] != val[PL_FIRST + i]) {
            play.pl[i] = val[PL_FIRST + i];
            ch = 1;
        }
    if (ch)
        play_touch();
    if (play_dirty && !running && !nheld && !gated && now - play_changed >= 2500u) {
        if (plat_store_save(OBJ_PLAY, &play, sizeof play) == 0)
            play_dirty = 0;
        else
            play_changed = now;          /* (again in a moment) */
    }
}

/* ------------------------------------------------- playing them (audio) --- */
static float tick_pos;                   /* the transport: MIDI clocks (24 a quarter) since PLAY or Start */
static volatile float tick_view;
static float out_tick;                   /* the next MIDI clock out */
static int32_t ext_origin;               /* ext_ticks at our PLAY (a sender's clock running already) */
static uint8_t was_running, arp_was;
static int16_t out_note = -1;            /* the arp's or the sequencer's note out over MIDI */

static float step_ticks(uint32_t i, uint32_t rate, uint32_t swing)   /* a step: pairs swung, the first longer */
{
    float l2 = 2.0f * (float)SDIV_TICKS[rate % NSDIV], s = (float)swing * 0.01f;
    return (i & 1u) ? l2 * (1.0f - s) : l2 * s;
}

static void pat_out(int32_t note, uint32_t vel)   /* note -1: off */
{
    int32_t was = out_note;
    uint32_t ch = val[GL_CH] ? (uint32_t)(val[GL_CH] - 1) : 0u;
    out_note = (int16_t)note;
    if (!val[GL_MIDIOUT])
        return;
    if (was >= 0 && was == note)         /* the same note again: off first */
        plat_midi_send(0x08u | (0x80u | ch) << 8 | (uint32_t)was << 16, MIDI_TO);
    if (note >= 0)
        plat_midi_send(0x09u | (0x90u | ch) << 8 | (uint32_t)note << 16 | vel << 24, MIDI_TO);
    if (was >= 0 && was != note)         /* (after the new one: legato) */
        plat_midi_send(0x08u | (0x80u | ch) << 8 | (uint32_t)was << 16, MIDI_TO);
}

static void pat_play(uint32_t note, uint32_t vel, int legato)
{
    voice_on(note, vel, !legato);
    pat_out((int32_t)note, vel);
}

static void pat_release(void)
{
    pat_out(-1, 0);
    if (poly_mode())
        voice_off();                     /* (POLY: the keys' voices are their own) */
    if (nheld && !arp_on)
        sound_top(0);                    /* a note held over MIDI under it */
    else
        voice_off();
}

/* the sequencer */
static int32_t sq_i = -1;                /* the step played last */
static float sq_start, sq_next, sq_off = -1.0f;   /* ticks: its start, the next step's, its gate's end (-1: none) */
static uint8_t sq_tied;
static int16_t sq_note = -1;
static volatile uint8_t sq_cur = 0xFF;   /* (the screen, the recording) */
static volatile float sq_start_view, sq_next_view;
static volatile uint32_t sq_fired;       /* (the host's checks) */

static void seq_release(void)
{
    sq_off = -1.0f;
    sq_tied = 0;
    if (sq_note >= 0) {
        sq_note = -1;
        pat_release();
    }
}

static void seq_reset(void)
{
    seq_release();
    sq_i = -1;
    sq_next = 0.0f;
    sq_cur = 0xFF;
}

static void seq_fire(const pattern_t *pt, uint32_t i)
{
    uint32_t v = pt->vel[i] & 0x7Fu, note;
    sq_cur = (uint8_t)i;
    sq_fired++;
    if (!v) {                            /* a rest */
        seq_release();
        return;
    }
    note = (uint32_t)clamp((int32_t)pt->note[i] + val[PL_STRANS], 0, 127);
    if (!(sq_tied && sq_note == (int16_t)note))   /* (tied to the same note: it goes on) */
        pat_play(note, v, sq_tied && sq_note >= 0);
    sq_note = (int16_t)note;
    sq_tied = (pt->vel[i] & ST_TIE) != 0;
    sq_off = sq_tied ? -1.0f : sq_start + step_ticks(i, pt->rate, pt->swing) * (float)pt->gate * 0.01f;
}

static void seq_block(float t1)
{
    const pattern_t *pt = CUR_PAT;
    uint32_t len = pt->len >= 1u && pt->len <= NSTEP ? pt->len : 16u;
    while (sq_next <= t1) {
        uint32_t i = sq_i + 1 >= (int32_t)len ? 0u : (uint32_t)(sq_i + 1);
        if (sq_off >= 0.0f && sq_off <= sq_next)
            seq_release();
        sq_start = sq_next;
        seq_fire(pt, i);
        sq_i = (int32_t)i;
        sq_next = sq_start + step_ticks(i, pt->rate, pt->swing);
    }
    if (sq_off >= 0.0f && sq_off <= t1)
        seq_release();
    sq_start_view = sq_start;
    sq_next_view = sq_next;
}

/* the arpeggiator: the notes held (keys, MIDI), in the order its MODE takes them, over its OCTAVES */
#define ARP_MAX (HELD * 4u * 2u)
static uint8_t ar_live;                  /* a phrase is under way */
static uint32_t ar_k;                    /* its steps so far */
static float ar_pos, ar_next, ar_off = -1.0f;
static int16_t ar_note = -1;
static volatile int16_t ar_view = -1;    /* the step of the order playing (the screen) */
static volatile uint32_t ar_fired;

static uint32_t arp_order(uint8_t *note, uint8_t *vel)   /* the order (both sides read it) */
{
    uint8_t n[HELD], v[HELD];
    uint32_t k = nheld, i, j, oct = (uint32_t)val[PL_AOCT], total, m = (uint32_t)val[PL_AMODE];
    if (k > HELD)
        k = HELD;
    for (i = 0; i < k; i++) {
        n[i] = held[i].note;
        v[i] = held[i].vel;
    }
    if (m != AM_ORDER)                   /* low to high */
        for (i = 1; i < k; i++)
            for (j = i; j > 0 && n[j - 1u] > n[j]; j--) {
                uint8_t t = n[j];
                n[j] = n[j - 1u];
                n[j - 1u] = t;
                t = v[j];
                v[j] = v[j - 1u];
                v[j - 1u] = t;
            }
    total = k * (oct < 1u ? 1u : oct > 4u ? 4u : oct);
    for (i = 0; i < total; i++) {
        uint32_t s = m == AM_DOWN ? total - 1u - i : i;
        note[i] = (uint8_t)clamp(n[s % k] + 12 * (int32_t)(s / k), 0, 127);
        vel[i] = v[s % k];
    }
    if (m == AM_UPDN && total > 2u)      /* and down again, the ends not twice */
        for (i = total - 2u; i > 0; i--) {
            note[total] = note[i];
            vel[total++] = vel[i];
        }
    return total;
}

static void arp_release(void)
{
    ar_off = -1.0f;
    if (ar_note >= 0) {
        ar_note = -1;
        pat_release();
    }
}

static void arp_block(int run, float adv)
{
    float l = (float)SDIV_TICKS[val[PL_ARATE] % NSDIV], t0, t1;
    if (!sustain && !val[PL_AHOLD]) {    /* HOLD off: the notes let go, gone */
        uint32_t i;
        for (i = nheld; i-- > 0;)
            if (held[i].let_go)
                held_drop(i);
    }
    if (!nheld) {
        arp_release();
        ar_live = 0;
        ar_view = -1;
        return;
    }
    if (run) {
        t1 = tick_pos;
        t0 = t1 - adv;
    } else {
        t0 = ar_pos;
        t1 = ar_pos += adv;
    }
    if (!ar_live) {                      /* a phrase starts: at once, or on the transport's next pair of steps */
        ar_live = 1;
        ar_k = 0;
        if (run) {
            ar_next = (float)(int32_t)(t0 / (2.0f * l) + 0.999f) * 2.0f * l;
        } else {
            ar_pos = adv;
            t1 = adv;
            ar_next = 0.0f;
        }
    }
    while (ar_next <= t1) {
        uint8_t note[ARP_MAX], vel[ARP_MAX];
        uint32_t n = arp_order(note, vel), i;
        float d = step_ticks(ar_k, (uint32_t)val[PL_ARATE], (uint32_t)val[PL_ASWING]);
        if (ar_off >= 0.0f && ar_off <= ar_next)
            arp_release();
        if (!n)
            break;
        if (val[PL_AMODE] == AM_RANDOM) {
            rand_state ^= rand_state << 13;
            rand_state ^= rand_state >> 17;
            rand_state ^= rand_state << 5;
            i = rand_state % n;
        } else {
            i = ar_k % n;
        }
        pat_play(note[i], vel[i], 0);
        ar_note = note[i];
        ar_view = (int16_t)i;
        ar_fired++;
        ar_off = ar_next + d * (float)val[PL_AGATE] * 0.01f;
        ar_next += d;
        ar_k++;
    }
    if (ar_off >= 0.0f && ar_off <= t1)
        arp_release();
}

/* the transport, once a block: the clock (ours, or a sender's followed clock by clock), MIDI clock out, the sequencer
 * (when the arp is off), the arp */
static void transport_block(uint32_t n)
{
    float adv;
    uint8_t run = running, arp = arp_on;
    if (ext_on && frames - ext_last > SR / 2u) {   /* the sender stopped: the internal clock again */
        ext_on = 0;
        ext_period = 0;
    }
    adv = ext_on && ext_period ? (float)n / (float)ext_period : (float)n * (float)tempo * (24.0f / 60.0f) / (float)SR;
    if (arp != arp_was) {                /* the arp on or off: what played stops; off, the keys held sound */
        arp_was = arp;
        seq_reset();
        arp_release();
        ar_live = 0;
        if (!arp) {
            uint32_t i;
            if (!sustain)
                for (i = nheld; i-- > 0;)
                    if (held[i].let_go)
                        held_drop(i);
            sound_top(1);
        } else {
            keys_release();              /* POLY: the arp plays them now */
        }
    }
    if (run && start_req) {              /* from the top */
        start_req = 0;
        tick_pos = 0.0f;
        out_tick = 0.0f;
        ext_origin = ext_ticks < 0 ? 0 : ext_ticks;
        seq_reset();
        ar_live = 0;
    }
    if (run != was_running) {
        if (val[GL_MIDIOUT] && !ext_on)
            midi_rt_out(run ? 0xFAu : 0xFCu);
        if (!run) {
            seq_reset();
            ar_live = 0;
        }
        was_running = run;
    }
    if (run) {
        float t1 = tick_pos + adv;
        if (ext_on) {                    /* no more than a clock ahead of the sender's, nor behind */
            float target = (float)(ext_ticks - ext_origin);
            if (t1 > target + 1.0f)
                t1 = target + 1.0f;
            if (t1 < target - 1.0f)
                t1 = target;
            if (t1 < tick_pos)
                t1 = tick_pos;
        }
        if (val[GL_MIDIOUT] && !ext_on) {
            while (out_tick <= t1) {
                midi_rt_out(0xF8u);
                out_tick += 1.0f;
            }
        } else {
            out_tick = t1;
        }
        tick_pos = t1;
        if (!arp)
            seq_block(t1);
    }
    if (arp)
        arp_block(run, adv);
    tick_view = tick_pos;
}
