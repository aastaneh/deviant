/* SPDX-License-Identifier: GPL-3.0-only
 * Deviant's parameters: one table for the presets, the pages' knobs, the MIDI CC map, the screen and the screen
 * reader (DESIGN.md). Part of app.c's unity build.
 *
 * A preset stores its parameters as bytes, value - lo, in table order: NEVER reorder or remove a preset parameter,
 * only add new ones before NPR (a preset saved by an older build has fewer, and the new ones take their defaults). */

enum {
    /* the preset's */
    PR_ENGINE, PR_HARM, PR_TIMB, PR_MORPH,
    PR_COARSE, PR_FINE, PR_GLIDE, PR_VMODE, PR_BEND,
    PR_FTYPE, PR_CUTOFF, PR_RES, PR_KEYTRK, PR_FENV, PR_FVEL,
    PR_AA, PR_AD, PR_AS, PR_AR, PR_AMODE, PR_AVEL,
    PR_MA, PR_MD, PR_MS, PR_MR,
    PR_RMIX, PR_RSIZE, PR_RDECAY, PR_RTONE,
    PR_DMIX, PR_DTIME, PR_DFB, PR_DSYNC,
    /* v0.3 */
    PR_LSHAPE, PR_LRATE, PR_LSYNC, PR_LRETRIG,
    PR_M1S, PR_M1D, PR_M1A, PR_M2S, PR_M2D, PR_M2A, PR_M3S, PR_M3D, PR_M3A, PR_M4S, PR_M4D, PR_M4A,
    PR_CMODE, PR_CRISE, PR_CFALL, PR_CHOLD,
    /* v0.4: matrix slots 5..8 */
    PR_M5S, PR_M5D, PR_M5A, PR_M6S, PR_M6D, PR_M6A, PR_M7S, PR_M7D, PR_M7A, PR_M8S, PR_M8D, PR_M8A,
    /* v0.4: the insert effect, before the delay and the reverb */
    PR_XTYPE, PR_XA, PR_XB, PR_XMIX,
    NPR,
    /* the global settings (GLOBAL and MIDI pages; kept with the settings, not in presets) */
    GL_CH = NPR, GL_PRESS, GL_VCURVE, GL_TUNE, GL_MIDIOUT, GL_CLOCK, GL_PC, GL_LOCAL,
    GL_SPEAKER,                          /* v0.6 (only ever added at the end: settings_load) */
    GL_END,
    /* v0.4, the patterns (patterns.c: kept with the patterns, not in presets or the settings): the arpeggiator, the
     * sequencer (LEN .. GATE are the pattern's own), GENERATE */
    PL_FIRST = GL_END,
    PL_AMODE = PL_FIRST, PL_AOCT, PL_ARATE, PL_AGATE, PL_AHOLD, PL_ASWING,
    PL_SLEN, PL_SRATE, PL_SSWING, PL_SGATE, PL_SPAT, PL_STRANS,
    PL_GROOT, PL_GSCALE, PL_GDENS, PL_GSEED, PL_GSPREAD, PL_GSLIDE, PL_GACC, PL_GOCT,
    NPARAM
};
#define NGL (GL_END - NPR)
#define PRESET_BYTES 80u                 /* room in the record: NPR may grow to this (v0.4: 69 of 80) */
_Static_assert(NPR <= PRESET_BYTES, "a preset record holds PRESET_BYTES parameters");

/* how a value reads on the screen (param_text) */
enum { F_NUM, F_SIGNED, F_ENGINE, F_SEMI, F_CENT, F_TIME, F_GLIDE, F_VMODE, F_FTYPE, F_HZ, F_PCT, F_AMODE, F_RDECAY,
       F_DTIME, F_ONOFF, F_CH, F_PRESS, F_CURVE, F_HZ_A4, F_CLOCK, F_LSHAPE, F_LRATE, F_RETRIG, F_MSRC, F_MDST, F_CMODE,
       F_ARPMODE, F_SDIV, F_PCT100, F_ROOT, F_SCALE, F_XTYPE, F_XA, F_XB };

/* the mod matrix: 8 slots of source, destination and amount (1..4, then 5..8 further on in the table) */
#define NSLOT_MOD 8
#define MSLOT_P(i) ((i) < 4 ? PR_M1S + 3 * (i) : PR_M5S + 3 * ((i) - 4))   /* slot i's source; + 1, + 2 */
enum { MS_OFF, MS_LFO, MS_MODENV, MS_VEL, MS_PRESS, MS_WHEEL, MS_KEY, MS_RANDOM, MS_CYC, NMS };
static const char *const MSRC_NAME[NMS] = {"OFF",   "LFO", "MOD ENV", "VELOCITY", "PRESSURE",
                                           "WHEEL", "KEY", "RANDOM",  "CYC ENV"};
