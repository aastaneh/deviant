/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * Generative FM-PLAITS panel — by @narti_live. Included by screen.c so it
 * shares the banded LCD painter and its damage caches. Three pages:
 * SOUND (engine, H/T/M/FREQ, LPG, scope), SEQ (generator), MENU (MIDI, LFO).
 * PRESETS = engine and ALGORITHM = LPG on every page; SELECT = tempo. */
#include "narti.h"
#include "fpl_voice.h"

enum {
    N_BLACK = 0x0000,
    N_WHITE = 0xffff,
    N_YELLOW = 0xfea0,   /* 255,214,0 */
    N_ORANGE = 0xfbc0,   /* 255,120,0 */
    N_RED = 0xe8e4,      /* 235, 28,32 */
    N_GRAY = 0x8410,
    N_DIM = 0x4208,
    N_CELL = 0x18c3,
    N_LANE = 0x0861
};
static const char *const n_pages[NARTI_PAGES] = {"SOUND", "SEQ", "MENU"};
static unsigned narti_autostart = 1;
static int8_t n_scope[224];
static uint32_t n_scope_rev, n_scope_ms;

static unsigned n_isqrt(unsigned v)
{
    unsigned r = 0;
    while ((r + 1) * (r + 1) <= v) ++r;
    return r;
}
/* Instagram glyph: rounded square, lens ring and flash dot. */
static void n_ig_icon(unsigned x, unsigned y, unsigned size, uint16_t color)
{
    unsigned t = size >= 20 ? 2 : 1, round = size / 4;
    paint_fill(x + round, y, size - 2 * round, t, color);
    paint_fill(x + round, y + size - t, size - 2 * round, t, color);
    paint_fill(x, y + round, t, size - 2 * round, color);
    paint_fill(x + size - t, y + round, t, size - 2 * round, color);
    for (unsigned i = 1; i < round; ++i) {
        unsigned d = round - i, w = round - n_isqrt(round * round - d * d);
        paint_fill(x + w, y + i, t, 1, color);
        paint_fill(x + size - 1 - w - (t - 1), y + i, t, 1, color);
        paint_fill(x + w, y + size - 1 - i, t, 1, color);
        paint_fill(x + size - 1 - w - (t - 1), y + size - 1 - i, t, 1, color);
    }
    int cx = (int)(x + size / 2), cy = (int)(y + size / 2), r = (int)(size * 5 / 16), ri = r - (int)t;
    for (int dy = -r; dy <= r; ++dy) {
        int ow = (int)n_isqrt((unsigned)(r * r - dy * dy));
        int iw = dy * dy < ri * ri ? (int)n_isqrt((unsigned)(ri * ri - dy * dy)) : -1;
        if (iw < 0) paint_fill((unsigned)(cx - ow), (unsigned)(cy + dy), (unsigned)(2 * ow + 1), 1, color);
        else {
            paint_fill((unsigned)(cx - ow), (unsigned)(cy + dy), (unsigned)(ow - iw), 1, color);
            paint_fill((unsigned)(cx + iw + 1), (unsigned)(cy + dy), (unsigned)(ow - iw), 1, color);
        }
    }
    unsigned dot = size >= 20 ? 3 : 2;
    paint_fill(x + size - round - dot - t, y + round + t - 1, dot, dot, color);
}
static void n_play_icon(unsigned x, unsigned y, unsigned playing)
{
    paint_fill(x, y, 11, 11, N_BLACK);
    if (!playing) { paint_fill(x + 1, y + 1, 9, 9, N_DIM); return; }
    for (unsigned r = 0; r < 11; ++r) {
        unsigned w = r <= 5 ? r + 1 : 11 - r;
        paint_fill(x + 1, y + r, w * 2 > 10 ? 10 : w * 2, 1, N_RED);
    }
}

