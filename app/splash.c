/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant's boot screen (app.h APP_SPLASH): black, a faint ASCII data rain, DEVIANT in pixel letters split into cyan
 * and pink like a neon tube out of true, a striped sun sinking into a violet grid, and scanlines. Colours from the
 * section palette (DESIGN.md "The look"). Part of app.c's unity build, after gfx.c (cv_px, swap16).
 *
 * It moves. app_splash (before app_init) draws it once, glitched; then, while app.c holds the boot screen,
 * splash_frame redraws the top band (the header, the rain, the logo) about 30 times a second: the header types itself
 * out, and the glitches (the fringes jittering, slices of the logo torn sideways, blocks of corrupted colour, a
 * channel dropping out) die down to the clean logo, with one last twitch. The sun, the grid and the tagline stay. */

#define SP_INK RGB(237, 234, 224)
#define SP_CYAN RGB(52, 210, 240)
#define SP_PINK RGB(255, 61, 127)
#define SP_LIME RGB(200, 240, 60)
#define SP_VIOLET RGB(120, 88, 176)
#define SP_HORIZON 178               /* the grid's horizon, and the sun's centre */
#define SP_TOP 112                   /* the animated band: rows 0 .. SP_TOP-1 */

/* the letters, 5 x 7, a row a byte (bit 4 the left column) */
static const uint8_t SP_GLYPH[7][7] = {
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E},  /* D */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},  /* E */
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},  /* V */
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1F},  /* I */
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},  /* A */
    {0x11, 0x19, 0x15, 0x15, 0x13, 0x11, 0x11},  /* N */
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},  /* T */
};
#define SP_CW 5                      /* a cell: 5 x 9 pixels, solid: the strokes run together */
#define SP_CH 9
#define SP_LW ((7 * 6 - 1) * SP_CW)
#define SP_LX ((240 - SP_LW) / 2)
#define SP_LY 42
#define SP_LH (7 * SP_CH)
static const char SP_HEAD[] = "> BOOT  DEVIANT.FWSC";

static uint16_t sp_mix(uint16_t c, uint32_t k)   /* c scaled by k / 256 */
{
    uint32_t r = (c >> 11) * k >> 8, g = ((c >> 5) & 63u) * k >> 8, b = (c & 31u) * k >> 8;
    return (uint16_t)(r << 11 | g << 5 | b);
}

static uint32_t sp_rng;
static uint32_t sp_rand(uint32_t n)      /* 0 .. n-1 */
{
    sp_rng ^= sp_rng << 13;
    sp_rng ^= sp_rng >> 17;
    sp_rng ^= sp_rng << 5;
    return n ? sp_rng % n : 0;
}

static void sp_logo(int32_t oy, int32_t dx, int32_t dy, uint16_t c, int32_t grow)
{
    uint32_t l, r, col;
    for (l = 0; l < 7u; l++)
        for (r = 0; r < 7u; r++)
            for (col = 0; col < 5u; col++)
                if (SP_GLYPH[l][r] >> (4u - col) & 1u)
                    cv_rect(SP_LX + (int32_t)(l * 6u + col) * SP_CW + dx - grow, SP_LY + (int32_t)r * SP_CH + dy - oy - grow,
                            SP_CW + 2 * grow, SP_CH + 2 * grow, c);
}

static void sp_shift_row(int32_t y, int32_t sh, int32_t h)   /* canvas row y moved sideways by sh */
{
    uint16_t *row;
    int32_t x;
    if (y < 0 || y >= h || !sh)
        return;
    row = &cv_px[(uint32_t)y * 240u];
    if (sh > 0)
        for (x = 239; x >= sh; x--)
            row[x] = row[x - sh];
    else
        for (x = 0; x < 240 + sh; x++)
            row[x] = row[x - sh];
}

static int32_t sp_isqrt(int32_t v)
{
    int32_t x = 0;
    while ((x + 1) * (x + 1) <= v)
        x++;
    return x;
}

/* The screen's rows oy .. oy+h-1. g: how glitched (0 clean .. 256 wild); seed: this frame's dice; typed: the header's
 * characters shown (and a cursor after them, lit when cur) */