/* destinations: eight fixed ones, then any of these preset parameters (ASSIGN), across their whole range */
enum { MD_PITCH, MD_HARM, MD_TIMB, MD_MORPH, MD_CUTOFF, MD_RES, MD_LEVEL, MD_LRATE, NMD };
static const char *const MDST_NAME[NMD] = {"PITCH", "HARMONIC", "TIMBRE", "MORPH", "CUTOFF", "RESO", "LEVEL", "LFO RATE"};
static const struct { int8_t p; const char *name; } MODP[] = {
    {PR_GLIDE, "GLIDE"},    {PR_FINE, "FINE"},       {PR_KEYTRK, "KEY TRK"},  {PR_FENV, "ENV AMT"},
    {PR_FVEL, "VEL>CUT"},   {PR_AA, "AMP ATK"},      {PR_AD, "AMP DEC"},      {PR_AS, "AMP SUS"},
    {PR_AR, "AMP REL"},     {PR_MA, "MOD ATK"},      {PR_MD, "MOD DEC"},      {PR_MS, "MOD SUS"},
    {PR_MR, "MOD REL"},     {PR_CRISE, "CYC RISE"},  {PR_CFALL, "CYC FALL"},  {PR_CHOLD, "CYC HOLD"},
    {PR_RMIX, "REV MIX"},   {PR_RSIZE, "REV SIZE"},  {PR_RDECAY, "REV DEC"},  {PR_RTONE, "REV TONE"},
    {PR_DMIX, "DLY MIX"},   {PR_DTIME, "DLY TIME"},  {PR_DFB, "DLY FB"},
    {PR_XA, "FX A"},        {PR_XB, "FX B"},         {PR_XMIX, "FX MIX"},   /* (v0.4: only ever added at the end) */
};
#define NMODP ((int)(sizeof MODP / sizeof MODP[0]))
#define NMDST (NMD + NMODP)

typedef struct {
    const char *label;                   /* on the knob row (8 characters at most) */
    const char *id;                      /* for the host simulator's "expect" */
    int16_t lo, hi, def;
    uint8_t fmt;
    uint8_t cc;                          /* MIDI CC that sets it (0: none) */
} param_t;