/* ------------------------------------------------------------- boot splash */
static __attribute__((noinline, cold)) void narti_boot_draw(void)
{
    if (cache->title_cache != 0) {
        cache->title_cache = 0;
        text(39, 36, "FM-PLAITS", 3, N_WHITE, N_BLACK);
        text(60, 68, "GENERATIVE", 2, N_ORANGE, N_BLACK);
        text(36, 102, "BY: NARTI LIVE", 2, N_YELLOW, N_BLACK);
        n_ig_icon(52, 172, 14, N_WHITE);
        text(72, 176, "@NARTI_LIVE", 1, N_WHITE, N_BLACK);
        text(84, 222, "FM1 OPEN " FM1_RELEASE_VERSION, 1, N_DIM, N_BLACK);
    }
    if (cache->middle_cache == boot_phase) return;
    cache->middle_cache = boot_phase;
    static const uint16_t c[3] = {N_YELLOW, N_ORANGE, N_RED};
    for (unsigned i = 0; i < 16; ++i)
        paint_fill(25 + i * 12, 140, 10, 14, i < boot_phase * 2U ? c[i * 3 / 16] : N_CELL);
}

/* ------------------------------------------------------------- shared parts */
static void n_append(char *out, const char *s)
{
    size_t n = strlen(out);
    while (*s && n < 39) out[n++] = *s++;
    out[n] = 0;
}
static void n_append_number(char *out, int value)
{
    char d[12];
    decimal(d, value, 1);
    n_append(out, d);
}
static void narti_header(const struct groove_view *v)
{
    if (paint_rendering && paint_top >= 48) return;
    uint32_t sig = v->tempo | ((uint32_t)v->playing << 10) | ((uint32_t)v->clock_mode << 11) |
                   ((uint32_t)narti.mod_on << 12) | ((uint32_t)narti.evolve << 13) |
                   ((uint32_t)narti.flash << 14) | ((uint32_t)narti.page << 16);
    if (cache->header_cache == sig) return;
    unsigned first = cache->header_cache == ~0U;
    cache->header_cache = sig;
    if (first) {
        text(8, 3, "FM-PLAITS", 2, N_WHITE, N_BLACK);
        text(8, 19, "GENERATIVE", 1, N_ORANGE, N_BLACK);
    }
    for (unsigned p = 0; p < NARTI_PAGES; ++p)
        paint_fill(118 + p * 7, 9, 5, 5, p == narti.page ? N_YELLOW : N_DIM);
    paint_fill(72, 19, 40, 7, N_BLACK);
    if (narti.mod_on) text(72, 19, "LFO", 1, N_RED, N_BLACK);
    if (narti.evolve) text(92, 19, "EVO", 1, N_YELLOW, N_BLACK);
    n_play_icon(164, 6, v->playing);
    if (v->clock_mode && !v->tempo) text(178, 4, "EXT", 2, N_GRAY, N_BLACK);
    else number(178, 4, v->tempo, 3, 2, narti.flash ? N_ORANGE : N_YELLOW, N_BLACK);
    text(216, 19, "BPM", 1, N_GRAY, N_BLACK);
}
/* Piano roll: yellow notes, red accents, orange slide wires, white playhead. */
static void narti_roll(unsigned y0, unsigned h)
{
    unsigned length = narti.length ? narti.length : 16;
    uint32_t sig = signature(y0 * 977U + h + length, narti.on, sizeof narti.on);
    sig = signature(sig, narti.note, sizeof narti.note);
    sig = signature(sig, narti.acc, sizeof narti.acc);
    sig = signature(sig, narti.sld, sizeof narti.sld);
    if (cache->middle_cache != sig) {
        cache->middle_cache = sig;
        unsigned lo = 127, hi = 0;
        for (unsigned i = 0; i < length; ++i)
            if (narti.on[i]) {
                if (narti.note[i] < lo) lo = narti.note[i];
                if (narti.note[i] > hi) hi = narti.note[i];
            }
        if (lo > hi) lo = hi = 60;
        if (hi - lo < 12) { unsigned pad = (12 - (hi - lo)) / 2; lo = lo > pad ? lo - pad : 0; hi = lo + 12; }
        unsigned span = hi - lo, inner = h - 8;
        paint_fill(0, y0, 240, h, N_BLACK);
        for (unsigned i = 0; i < 16; ++i) {
            unsigned x = 8 + i * 14;
            paint_fill(x, y0, 12, h, i < length ? N_LANE : N_BLACK);
            if (!(i & 3U)) paint_fill(x - 1, y0, 1, h, N_CELL);
        }
        for (unsigned i = 0; i < length; ++i) {
            if (!narti.on[i]) continue;
            unsigned x = 8 + i * 14, y = y0 + inner - (narti.note[i] - lo) * inner / span;
            paint_fill(x, y, 12, 7, narti.acc[i] ? N_RED : N_YELLOW);
            if (narti.sld[i] && i + 1 < length) {
                unsigned nx = x + 14, ny = y0 + inner - (narti.note[i + 1] - lo) * inner / span;
                paint_fill(x + 12, y + 3, 2, 1, N_ORANGE);
                if (ny != y) paint_fill(nx - 1, (ny < y ? ny : y) + 3, 1, (ny > y ? ny - y : y - ny) + 1, N_ORANGE);
            }
        }
    }
    unsigned row = y0 + h + 4, play = narti.playing ? narti.play_step % length : 255;
    uint32_t step_sig = signature(play * 31U + length, narti.on, sizeof narti.on) ^ (row << 20);
    if (cache->seq_cache == step_sig) return;
    cache->seq_cache = step_sig;
    for (unsigned i = 0; i < 16; ++i) {
        unsigned x = 8 + i * 14;
        paint_fill(x, row, 12, 5, i >= length ? N_BLACK : narti.on[i] ? (narti.acc[i] ? N_RED : N_ORANGE) : N_CELL);
        paint_fill(x, row + 6, 12, 2, i == play ? N_WHITE : N_BLACK);
    }
}
static void n_bar(unsigned x, unsigned y, unsigned w, unsigned h, unsigned value, unsigned max, uint16_t color)
{
    unsigned fill = max ? value * w / max : 0;
    if (fill > w) fill = w;
    paint_fill(x, y, fill, h, color);
    paint_fill(x + fill, y, w - fill, h, N_CELL);
}