static void sp_band(int32_t oy, int32_t h, uint32_t g, uint32_t seed, uint32_t typed, int cur)
{
    static const char RAIN[] = "0123456789ABCDEF<>/\\|=+*#:;";
    uint32_t s = 0xDE71A47u, i;
    int32_t x, y;
    cv_begin(240, (uint32_t)h, C_BLACK);
    /* the data rain: columns of characters, a bright head and a fading tail, the same at every boot */
    for (x = 0; x < 30; x++) {
        int32_t head, len;
        s ^= s << 13, s ^= s >> 17, s ^= s << 5;
        head = (int32_t)(s % 22u);
        len = 4 + (int32_t)(s >> 8) % 9;
        for (y = head - len; y <= head; y++) {
            int32_t py = y * 12 + 2;
            char t[2];
            uint32_t k;
            s ^= s << 13, s ^= s >> 17, s ^= s << 5;
            if (y < 2 || py > SP_HORIZON - 12 || (s & 3u) == 0 || py + 12 <= oy || py >= oy + h)
                continue;
            if (py > 124 && x > 8 && x < 21)
                continue;                /* (the sun's sky) */
            t[0] = RAIN[(s >> 4) % (sizeof RAIN - 1u)];
            t[1] = 0;
            k = (uint32_t)(64 + 150 * (len - (head - y)) / len);
            cv_text(x * 8 + 1, py - oy, &FONT_T, t,
                    y == head ? sp_mix(SP_CYAN, 120) : sp_mix(x & 1 ? SP_VIOLET : RGB(40, 90, 110), k));
        }
    }
    sp_rng = seed | 1u;
    if (oy < 16) {                       /* the header, a terminal's, typing itself */
        char t[sizeof SP_HEAD];
        int32_t w;
        for (i = 0; i < typed && i < sizeof SP_HEAD - 1u; i++)
            t[i] = SP_HEAD[i];
        t[i] = 0;
        w = cv_text(6, 4 - oy, &FONT_T, t, sp_mix(SP_CYAN, 200));
        if (cur)
            cv_rect(w + 2, 5 - oy, 5, 10, sp_mix(SP_CYAN, 200));
        cv_text(234 - text_w(&FONT_T, "FM-1 // 16 ENGINES"), 4 - oy, &FONT_T, "FM-1 // 16 ENGINES", sp_mix(SP_VIOLET, 230));
    }
    if (oy < SP_LY + SP_LH + 6 && oy + h > SP_LY - 6) {
        /* the logo: a glow, the cyan and pink fringes (jittering while glitched), the core; wild enough, now and
         * then a channel drops out */
        int32_t j = (int32_t)(g * 4u / 256u), drop = g > 150u && sp_rand(4) == 0 ? 1 + (int32_t)sp_rand(2) : 0;
        int32_t cx = -2 - (int32_t)sp_rand((uint32_t)j + 1u), cy = -2 + (int32_t)sp_rand((uint32_t)j + 1u) - j / 2;
        int32_t px = 2 + (int32_t)sp_rand((uint32_t)j + 1u), py = 2 - (int32_t)sp_rand((uint32_t)j + 1u) + j / 2;
        int32_t n;
        sp_logo(oy, 0, 0, RGB(30, 14, 52), 3);
        if (drop != 2)
            sp_logo(oy, cx, cy, SP_CYAN, 0);
        if (drop != 1)
            sp_logo(oy, px, py, SP_PINK, 0);
        if (!drop)
            sp_logo(oy, 0, 0, SP_INK, 0);
        /* corrupted blocks across it */
        for (n = (int32_t)(g * 10u / 256u); n > 0; n--) {
            static const uint16_t C[4] = {SP_CYAN, SP_PINK, SP_LIME, SP_INK};
            int32_t bx = SP_LX - 10 + (int32_t)sp_rand(SP_LW + 20), by = SP_LY - 4 + (int32_t)sp_rand(SP_LH + 8);
            cv_rect(bx, by - oy, 4 + (int32_t)sp_rand(30), 1 + (int32_t)sp_rand(3), C[sp_rand(4)]);
        }
        /* slices torn sideways: the two that always are, and more while glitched */
        for (y = 58; y < 61; y++)
            sp_shift_row(y - oy, 7, h);
        for (y = 88; y < 90; y++)
            sp_shift_row(y - oy, -5, h);
        for (n = (int32_t)(g * 7u / 256u); n > 0; n--) {
            int32_t sy = SP_LY - 2 + (int32_t)sp_rand(SP_LH + 4), sh = 1 + (int32_t)sp_rand(6);
            int32_t d = (int32_t)sp_rand(4u + g / 12u) + 3;
            if (sp_rand(2))
                d = -d;
            for (y = sy; y < sy + sh; y++)
                sp_shift_row(y - oy, d, h);
        }
    }
    if (oy + h > 110) {
        /* the tagline */
        const char *t1 = "A  PLAITS  SYNTH  FOR  THE  FM-1", *t2 = "BUILD " APP_VERSION;
        cv_text((240 - text_w(&FONT_XS, t1)) / 2, 114 - oy, &FONT_XS, t1, SP_LIME);
        cv_text((240 - text_w(&FONT_T, t2)) / 2, 129 - oy, &FONT_T, t2, sp_mix(SP_LIME, 130));
        /* the sun: stripes from amber to pink, the gaps wider near the horizon */
        for (y = SP_HORIZON - 36; y < SP_HORIZON; y++) {
            int32_t k = SP_HORIZON - y, w = sp_isqrt(36 * 36 - k * k), t = 36 - k;
            uint32_t f = (uint32_t)(t * 256 / 36);
            uint16_t c = RGB(255, 166 - (166 - 61) * (int32_t)f / 256, 43 + (127 - 43) * (int32_t)f / 256);
            if (k < 26 && k % 6 < 1 + (26 - k) / 9)
                continue;
            cv_rect(120 - w, y - oy, 2 * w, 1, c);
        }
        /* the grid: the horizon, lines across that close up toward it, lines that meet at it */
        cv_rect(0, SP_HORIZON - 1 - oy, 240, 1, sp_mix(SP_PINK, 110));
        cv_rect(0, SP_HORIZON - oy, 240, 1, SP_PINK);
        for (i = 1; i < 12u; i++) {
            int32_t d = (int32_t)(i * i) / 2 + (int32_t)i;
            if (SP_HORIZON + d < 240)
                cv_rect(0, SP_HORIZON + d - oy, 240, 1, sp_mix(SP_VIOLET, 140 + 10 * i));
        }
        for (x = -10; x <= 10; x++)
            cv_line(120 + x * 6, SP_HORIZON + 1 - oy, 120 + x * 36, 239 - oy, sp_mix(SP_VIOLET, 210));
    }
    /* scanlines: every third row dimmed */
    for (y = 0; y < h; y++)
        if ((y + oy) % 3 == 2)
            for (x = 0; x < 240; x++) {
                uint16_t *p = &cv_px[(uint32_t)y * 240u + (uint32_t)x];
                *p = swap16(sp_mix(swap16(*p), 150));
            }
    cv_blit(0, (uint32_t)oy);
}

void app_splash(void)                    /* the first frame: wild, the header not yet typed */
{
    sp_band(0, SP_TOP, 256u, 0x51u, 0, 1);
    sp_band(SP_TOP, 240 - SP_TOP, 0, 1u, 0, 0);
}

/* the boot screen's frame t ms into its hold (app.c): the glitches die down over 900 ms, a twitch at 1150 ms, clean
 * after; the header types over the first 700 ms; first: the still bottom band too */
static void splash_frame(uint32_t t, int first)
{
    if (first)                           /* (the host's boot clears the screen after app_splash) */
        sp_band(SP_TOP, 240 - SP_TOP, 0, 1u, 0, 0);
    uint32_t g = t < 900u ? (900u - t) * 256u / 900u : 0u, typed = t / 35u;
    if (t >= 1150u && t < 1230u)
        g = 170u;
    sp_band(0, SP_TOP, g, t * 2654435761u, typed, typed < sizeof SP_HEAD - 1u || ((t / 250u) & 1u));
}