static const param_t PARAM[NPARAM] = {
    [PR_ENGINE] = {"ENGINE", "engine", 0, 15, 0, F_ENGINE, 19},
    [PR_HARM] = {"HARMONIC", "harm", 0, 127, 64, F_NUM, 16},
    [PR_TIMB] = {"TIMBRE", "timb", 0, 127, 64, F_NUM, 17},
    [PR_MORPH] = {"MORPH", "morph", 0, 127, 64, F_NUM, 18},
    [PR_COARSE] = {"COARSE", "coarse", -24, 24, 0, F_SEMI, 20},
    [PR_FINE] = {"FINE", "fine", -50, 50, 0, F_CENT, 21},
    [PR_GLIDE] = {"GLIDE", "glide", 0, 127, 0, F_GLIDE, 5},
    [PR_VMODE] = {"MODE", "vmode", 0, 2, 0, F_VMODE, 0},
    [PR_BEND] = {"BEND", "bend", 1, 24, 2, F_SEMI, 0},
    [PR_FTYPE] = {"FILTER", "ftype", 0, 2, 0, F_FTYPE, 0},
    [PR_CUTOFF] = {"CUTOFF", "cutoff", 0, 127, 127, F_HZ, 74},
    [PR_RES] = {"RESO", "res", 0, 127, 0, F_NUM, 71},
    [PR_KEYTRK] = {"KEY TRK", "keytrk", 0, 127, 0, F_PCT, 78},
    [PR_FENV] = {"ENV AMT", "fenv", -64, 63, 0, F_SIGNED, 77},
    [PR_FVEL] = {"VEL>CUT", "fvel", 0, 127, 0, F_NUM, 0},
    [PR_AA] = {"ATTACK", "aa", 0, 127, 0, F_TIME, 73},
    [PR_AD] = {"DECAY", "ad", 0, 127, 70, F_TIME, 75},
    [PR_AS] = {"SUSTAIN", "as", 0, 127, 127, F_PCT, 76},
    [PR_AR] = {"RELEASE", "ar", 0, 127, 60, F_TIME, 72},
    [PR_AMODE] = {"AMP", "amode", 0, 1, 0, F_AMODE, 0},
    [PR_AVEL] = {"VEL>AMP", "avel", 0, 127, 80, F_NUM, 0},
    [PR_MA] = {"ATTACK", "ma", 0, 127, 0, F_TIME, 0},
    [PR_MD] = {"DECAY", "md", 0, 127, 70, F_TIME, 0},
    [PR_MS] = {"SUSTAIN", "ms", 0, 127, 0, F_PCT, 0},
    [PR_MR] = {"RELEASE", "mr", 0, 127, 60, F_TIME, 0},
    [PR_RMIX] = {"MIX", "rmix", 0, 127, 25, F_NUM, 91},
    [PR_RSIZE] = {"SIZE", "rsize", 0, 127, 90, F_NUM, 0},
    [PR_RDECAY] = {"DECAY", "rdecay", 0, 127, 76, F_RDECAY, 0},
    [PR_RTONE] = {"TONE", "rtone", 0, 127, 45, F_NUM, 0},
    [PR_DMIX] = {"MIX", "dmix", 0, 127, 0, F_NUM, 92},
    [PR_DTIME] = {"TIME", "dtime", 0, 127, 85, F_DTIME, 0},
    [PR_DFB] = {"FEEDBACK", "dfb", 0, 127, 55, F_NUM, 0},
    [PR_DSYNC] = {"SYNC", "dsync", 0, 1, 1, F_ONOFF, 0},
    [PR_LSHAPE] = {"SHAPE", "lshape", 0, 5, 0, F_LSHAPE, 23},
    [PR_LRATE] = {"RATE", "lrate", 0, 127, 64, F_LRATE, 22},
    [PR_LSYNC] = {"SYNC", "lsync", 0, 1, 0, F_ONOFF, 0},
    [PR_LRETRIG] = {"RETRIG", "lretrig", 0, 1, 0, F_RETRIG, 0},
    [PR_M1S] = {"SOURCE", "m1s", 0, NMS - 1, 0, F_MSRC, 0},
    [PR_M1D] = {"DEST", "m1d", 0, NMDST - 1, 0, F_MDST, 0},
    [PR_M1A] = {"AMOUNT", "m1a", -63, 63, 0, F_SIGNED, 24},
    [PR_M2S] = {"SOURCE", "m2s", 0, NMS - 1, 0, F_MSRC, 0},
    [PR_M2D] = {"DEST", "m2d", 0, NMDST - 1, 0, F_MDST, 0},
    [PR_M2A] = {"AMOUNT", "m2a", -63, 63, 0, F_SIGNED, 25},
    [PR_M3S] = {"SOURCE", "m3s", 0, NMS - 1, 0, F_MSRC, 0},
    [PR_M3D] = {"DEST", "m3d", 0, NMDST - 1, 0, F_MDST, 0},
    [PR_M3A] = {"AMOUNT", "m3a", -63, 63, 0, F_SIGNED, 26},
    [PR_M4S] = {"SOURCE", "m4s", 0, NMS - 1, 0, F_MSRC, 0},
    [PR_M4D] = {"DEST", "m4d", 0, NMDST - 1, 0, F_MDST, 0},
    [PR_M4A] = {"AMOUNT", "m4a", -63, 63, 0, F_SIGNED, 27},
    [PR_CMODE] = {"MODE", "cmode", 0, 2, 0, F_CMODE, 0},
    [PR_CRISE] = {"RISE", "crise", 0, 127, 40, F_TIME, 28},
    [PR_CFALL] = {"FALL", "cfall", 0, 127, 70, F_TIME, 29},
    [PR_CHOLD] = {"HOLD", "chold", 0, 127, 0, F_TIME, 0},
    [PR_M5S] = {"SOURCE", "m5s", 0, NMS - 1, 0, F_MSRC, 0},
    [PR_M5D] = {"DEST", "m5d", 0, NMDST - 1, 0, F_MDST, 0},
    [PR_M5A] = {"AMOUNT", "m5a", -63, 63, 0, F_SIGNED, 102},
    [PR_M6S] = {"SOURCE", "m6s", 0, NMS - 1, 0, F_MSRC, 0},
    [PR_M6D] = {"DEST", "m6d", 0, NMDST - 1, 0, F_MDST, 0},
    [PR_M6A] = {"AMOUNT", "m6a", -63, 63, 0, F_SIGNED, 103},
    [PR_M7S] = {"SOURCE", "m7s", 0, NMS - 1, 0, F_MSRC, 0},
    [PR_M7D] = {"DEST", "m7d", 0, NMDST - 1, 0, F_MDST, 0},
    [PR_M7A] = {"AMOUNT", "m7a", -63, 63, 0, F_SIGNED, 104},
    [PR_M8S] = {"SOURCE", "m8s", 0, NMS - 1, 0, F_MSRC, 0},
    [PR_M8D] = {"DEST", "m8d", 0, NMDST - 1, 0, F_MDST, 0},
    [PR_M8A] = {"AMOUNT", "m8a", -63, 63, 0, F_SIGNED, 105},
    [PR_XTYPE] = {"TYPE", "xtype", 0, 5, 0, F_XTYPE, 0},
    [PR_XA] = {"A", "xa", 0, 127, 50, F_XA, 94},      /* (labels by type: XLABEL) */
    [PR_XB] = {"B", "xb", 0, 127, 64, F_XB, 95},
    [PR_XMIX] = {"MIX", "xmix", 0, 127, 64, F_PCT, 93},
    [GL_CH] = {"MIDI CH", "ch", 0, 16, 0, F_CH, 0},
    [GL_PRESS] = {"PRESSURE", "press", 0, 4, 1, F_PRESS, 0},
    [GL_VCURVE] = {"VEL CRV", "vcurve", 0, 2, 1, F_CURVE, 0},
    [GL_TUNE] = {"TUNE", "tune", 430, 450, 440, F_HZ_A4, 0},
    [GL_MIDIOUT] = {"MIDI OUT", "midiout", 0, 1, 1, F_ONOFF, 0},
    [GL_CLOCK] = {"CLOCK", "clock", 0, 1, 0, F_CLOCK, 0},
    [GL_PC] = {"PROG CHG", "pc", 0, 1, 1, F_ONOFF, 0},
    [GL_LOCAL] = {"LOCAL", "local", 0, 1, 1, F_ONOFF, 0},
    [GL_SPEAKER] = {"SPEAKER", "speaker", 0, 1, 1, F_ONOFF, 0},
    [PL_AMODE] = {"MODE", "arpmode", 0, 4, 0, F_ARPMODE, 0},
    [PL_AOCT] = {"OCTAVES", "arpoct", 1, 4, 1, F_NUM, 0},
    [PL_ARATE] = {"RATE", "arprate", 0, 5, 3, F_SDIV, 0},
    [PL_AGATE] = {"GATE", "arpgate", 5, 100, 50, F_PCT100, 0},
    [PL_AHOLD] = {"HOLD", "arphold", 0, 1, 0, F_ONOFF, 0},
    [PL_ASWING] = {"SWING", "arpswing", 50, 75, 50, F_PCT100, 0},
    [PL_SLEN] = {"LENGTH", "slen", 1, 64, 16, F_NUM, 0},
    [PL_SRATE] = {"RATE", "srate", 0, 5, 3, F_SDIV, 0},
    [PL_SSWING] = {"SWING", "sswing", 50, 75, 50, F_PCT100, 0},
    [PL_SGATE] = {"GATE", "sgate", 5, 100, 60, F_PCT100, 0},
    [PL_SPAT] = {"PATTERN", "spat", 1, 16, 1, F_NUM, 0},
    [PL_STRANS] = {"TRANSPOS", "strans", -24, 24, 0, F_SEMI, 0},
    [PL_GROOT] = {"ROOT", "groot", 0, 11, 9, F_ROOT, 0},
    [PL_GSCALE] = {"SCALE", "gscale", 0, 7, 0, F_SCALE, 0},
    [PL_GDENS] = {"DENSITY", "gdens", 0, 100, 60, F_PCT100, 0},
    [PL_GSEED] = {"SEED", "gseed", 1, 999, 1, F_NUM, 0},
    [PL_GSPREAD] = {"SPREAD", "gspread", 0, 100, 40, F_PCT100, 0},
    [PL_GSLIDE] = {"SLIDE", "gslide", 0, 100, 20, F_PCT100, 0},
    [PL_GACC] = {"ACCENT", "gacc", 0, 100, 30, F_PCT100, 0},
    [PL_GOCT] = {"OCTAVE", "goct", 1, 5, 3, F_NUM, 0},
};