/* ------------------------------------------------------------- SOUND page */
static void narti_scope_take(void)
{
    /* Called once per frame before marking; the audio side refills it. */
    if (!fpl_scope_ready || frame_time - n_scope_ms < 50U) return;
    n_scope_ms = frame_time;
    float peak = 0.0f;
    for (unsigned i = 0; i < 240; ++i) {
        float v = fpl_scope[i];
        if (v < 0.0f) v = -v;
        if (v > peak) peak = v;
    }
    float gain = peak > 0.002f ? 0.95f / peak : 0.0f; /* auto-scale: always show the shape */
    for (unsigned i = 0; i < 224; ++i) {
        float v = fpl_scope[i * 240U / 224U] * gain;
        int y = (int)(v * 32.0f);
        n_scope[i] = (int8_t)(y > 33 ? 33 : y < -33 ? -33 : y);
    }
    ++n_scope_rev;
    fpl_scope_ready = 0;
}
static void narti_lpg_draw(void)
{
    uint32_t sig = (uint32_t)(narti.lpg + 64) | 0x1a900U;
    if (cache->row_cache[1] != sig) {
        cache->row_cache[1] = sig;
        paint_fill(0, 150, 240, 40, N_BLACK);
        /* Envelope sketch: attack ramp then exponential-ish decay. */
        int lpg = narti.lpg;
        unsigned attack = lpg < 0 ? 4U + (unsigned)(-lpg) * 50U / 50U : 2U;
        unsigned decay = lpg >= 0 ? 10U + (unsigned)lpg * 90U / 50U : 30U + (unsigned)(-lpg) * 20U / 50U;
        unsigned x0 = 8, base = 186, top = 156, hgt = base - top;
        paint_fill(x0, base, 112, 1, N_DIM);
        for (unsigned x = 0; x < 112; ++x) {
            unsigned level;
            if (x < attack) level = hgt * x / attack;
            else {
                unsigned d = x - attack;
                level = d >= decay * 3U ? 0 : hgt * (decay * 3U - d) * (decay * 3U - d) / (decay * decay * 9U);
            }
            if (level) paint_fill(x0 + x, base - level, 1, level, x < attack ? N_RED : N_ORANGE);
        }
        text(130, 154, "LPG", 1, N_WHITE, N_BLACK);
        char s[24] = "";
        if (lpg > 2) { n_append(s, "DECAY +"); n_append_number(s, lpg); }
        else if (lpg < -2) { n_append(s, "ATTACK +"); n_append_number(s, -lpg); }
        else n_append(s, "PLUCK");
        text(130, 166, s, 1, N_YELLOW, N_BLACK);
    }
    unsigned level = (unsigned)(fpl_env_view * 100.0f);
    if (level > 100) level = 100;
    if (cache->meter_cache[0] != level / 4U) {
        cache->meter_cache[0] = level / 4U;
        n_bar(130, 180, 100, 5, level, 100, N_RED);
    }
}
static void narti_page_sound(void)
{
    uint32_t sig = narti.engine | 0x77000U;
    if (cache->row_cache[0] != sig) {
        cache->row_cache[0] = sig;
        paint_fill(0, 34, 240, 38, N_BLACK);
        char idx[8] = "";
        n_append_number(idx, narti.engine + 1);
        n_append(idx, "/16");
        text(8, 36, idx, 1, N_GRAY, N_BLACK);
        text(8, 48, fpl_engine_name(narti.engine), 3, N_YELLOW, N_BLACK);
    }
    if (cache->tile_cache[0] != n_scope_rev) {
        cache->tile_cache[0] = n_scope_rev;
        paint_fill(8, 76, 224, 70, N_BLACK);
        paint_fill(8, 111, 224, 1, N_CELL);
        int prev = n_scope[0];
        for (unsigned x = 0; x < 224; ++x) {
            int y = n_scope[x], a = prev < y ? prev : y, b = prev < y ? y : prev;
            paint_fill(8 + x, (unsigned)(111 - b), 1, (unsigned)(b - a + 1), N_WHITE);
            prev = y;
        }
    }
    narti_lpg_draw();
    const uint8_t *v = narti.mod_on ? narti.live : &narti.harmonics;
    char s[4][12];
    for (unsigned i = 0; i < 3; ++i) decimal(s[i], v[i], 1);
    decimal(s[3], narti.freq, 1);
    if (narti.freq > 0) { memmove(s[3] + 1, s[3], strlen(s[3]) + 1); s[3][0] = '+'; }
    strcat(s[3], " OCT"); /* FREQ moves in octaves */
    uint16_t c = narti.mod_on ? N_ORANGE : N_YELLOW;
    knob(0, "HARMONIC", s[0], c);
    knob(1, "TIMBRE", s[1], c);
    knob(2, "MORPH", s[2], c);
    knob(3, "FREQ", s[3], N_WHITE);
}

/* ------------------------------------------------------------- SEQ page */
static void narti_page_seq(void)
{
    unsigned length = narti.length ? narti.length : 16, notes = 0;
    for (unsigned i = 0; i < length; ++i) notes += narti.on[i];
    char info[40] = "";
    n_append(info, narti_note_name(narti.root));
    n_append(info, " ");
    n_append(info, narti_scale_name(narti.scale));
    n_append(info, "  OCT ");
    n_append_number(info, narti.octave);
    n_append(info, "  ");
    n_append_number(info, (int)notes);
    n_append(info, " NOTES");
    uint32_t sig = signature(0x5e9, info, (unsigned)strlen(info));
    if (cache->row_cache[0] != sig) {
        cache->row_cache[0] = sig;
        paint_fill(0, 36, 240, 9, N_BLACK);
        text(8, 37, info, 1, N_WHITE, N_BLACK);
    }
    narti_roll(52, 124);
    char s[4][12];
    strcpy(s[0], narti_note_name(narti.root));
    strcpy(s[1], narti_scale_name(narti.scale));
    decimal(s[2], narti.density, 1);
    decimal(s[3], narti.length, 1);
    knob(0, "ROOT", s[0], N_YELLOW);
    knob(1, "SCALE", s[1], N_YELLOW);
    knob(2, "DENSITY", s[2], N_ORANGE);
    knob(3, "LENGTH", s[3], N_ORANGE);
}