/* the patterns' (v0.4) */
enum { AM_UP, AM_DOWN, AM_UPDN, AM_RANDOM, AM_ORDER };
static const char *const ARPMODE_NAME[5] = {"UP", "DOWN", "UP/DN", "RANDOM", "ORDER"};
#define NSDIV 6                          /* a step's length: 24ths of a quarter (MIDI clocks) */
static const char *const SDIV_NAME[NSDIV] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const uint8_t SDIV_TICKS[NSDIV] = {24, 12, 8, 6, 4, 3};
static const char *const ROOT_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
#define NGSCALE 8                        /* GENERATE's scales (FM-PLAITS's): a count, then the degrees */
static const char *const GSCALE_NAME[NGSCALE] = {"MINOR", "PHRYGIAN", "DORIAN", "MAJOR", "PENTA MIN", "PENTA MAJ",
                                                  "WHOLE", "CHROMATIC"};
static const uint8_t GSCALE[NGSCALE][13] = {
    {7, 0, 2, 3, 5, 7, 8, 10}, {7, 0, 1, 3, 5, 7, 8, 10}, {7, 0, 2, 3, 5, 7, 9, 10},
    {7, 0, 2, 4, 5, 7, 9, 11}, {5, 0, 3, 5, 7, 10},       {5, 0, 2, 4, 7, 9},
    {6, 0, 2, 4, 6, 8, 10},    {12, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};

static const char *const VMODE_NAME[3] = {"MONO", "LEGATO", "POLY"};
static const char *const FTYPE_NAME[3] = {"LP", "BP", "HP"};
static const char *const AMODE_NAME[2] = {"ADSR", "LPG"};
static const char *const PRESS_NAME[5] = {"OFF", "TIMBRE", "MORPH", "CUTOFF", "VIBRATO"};
static const char *const CURVE_NAME[3] = {"SOFT", "LINEAR", "HARD"};
static const char *const CLOCK_NAME[2] = {"AUTO", "INT"};
enum { LS_SINE, LS_TRI, LS_SAW, LS_SQUARE, LS_SH, LS_DRIFT };
static const char *const LSHAPE_NAME[6] = {"SINE", "TRI", "SAW", "SQUARE", "S&H", "DRIFT"};
static const char *const RETRIG_NAME[2] = {"FREE", "KEY"};
enum { CM_ENV, CM_LOOP, CM_RUN };
static const char *const CMODE_NAME[3] = {"ENV", "LOOP", "RUN"};
/* the insert's types (fpl_audio.h FPL_INS_*), what A and B are for each, and a line about it */
static const char *const XTYPE_NAME[6] = {"OFF", "CHORUS", "PHASER", "FLANGER", "DRIVE", "CRUSH"};
static const char *const XLABEL[6][2] = {{"A", "B"},          {"RATE", "DEPTH"}, {"RATE", "FEEDBACK"},
                                          {"RATE", "FEEDBACK"}, {"DRIVE", "TONE"}, {"BITS", "RATE"}};
static const char *const XABOUT[6] = {"OFF: THE VOICE STRAIGHT TO THE DELAY",
                                      "TWO VOICES SWEEPING, WIDE",
                                      "FOUR ALL-PASS STAGES A SIDE, SWEPT",
                                      "A SHORT ECHO SWEPT, FED BACK",
                                      "A SOFT CLIP, THEN A TONE FILTER",
                                      "FEWER BITS, A LOWER SAMPLE RATE"};
/* the LFO's synced rates: one cycle in quarter notes */
#define NLDIV 12
static const char *const LDIV_NAME[NLDIV] = {"8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/4T", "1/8", "1/8T",
                                             "1/16", "1/16T", "1/32"};
static const float LDIV_Q[NLDIV] = {32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f, 0.25f,
                                    1.0f / 6.0f, 0.125f};
/* the delay's synced times, in quarter notes */
#define NDIV 12
static const char *const DIV_NAME[NDIV] = {"1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4",
                                           "1/2T", "1/4D", "1/2"};
static const float DIV_Q[NDIV] = {0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.375f, 0.5f, 2.0f / 3.0f, 0.75f, 1.0f,
                                  4.0f / 3.0f, 1.5f, 2.0f};

/* ------------------------------------------------------------------ pages --- */
enum { PG_HOME, PG_OSC, PG_FILTER, PG_AMP, PG_MOD, PG_REVERB, PG_DELAY, PG_GLOBAL, PG_MIDI, PG_LFO, PG_MATRIX, PG_CYC,
       PG_ARP, PG_SEQ, PG_GEN, PG_EFFECT, PG_SAVE, NPAGES };
typedef struct {
    const char *name;
    int8_t k[4], s[4];                   /* the parameters on K1..K4, and with SEL held (-1: none) */
} page_t;
static const page_t PAGE[NPAGES] = {
    [PG_HOME] = {"HOME", {PR_HARM, PR_TIMB, PR_MORPH, PR_CUTOFF}, {PR_RES, PR_FENV, PR_GLIDE, PR_RMIX}},
    [PG_OSC] = {"OSCILLATOR", {PR_COARSE, PR_FINE, PR_GLIDE, PR_VMODE}, {PR_BEND, -1, -1, -1}},
    [PG_FILTER] = {"FILTER", {PR_FTYPE, PR_CUTOFF, PR_RES, PR_KEYTRK}, {PR_FENV, PR_FVEL, -1, -1}},
    [PG_AMP] = {"AMP ENV", {PR_AA, PR_AD, PR_AS, PR_AR}, {PR_AMODE, PR_AVEL, -1, -1}},
    [PG_MOD] = {"MOD ENV", {PR_MA, PR_MD, PR_MS, PR_MR}, {-1, -1, -1, -1}},
    [PG_REVERB] = {"REVERB", {PR_RMIX, PR_RSIZE, PR_RDECAY, PR_RTONE}, {-1, -1, -1, -1}},
    [PG_DELAY] = {"DELAY", {PR_DMIX, PR_DTIME, PR_DFB, PR_DSYNC}, {-1, -1, -1, -1}},
    [PG_GLOBAL] = {"GLOBAL", {GL_CH, GL_PRESS, GL_VCURVE, GL_TUNE}, {GL_SPEAKER, -1, -1, -1}},
    [PG_MIDI] = {"MIDI", {GL_MIDIOUT, GL_CLOCK, GL_PC, GL_LOCAL}, {-1, -1, -1, -1}},
    [PG_LFO] = {"LFO", {PR_LSHAPE, PR_LRATE, PR_LSYNC, PR_LRETRIG}, {-1, -1, -1, -1}},
    /* MATRIX: K1 picks the slot (app.c), K2..K4 its source, destination and amount: slot 1's here (MSLOT_P) */
    [PG_MATRIX] = {"MATRIX", {-1, PR_M1S, PR_M1D, PR_M1A}, {-1, -1, -1, -1}},
    [PG_CYC] = {"CYC ENV", {PR_CMODE, PR_CRISE, PR_CFALL, PR_CHOLD}, {-1, -1, -1, -1}},
    [PG_ARP] = {"ARP", {PL_AMODE, PL_AOCT, PL_ARATE, PL_AGATE}, {PL_AHOLD, PL_ASWING, -1, -1}},
    [PG_SEQ] = {"SEQUENCER", {PL_SLEN, PL_SRATE, PL_SSWING, PL_SGATE}, {PL_SPAT, PL_STRANS, -1, -1}},
    [PG_GEN] = {"GENERATE", {PL_GROOT, PL_GSCALE, PL_GDENS, PL_GSEED}, {PL_GSPREAD, PL_GSLIDE, PL_GACC, PL_GOCT}},
    [PG_EFFECT] = {"EFFECT", {PR_XTYPE, PR_XA, PR_XB, PR_XMIX}, {-1, -1, -1, -1}},
    [PG_SAVE] = {"SAVE", {-1, -1, -1, -1}, {-1, -1, -1, -1}},
};

/* ----------------------------------------------------------- the factory --- */
/* A factory preset: a name and the values that differ from the defaults (PARAM[].def), as {parameter, value} pairs
 * ending with {-1, 0}. Slots 1..NFACTORY hold them until the player saves over one; the rest start as INIT. */
typedef struct {
    const char *name;
    int16_t set[24][2];
} factory_t;

static const factory_t FACTORY[] = {
    {"SOFT SAW", {{PR_VMODE, 2}, {PR_ENGINE, 0}, {PR_HARM, 70}, {PR_TIMB, 30}, {PR_CUTOFF, 80}, {PR_RES, 30}, {PR_FENV, 24},
                  {PR_MD, 60}, {PR_AA, 10}, {PR_AR, 70}, {-1, 0}}},
    {"RUBBER BASS", {{PR_ENGINE, 0}, {PR_HARM, 20}, {PR_TIMB, 100}, {PR_COARSE, -12}, {PR_CUTOFF, 45}, {PR_RES, 70},
                     {PR_FENV, 40}, {PR_MD, 50}, {PR_AS, 90}, {PR_AR, 30}, {PR_GLIDE, 40}, {PR_VMODE, 1},
                     {PR_RMIX, 5}, {-1, 0}}},
    {"FOLD LEAD", {{PR_ENGINE, 1}, {PR_HARM, 60}, {PR_TIMB, 80}, {PR_MORPH, 40}, {PR_GLIDE, 30}, {PR_VMODE, 1},
                   {PR_CUTOFF, 100}, {PR_DMIX, 35}, {PR_DTIME, 60}, {PR_XTYPE, 4}, {PR_XA, 55}, {PR_XB, 70},
                   {PR_XMIX, 90}, {-1, 0}}},
    {"FM BELL", {{PR_VMODE, 2}, {PR_ENGINE, 2}, {PR_HARM, 90}, {PR_TIMB, 70}, {PR_MORPH, 20}, {PR_AD, 95}, {PR_AS, 0},
                 {PR_AR, 95}, {PR_RMIX, 50}, {PR_RSIZE, 110}, {-1, 0}}},
    {"GRAIN CHOIR", {{PR_VMODE, 2}, {PR_ENGINE, 3}, {PR_HARM, 50}, {PR_TIMB, 60}, {PR_MORPH, 80}, {PR_AA, 70}, {PR_AR, 90},
                     {PR_RMIX, 70}, {PR_RDECAY, 100}, {-1, 0}}},
    /* drawbars 16', 8', 5 1/3', 4' (the CHORDS engine's octave-and-fifth stack, its organ wave), no velocity, a
     * quick release, and a slow-Leslie wobble: the LFO at 6.5 Hz on pitch (about 15 cents) and level */
    {"ORGAN", {{PR_VMODE, 2}, {PR_ENGINE, 6}, {PR_HARM, 0}, {PR_TIMB, 0}, {PR_MORPH, 127}, {PR_AR, 40}, {PR_AVEL, 0},
               {PR_LRATE, 96}, {PR_M1S, MS_LFO}, {PR_M1D, MD_PITCH}, {PR_M1A, 5}, {PR_M2S, MS_LFO},
               {PR_M2D, MD_LEVEL}, {PR_M2A, 14}, {PR_RMIX, 30}, {PR_RSIZE, 70}, {-1, 0}}},
    {"WAVE SWEEP", {{PR_VMODE, 2}, {PR_ENGINE, 5}, {PR_HARM, 60}, {PR_TIMB, 20}, {PR_MORPH, 50}, {PR_CUTOFF, 70}, {PR_RES, 50},
                    {PR_FENV, 40}, {PR_MA, 80}, {PR_MD, 100}, {PR_MS, 40}, {PR_AA, 40}, {PR_LRATE, 30},
                    {PR_M1S, MS_LFO}, {PR_M1D, MD_MORPH}, {PR_M1A, 40}, {PR_XTYPE, 2}, {PR_XA, 30}, {PR_XB, 80},
                    {PR_XMIX, 100}, {-1, 0}}},
    {"CHORD STAB", {{PR_ENGINE, 6}, {PR_HARM, 40}, {PR_TIMB, 70}, {PR_AD, 55}, {PR_AS, 0}, {PR_AR, 50},
                    {PR_DMIX, 40}, {PR_DTIME, 70}, {PR_RMIX, 35}, {-1, 0}}},
    {"VOWELS", {{PR_ENGINE, 7}, {PR_HARM, 50}, {PR_TIMB, 60}, {PR_MORPH, 30}, {PR_GLIDE, 25}, {PR_VMODE, 1},
                {PR_RMIX, 40}, {PR_LSHAPE, LS_DRIFT}, {PR_LRATE, 55}, {PR_M1S, MS_LFO}, {PR_M1D, MD_TIMB},
                {PR_M1A, 35}, {-1, 0}}},
    {"SWARM PAD", {{PR_VMODE, 2}, {PR_ENGINE, 8}, {PR_HARM, 80}, {PR_TIMB, 50}, {PR_MORPH, 60}, {PR_CUTOFF, 90}, {PR_AA, 85},
                   {PR_AR, 100}, {PR_RMIX, 80}, {PR_RSIZE, 120}, {PR_RDECAY, 105}, {PR_LSHAPE, LS_TRI},
                   {PR_LRATE, 40}, {PR_M1S, MS_LFO}, {PR_M1D, MD_CUTOFF}, {PR_M1A, 30}, {PR_XTYPE, 1},
                   {PR_XA, 35}, {PR_XB, 90}, {PR_XMIX, 90}, {-1, 0}}},
    {"WIND", {{PR_ENGINE, 9}, {PR_HARM, 70}, {PR_TIMB, 60}, {PR_MORPH, 90}, {PR_AA, 80}, {PR_AR, 100},
              {PR_RMIX, 60}, {-1, 0}}},
    /* drops for as long as a key is held: PARTICLES' impacts, sparse (TIMBRE: about 25 a second) and ringing
     * (MORPH), scattered in pitch (HARMONICS); a drifting LFO for gusts; a big room and an echo */
    {"RAIN DROPS", {{PR_ENGINE, 10}, {PR_HARM, 60}, {PR_TIMB, 18}, {PR_MORPH, 122}, {PR_AS, 127}, {PR_AR, 95},
                    {PR_CUTOFF, 122}, {PR_LSHAPE, LS_DRIFT}, {PR_LRATE, 40}, {PR_M1S, MS_LFO}, {PR_M1D, MD_TIMB},
                    {PR_M1A, 30}, {PR_RMIX, 70}, {PR_RSIZE, 110}, {PR_RDECAY, 95}, {PR_DMIX, 30}, {PR_DTIME, 70},
                    {-1, 0}}},
    {"PLUCKED", {{PR_VMODE, 2}, {PR_ENGINE, 11}, {PR_HARM, 60}, {PR_TIMB, 70}, {PR_MORPH, 80}, {PR_AMODE, 1}, {PR_AS, 0}, {PR_AD, 85},
                 {PR_RMIX, 35}, {-1, 0}}},
    {"MALLET", {{PR_VMODE, 2}, {PR_ENGINE, 12}, {PR_HARM, 40}, {PR_TIMB, 60}, {PR_MORPH, 60}, {PR_AMODE, 1}, {PR_AS, 0}, {PR_AD, 90},
                {PR_RMIX, 40}, {-1, 0}}},
    {"PHASE KEYS", {{PR_VMODE, 2}, {PR_ENGINE, 13}, {PR_HARM, 50}, {PR_TIMB, 50}, {PR_MORPH, 30}, {PR_AD, 80}, {PR_AS, 50},
                    {PR_DMIX, 25}, {-1, 0}}},
    {"TERRAIN", {{PR_ENGINE, 14}, {PR_HARM, 60}, {PR_TIMB, 40}, {PR_MORPH, 70}, {PR_CUTOFF, 95}, {PR_RES, 40},
                 {PR_FENV, 20}, {PR_RMIX, 40}, {-1, 0}}},
    {"CHIP ARP", {{PR_ENGINE, 15}, {PR_HARM, 50}, {PR_TIMB, 60}, {PR_MORPH, 40}, {PR_AR, 20}, {PR_DMIX, 30},
                  {PR_DTIME, 55}, {PR_XTYPE, 5}, {PR_XA, 75}, {PR_XB, 45}, {PR_XMIX, 110}, {-1, 0}}},
    /* dubstep: the LFO synced at 1/16 (8 Hz at 120 BPM), restarted by each note, sweeping a resonant filter deep */
    {"WOBBLE", {{PR_ENGINE, 0}, {PR_HARM, 30}, {PR_TIMB, 90}, {PR_COARSE, -12}, {PR_CUTOFF, 40}, {PR_RES, 85},
                {PR_LSYNC, 1}, {PR_LRATE, 100}, {PR_LRETRIG, 1}, {PR_M1S, MS_LFO}, {PR_M1D, MD_CUTOFF}, {PR_M1A, 55},
                {PR_RMIX, 10}, {-1, 0}}},
    {"S&H BLIPS", {{PR_ENGINE, 2}, {PR_HARM, 70}, {PR_TIMB, 50}, {PR_LSHAPE, LS_SH}, {PR_LSYNC, 1}, {PR_LRATE, 90},
                   {PR_M1S, MS_LFO}, {PR_M1D, MD_TIMB}, {PR_M1A, 50}, {PR_M2S, MS_LFO}, {PR_M2D, MD_CUTOFF},
                   {PR_M2A, 25}, {PR_DMIX, 40}, {PR_DTIME, 70}, {-1, 0}}},
    {"CYCLE PLUCK", {{PR_ENGINE, 6}, {PR_HARM, 60}, {PR_TIMB, 50}, {PR_CUTOFF, 60}, {PR_RES, 60}, {PR_CMODE, CM_LOOP},
                     {PR_CRISE, 20}, {PR_CFALL, 75}, {PR_M1S, MS_CYC}, {PR_M1D, MD_CUTOFF}, {PR_M1A, 45}, {PR_M2S, MS_LFO},
                     {PR_M2D, NMD + 20}, {PR_M2A, 30}, {PR_DTIME, 70}, {PR_RMIX, 35}, {-1, 0}}},
    {"PRESSURE PAD", {{PR_VMODE, 2}, {PR_ENGINE, 5}, {PR_HARM, 40}, {PR_TIMB, 30}, {PR_AA, 75}, {PR_AR, 95}, {PR_CUTOFF, 70},
                      {PR_M1S, MS_PRESS}, {PR_M1D, MD_CUTOFF}, {PR_M1A, 50}, {PR_M2S, MS_PRESS}, {PR_M2D, MD_MORPH},
                      {PR_M2A, 40}, {PR_M3S, MS_RANDOM}, {PR_M3D, MD_HARM}, {PR_M3A, 20}, {PR_RMIX, 60}, {-1, 0}}},
};
#define NFACTORY ((int)(sizeof FACTORY / sizeof FACTORY[0]))