/* ------------------------------------------------------------- MENU page */
static void narti_page_menu(void)
{
    uint32_t sig = narti.midi_out | (narti.mod_speed << 1) | ((uint32_t)narti.mod_depth << 8) |
                   ((uint32_t)narti.slide << 15) | ((uint32_t)narti.mod_on << 23) | ((uint32_t)narti.evolve << 24);
    if (cache->row_cache[0] != sig) {
        cache->row_cache[0] = sig;
        paint_fill(0, 34, 240, 156, N_BLACK);
        text(8, 40, "MIDI OUT", 1, N_WHITE, N_BLACK);
        text(100, 40, narti.midi_out ? "ON  - CH 1 + CLOCK" : "OFF", 1, narti.midi_out ? N_YELLOW : N_GRAY, N_BLACK);
        text(8, 58, "LFO SPEED", 1, N_WHITE, N_BLACK);
        n_bar(100, 59, 130, 5, narti.mod_speed, 100, narti.mod_on ? N_RED : N_ORANGE);
        text(8, 74, "LFO DEPTH", 1, N_WHITE, N_BLACK);
        n_bar(100, 75, 130, 5, narti.mod_depth, 100, narti.mod_on ? N_RED : N_ORANGE);
        text(8, 90, "SPEED, CHANCE, SLIDE: GROOVE PAGE", 1, N_DIM, N_BLACK);
        text(8, 108, narti.mod_on ? "LFO BUTTON: RANDOM LFO IS ON" : "LFO BUTTON: RANDOM LFO IS OFF", 1, narti.mod_on ? N_RED : N_DIM, N_BLACK);
        text(8, 120, narti.evolve ? "ARP BUTTON: EVOLVE EVERY 8 BARS" : "ARP BUTTON: EVOLVE OFF", 1, narti.evolve ? N_YELLOW : N_DIM, N_BLACK);
        n_ig_icon(8, 148, 24, N_YELLOW);
        text(42, 150, "@NARTI_LIVE", 2, N_YELLOW, N_BLACK);
        text(42, 168, "FOLLOW ON INSTAGRAM", 1, N_WHITE, N_BLACK);
    }
    char s[4][12];
    strcpy(s[0], narti.midi_out ? "ON" : "OFF");
    decimal(s[1], narti.mod_speed, 1);
    decimal(s[2], narti.mod_depth, 1);
    knob(0, "MIDI OUT", s[0], N_YELLOW);
    knob(1, "LFO SPEED", s[1], N_ORANGE);
    knob(2, "LFO DEPTH", s[2], N_ORANGE);
    knob(3, "-", "-", N_DIM);
}

/* ------------------------------------------------------------- GROOVE page */
static const char *const n_speed_names[5] = {"/16", "/8", "/4", "/2", "X1"};
static const char *const n_time_names[6] = {"1/16", "1/8T", "1/8", "3/16", "1/4", "1/2"};
static void narti_page_groove(void)
{
    uint32_t sig = narti.speed | (narti.triplet << 4) | ((uint32_t)narti.chance << 8) | 0x6700000U;
    if (cache->row_cache[0] != sig) {
        cache->row_cache[0] = sig;
        paint_fill(0, 34, 240, 40, N_BLACK);
        text(8, 40, "SPEED", 1, N_GRAY, N_BLACK);
        text(8, 52, n_speed_names[narti.speed % 5], 3, N_YELLOW, N_BLACK);
        paint_fill(76, 50, 26, 24, narti.triplet ? N_RED : N_CELL);
        text(83, 55, "3", 2, N_WHITE, narti.triplet ? N_RED : N_CELL);
        text(108, 58, narti.triplet ? "TRIPLET" : "STRAIGHT", 1, narti.triplet ? N_RED : N_DIM, N_BLACK);
        char c[16] = "CHANCE ";
        char d[12]; decimal(d, narti.chance, 1); strcat(c, d); strcat(c, "%");
        text(168, 40, c, 1, N_WHITE, N_BLACK);
        n_bar(168, 52, 64, 6, narti.chance, 100, N_YELLOW);
    }
    narti_roll(80, 96);
    char s[4][12];
    strcpy(s[0], n_speed_names[narti.speed % 5]);
    strcpy(s[1], narti.triplet ? "ON" : "OFF");
    decimal(s[2], narti.chance, 1); strcat(s[2], "%");
    decimal(s[3], narti.slide, 1);
    knob(0, "SPEED", s[0], N_YELLOW);
    knob(1, "TRIPLET", s[1], narti.triplet ? N_RED : N_GRAY);
    knob(2, "CHANCE", s[2], N_YELLOW);
    knob(3, "SLIDE", s[3], N_ORANGE);
}

/* ------------------------------------------------------------- REVERB page */
static void narti_page_reverb(void)
{
    uint32_t sig = narti.rev_mix | ((uint32_t)narti.rev_size << 7) | ((uint32_t)narti.rev_decay << 14) | ((uint32_t)narti.rev_tone << 21) | 0x10000000U;
    if (cache->row_cache[0] != sig) {
        cache->row_cache[0] = sig;
        paint_fill(0, 34, 240, 156, N_BLACK);
        text(8, 38, "REVERB", 2, N_RED, N_BLACK);
        text(88, 44, "BLACK HOLE", 1, N_GRAY, N_BLACK);
        unsigned freeze = narti.rev_decay >= 99;
        if (freeze) text(178, 44, "FREEZE", 1, N_RED, N_BLACK);
        /* Tail sketch: pre-delay from SIZE, length from DECAY, height from MIX. */
        paint_fill(8, 60, 224, 120, N_LANE);
        float level = 0.15f + 0.85f * (float)narti.rev_mix * 0.01f, decay_px = 6.0f * (float)(1U << (narti.rev_decay / 15U));
        float k = 1.0f - 1.0f / (decay_px + 1.0f);
        unsigned start = 2U + narti.rev_size / 8U;
        for (unsigned x = start; x < 224; x += 3) {
            unsigned h = (unsigned)(level * 112.0f);
            if (h < 1) break;
            uint16_t color = x < 40 ? N_RED : x < 120 ? N_ORANGE : N_YELLOW;
            if (narti.rev_tone < 35 && x > 40) color = N_RED;
            paint_fill(8 + x, 178 - h, 2, h, color);
            if (!freeze) for (unsigned j = 0; j < 3; ++j) level *= k;
        }
    }
    char s[4][12];
    decimal(s[0], narti.rev_mix, 1);
    decimal(s[1], narti.rev_size, 1);
    if (narti.rev_decay >= 99) strcpy(s[2], "FRZ"); else decimal(s[2], narti.rev_decay, 1);
    if (narti.rev_tone < 35) strcpy(s[3], "DARK"); else decimal(s[3], narti.rev_tone, 1);
    knob(0, "MIX", s[0], N_RED);
    knob(1, "SIZE", s[1], N_RED);
    knob(2, "DECAY", s[2], N_RED);
    knob(3, "TONE", s[3], N_ORANGE);
}

/* ------------------------------------------------------------- DELAY page */
static void narti_page_delay(void)
{
    uint32_t sig = narti.del_mix | ((uint32_t)narti.del_div << 7) | ((uint32_t)narti.del_fb << 10) | 0x20000000U;
    if (cache->row_cache[0] != sig) {
        cache->row_cache[0] = sig;
        paint_fill(0, 34, 240, 156, N_BLACK);
        text(8, 38, "DELAY", 2, N_ORANGE, N_BLACK);
        text(76, 44, "PING-PONG, BPM SYNC", 1, N_GRAY, N_BLACK);
        paint_fill(8, 60, 224, 120, N_LANE);
        paint_fill(8, 119, 224, 1, N_CELL);
        static const uint8_t spacing[6] = {12, 16, 22, 32, 42, 84};
        float level = 0.25f + 0.75f * (float)narti.del_mix * 0.01f, fb = (float)narti.del_fb * 0.01f;
        unsigned step = spacing[narti.del_div % 6U], n = 0;
        paint_fill(10, 64, 4, 54, N_WHITE);                         /* the dry note */
        for (unsigned x = 10U + step; x < 228 && level > 0.03f; x += step, ++n) {
            unsigned h = (unsigned)(level * 54.0f);
            if (n & 1U) paint_fill(x, 120, 4, h, N_YELLOW);         /* right */
            else paint_fill(x, 119 - h, 4, h, N_ORANGE);           /* left */
            level *= fb;
        }
        text(214, 62, "L", 1, N_ORANGE, N_LANE);
        text(214, 170, "R", 1, N_YELLOW, N_LANE);
    }
    char s[3][12];
    decimal(s[0], narti.del_mix, 1);
    strcpy(s[1], n_time_names[narti.del_div % 6U]);
    decimal(s[2], narti.del_fb, 1);
    knob(0, "MIX", s[0], N_ORANGE);
    knob(1, "TIME", s[1], N_YELLOW);
    knob(2, "FEEDBACK", s[2], N_ORANGE);
    knob(3, "-", "-", N_DIM);
}
static void narti_footer(void)
{
    static const char *const hints[NARTI_PAGES] = {"PRESETS=ENGINE ALGO=LPG", "FX NEW  KEYS = ROOT", "K1 SPEED  K2 TRIPLET",
                                                   "DECAY 100 = FREEZE", "TIME FOLLOWS THE BPM", "SEQ = NEXT PAGE"};
    const char *hint = notice ? notice : hints[narti.page % NARTI_PAGES];
    uint32_t sig = signature(notice ? 1 : 2, hint, (unsigned)strlen(hint));
    if (sig == cache->hint_cache) return;
    unsigned first = cache->hint_cache == ~0U;
    cache->hint_cache = sig;
    paint_fill(0, 230, 150, 9, N_BLACK);
    char clipped[25];
    strncpy(clipped, hint, 24);
    clipped[24] = 0;
    text(6, 231, clipped, 1, notice ? N_YELLOW : N_DIM, N_BLACK);
    if (first) {
        n_ig_icon(156, 230, 9, N_GRAY);
        text(168, 231, "@NARTI_LIVE", 1, N_GRAY, N_BLACK);
    }
}
static __attribute__((noinline)) void narti_page_draw(void)
{
    if (!paint_rendering) narti_scope_take();
    narti_header(&frame_views[NARTI_TRACK]);
    if (!narti.ready) {
        if (cache->row_cache[0] != 1) { cache->row_cache[0] = 1; text(8, 60, "PRESS FX TO START", 1, N_ORANGE, N_BLACK); }
        narti_footer();
        return;
    }
    if (narti.page == NP_SOUND) narti_page_sound();
    else if (narti.page == NP_SEQ) narti_page_seq();
    else if (narti.page == NP_GROOVE) narti_page_groove();
    else if (narti.page == NP_REVERB) narti_page_reverb();
    else if (narti.page == NP_DELAY) narti_page_delay();
    else narti_page_menu();
    narti_footer();
}

/* ------------------------------------------------------------- LEDs */
static void narti_leds(void)
{
    uint32_t bits = 0;
    unsigned length = narti.length ? narti.length : 16;
    if (narti.page != NP_MENU) {
        for (unsigned i = 0; i < length && i < 16; ++i)
            if (narti.on[i]) bits |= 1U << white_keys[i];
        if (narti.playing) bits ^= 1U << white_keys[narti.play_step % length];
    }
    uint32_t changed = bits ^ led_cache;
    for (unsigned key = 0; key < 27; ++key)
        if (changed & (1U << key)) fm1_led_set(key + 14, (bits >> key) & 1U);
    led_cache = bits;
    bits = (narti.playing ? BUTTON(PLAY) : 0) | (narti.mod_on ? BUTTON(LFO) : 0) |
           (narti.evolve ? BUTTON(ARP) : 0) | BUTTON(SEQ) | (narti.flash ? BUTTON(FX) : 0) |
           (narti.midi_out ? BUTTON(GLO) : 0);
    changed = bits ^ button_led_cache;
    for (unsigned key = 0; key < 14; ++key)
        if (changed & (1U << key)) fm1_led_set(key, (bits >> key) & 1U);
    button_led_cache = (uint16_t)bits;
}

/* ------------------------------------------------------------- controls */
static void narti_say(const char *message, uint32_t now)
{
    notice = message;
    notice_until = now + 1400U;
}
static void narti_enter(unsigned fresh, uint32_t now)
{
    (void)release_keys();
    int r = narti_start(fresh);
    page = music_page = NARTI;
    cache->shown_page = ~0U;
    if (r) narti_say("NO MEMORY - RESTART FM1", now);
    else if (fresh) narti_say("PRESS PLAY", now);
}
static int narti_delta(unsigned encoder, int16_t value) { return fm_encoder_delta(encoder, value); }
static void narti_controls(const struct fm1_controls *controls, uint32_t pressed, uint32_t key_down,
                           uint32_t now)
{
    const int16_t *e = controls->encoders;
    seq_down = 0;
    arp_down = arp_long = 0;
    edit_down = edit_long = 0;
    /* HOME: back to SOUND. HOME+EDIT: stock FM-1 screens (HOME+ARP returns). */
    if ((controls->buttons & BUTTON(HOME)) && (pressed & BUTTON(EDIT))) {
        page = music_page = OVERVIEW;
        return;
    }
    if (pressed & BUTTON(HOME)) { narti.page = NP_SOUND; return; }
    if (!narti.ready) {
        if (pressed & BUTTON(FX)) narti_enter(1, now);
        return;
    }
    if (pressed & BUTTON(SEQ)) narti.page = (uint8_t)((narti.page + 1U) % NARTI_PAGES);
    if (pressed & BUTTON(FX)) { narti_generate(); narti_say("NEW MELODY", now); }
    if (pressed & BUTTON(EDIT)) { narti_mutate(3); narti_say("MUTATE", now); }
    if (pressed & BUTTON(REC)) { narti_undo(); narti_say("BACK TO PREVIOUS", now); }
    if (pressed & BUTTON(ENV)) { narti_random_sound(); narti_say("RANDOM SOUND", now); }
    if (pressed & BUTTON(LFO)) { narti_mod_toggle(); narti_say(narti.mod_on ? "RANDOM LFO ON" : "RANDOM LFO OFF", now); }
    if (pressed & BUTTON(ARP)) { narti_evolve_toggle(); narti_say(narti.evolve ? "EVOLVE ON (8 BARS)" : "EVOLVE OFF", now); }
    int oct = !!(pressed & BUTTON(OCT_UP)) - !!(pressed & BUTTON(OCT_DOWN));
    if (oct) narti_seq_edit(NG_OCTAVE, oct);
    /* Everywhere: SELECT tempo, PRESETS engine, ALGORITHM low pass gate. */
    if (e[0]) groove_tempo_edit(narti_delta(0, e[0]));
    if (e[6]) narti_engine_edit(e[6]);
    if (e[1]) narti_lpg_edit(narti_delta(1, e[1]));
    int k[4];
    for (unsigned i = 0; i < 4; ++i) k[i] = narti_delta(2 + i, e[2 + i]);
    if (narti.page == NP_SOUND) {
        for (unsigned i = 0; i < 3; ++i) if (k[i]) narti_sound_edit(NS_HARMONICS + i, k[i]);
        if (e[5]) narti_sound_edit(NS_FREQ, e[5]);
    } else if (narti.page == NP_SEQ) {
        if (e[2]) narti_seq_edit(NG_ROOT, e[2]);
        if (e[3]) narti_seq_edit(NG_SCALE, e[3]);
        if (e[4]) narti_seq_edit(NG_DENSITY, e[4]);
        if (e[5]) narti_seq_edit(NG_LENGTH, e[5]);
    } else if (narti.page == NP_GROOVE) {
        if (e[2]) narti_groove_edit(NQ_SPEED, e[2]);
        if (e[3]) narti_groove_edit(NQ_TRIPLET, e[3]);
        if (k[2]) narti_groove_edit(NQ_CHANCE, k[2]);
        if (k[3]) narti_seq_edit(NG_SLIDE, k[3]);
    } else if (narti.page == NP_REVERB) {
        if (k[0]) narti_groove_edit(NQ_REV_MIX, k[0]);
        if (k[1]) narti_groove_edit(NQ_REV_SIZE, k[1]);
        if (k[2]) narti_groove_edit(NQ_REV_DECAY, k[2]);
        if (k[3]) narti_groove_edit(NQ_REV_TONE, k[3]);
    } else if (narti.page == NP_DELAY) {
        if (k[0]) narti_groove_edit(NQ_DEL_MIX, k[0]);
        if (e[3]) narti_groove_edit(NQ_DEL_TIME, e[3]);
        if (k[2]) narti_groove_edit(NQ_DEL_FB, k[2]);
    } else {
        if (e[2]) { narti_midi_set(e[2] > 0); narti_say(narti.midi_out ? "MIDI OUT ON - PRESS PLAY" : "MIDI OUT OFF", now); }
        if (k[1]) narti_mod_edit(NM_SPEED, k[1]);
        if (k[2]) narti_mod_edit(NM_DEPTH, k[2]);
    }
    /* Keys transpose: the key you press becomes the root. */
    uint32_t down = key_down & controls->keys & ~blocked_keys;
    if (down && narti.page != NP_MENU)
        for (unsigned key = 0; key < 27; ++key)
            if (down & (1U << key)) { narti_transpose(key); break; }
}
