/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 psjostrom */
/* The instrument (dimma.h). One compilation unit, -O2. */
#include "dimma.h"
#include "fastmath.h"

#if defined EN_HOST || defined PLAT_HOST
#define EN_POOL
#else
#define EN_POOL __attribute__((section(".pool")))
#endif
#define BARRIER() __asm__ volatile("" ::: "memory")

const char *const EN_NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
const char *const EN_MODE_NAME[EN_NMODES] = {"Major", "Dorian", "Phrygian", "Lydian", "Mixolyd.", "Minor",
                                             "Pent maj", "Pent min"};
#define B(a, b, c, d, e, f, g) (1u << (a) | 1u << (b) | 1u << (c) | 1u << (d) | 1u << (e) | 1u << (f) | 1u << (g))
const uint16_t EN_MODE_POOL[EN_NMODES] = {
    B(0, 2, 4, 5, 7, 9, 11), B(0, 2, 3, 5, 7, 9, 10), B(0, 1, 3, 5, 7, 8, 10), B(0, 2, 4, 6, 7, 9, 11),
    B(0, 2, 4, 5, 7, 9, 10), B(0, 2, 3, 5, 7, 8, 10), B(0, 2, 4, 7, 9, 9, 9),  B(0, 3, 5, 7, 10, 10, 10)};
#undef B

static const en_param_t PARAMS[P_NPARAMS] = {
    {"Build", 0, 100, 25}, {"Arc", 0, 3, 0}, {"Tempo", 50, 140, 60}, {"Vary", 0, 100, 60},
    {"Key", 0, 11, 4}, {"Scale", 0, EN_NMODES - 1, MODE_AEOLIAN}, {"Chords", 0, EN_NLOOPS, 4}, {"Bars", 0, 3, 1},
    {"Bass voice", 0, EN_NVBASS - 1, 0}, {"Pad voice", 0, EN_NVPAD - 1, 0}, {"Top voice", 0, EN_NVTOP - 1, 0},
    {"Lead voice", 0, EN_NVLEAD - 1, 0},
    {"Bass", 0, 100, 52}, {"Pad", 0, 100, 56}, {"Top", 0, 100, 46}, {"Lead", 0, 100, 73},
    {"Warmth", 0, 100, 40}, {"Growl", 0, 100, 10}, {"Pulse", 0, 100, 15},
    {"Glide", 0, 100, 45}, {"Tone", 0, 100, 40}, {"Octave", -2, 2, 0},
    {"Echo", 0, 100, 35}, {"Echo time", 0, 4, 3}, {"Repeats", 0, 100, 45}, {"Reverb", 0, 100, 75},
    {"Tune", -50, 50, 0}, {"Alone", 0, 1, 0}, {"Chord 1", 0, 7, 1}, {"Chord 2", 0, 7, 6}, {"Chord 3", 0, 7, 0},
    {"Chord 4", 0, 7, 0},
    {"Size", 0, 100, 88}, {"Swell", 0, 100, 85}, {"Colour", 0, 1, 1}, {"Rate", 0, 1, 0}, {"Tremolo", 0, 100, 0},
    {"Pad chorus", 0, 100, 50}, {"Top chorus", 0, 100, 50}, {"Lead chorus", 0, 100, 35}, {"Bass chorus", 0, 100, 0}, {"Top tone", 0, 100, 50},
};
const en_param_t *en_param_info(int i) { return (i >= 0 && i < P_NPARAMS) ? &PARAMS[i] : &PARAMS[0]; }
int en_param_global(int i) { return i == P_ROOT || i == P_LOCT || (i >= P_TUNE && i <= P_C4); }

/* the ready-made loops, as scale degrees: in a minor key, 5 is VI and 6 is VII */
static const struct {
    uint8_t n, d[EN_NSLOT];
} LOOPS[EN_NLOOPS] = {
    {1, {0}},          {2, {0, 5}},       {2, {0, 6}},       {2, {0, 3}},
    {4, {0, 5, 2, 6}}, {4, {0, 2, 6, 3}}, {4, {0, 3, 5, 4}}, {4, {5, 6, 0, 0}},
    {4, {0, 6, 5, 6}}, {4, {0, 4, 5, 3}}, {4, {5, 3, 0, 4}}, {3, {0, 3, 4}},
    {4, {0, 3, 5, 3}},
};
int en_loop_slots(const int16_t *p, uint8_t *deg)
{
    int l = p[P_LOOP], i, n = 0;
    if (l >= 0 && l < EN_NLOOPS) {
        for (i = 0; i < LOOPS[l].n; i++)
            deg[i] = LOOPS[l].d[i];
        return LOOPS[l].n;
    }
    for (i = 0; i < EN_NSLOT; i++)               /* the player's own: the chords set, in order */
        if (p[P_C1 + i] >= 1 && p[P_C1 + i] <= 7)
            deg[n++] = (uint8_t)(p[P_C1 + i] - 1);
    if (!n)
        deg[n++] = 0;
    return n;
}

/* the moods: eight recipes for everything but the player's parameters (en_param_global: those columns are not
 * read). Each has its own scale, loop and band: the bass, the pad, the top and the lead (VB_, VP_, VT_, VL_). Colour:
 * 0 the chord's three notes, 1 its seventh too. Rate: the pulse, 0 in quarters, 1 in eighths. */
/*              Bld Arc Tem Var  Key Scale Lop Bar  Band                                   Bas Pad Top Lea
 *              War Gro Pul  Gli Ton Oct  Ech ET Rep Rev  Tun Aln C1 C2 C3 C4  Siz Swe Col Rat Tre  Chorus: pad, top, lead, bass  TTone */
static const struct {
    const char *name;
    int16_t v[P_NPARAMS];
} PIECES[EN_NPIECES] = {
    {"Hollow", {25, 0, 60, 60,  0, MODE_DORIAN, 11, 1,  VB_SUB, VP_HOLLOW, VT_SHIMMER, VL_SAW,  52, 56, 46, 73,
                40, 11, 15,  45, 40, 0,  35, 3, 45, 75,  0, 0, 0, 0, 0, 0,  88, 85, 1, 0, 0,  50, 50, 35, 0,  50}},
    {"Halo",   {35, 0, 66, 60,  0, MODE_IONIAN, 12, 1,  VB_SUB, VP_CHOIR, VT_SHIMMER, VL_WHISTLE,  46, 60, 56, 77,
                55, 7, 10,  35, 55, 0,  45, 2, 50, 80,  0, 0, 0, 0, 0, 0,  90, 70, 1, 0, 25,  70, 70, 55, 0,  50}},
    {"Rise",   {20, 2, 76, 60,  0, MODE_AEOLIAN, 4, 1,  VB_PULSE, VP_SAW, VT_ARP, VL_SAW,  52, 56, 54, 77,
                45, 38, 55,  30, 50, 0,  40, 1, 45, 70,  0, 0, 0, 0, 0, 0,  82, 45, 0, 1, 80,  40, 40, 25, 0,  50}},
    {"Summit", {15, 3, 68, 60,  0, MODE_AEOLIAN, 7, 1,  VB_REESE, VP_STRINGS, VT_SHIMMER, VL_BOWED,  56, 56, 58, 80,
                40, 51, 30,  35, 50, 0,  40, 3, 50, 75,  0, 0, 0, 0, 0, 0,  88, 55, 0, 1, 100,  45, 45, 30, 0,  50}},
    {"March",  {40, 1, 92, 60,  0, MODE_AEOLIAN, 8, 1,  VB_PLUCK, VP_HOLLOW, VT_ARP, VL_BRASS,  58, 54, 48, 72,
                50, 30, 65,  20, 55, 0,  45, 1, 50, 60,  0, 0, 0, 0, 0, 0,  75, 30, 0, 1, 60,  40, 40, 25, 0,  50}},
    {"Ember",  {35, 0, 56, 60,  0, MODE_AEOLIAN, 9, 1,  VB_REESE, VP_ORGAN, VT_BELLS, VL_WHISTLE,  54, 58, 50, 69,
                35, 50, 25,  60, 30, 0,  35, 3, 45, 70,  0, 0, 0, 0, 0, 0,  85, 70, 1, 0, 0,  65, 65, 50, 0,  50}},
    {"Abyss",  {30, 3, 50, 60,  0, MODE_AEOLIAN, 1, 2,  VB_SUB, VP_CHOIR, VT_BELLS, VL_BOWED,  64, 46, 36, 65,
                15, 57, 40,  70, 25, 0,  30, 4, 40, 75,  0, 0, 0, 0, 0, 0,  92, 80, 0, 0, 0,  55, 55, 40, 0,  50}},
    {"Static", {45, 2, 62, 60,  0, MODE_DORIAN, 5, 0,  VB_PLUCK, VP_ORGAN, VT_BELLS, VL_BRASS,  54, 56, 52, 70,
                30, 55, 50,  50, 40, 0,  50, 1, 60, 65,  0, 0, 0, 0, 0, 0,  85, 50, 0, 1, 90,  50, 50, 35, 60,  50}},
};

const char *en_piece_name(int i) { return PIECES[(unsigned)i < EN_NPIECES ? i : 0].name; }
void en_piece(int i, int16_t *par)
{
    int p;
    i = (unsigned)i < EN_NPIECES ? i : 0;
    for (p = 0; p < P_NPARAMS; p++)
        if (!en_param_global(p))
            par[p] = PIECES[i].v[p];
}

static const char *const ETIME_NAME[5] = {"1/8", "1/8.", "1/4", "1/4.", "1/2"};
static const float ETIME_BEATS[5] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
static const char *const ARC_NAME[4] = {"Off", "Short", "Medium", "Long"};
static const uint8_t BARS[4] = {1, 2, 4, 8};

static char *itoa_s(int v, char *b)
{
    char t[8];
    int n = 0, neg = v < 0;
    if (neg)
        v = -v;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v && n < 6);
    if (neg)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
    return b;
}

static const char *const VBASS_NAME[EN_NVBASS] = {"Sub", "Pulse", "Reese", "Pluck"};
static const char *const VPAD_NAME[EN_NVPAD] = {"Saw", "Hollow", "Strings", "Organ", "Choir"};
static const char *const VTOP_NAME[EN_NVTOP] = {"Shimmer", "Arp", "Bells"};
static const char *const VLEAD_NAME[EN_NVLEAD] = {"Saw", "Bowed", "Whistle", "Brass"};
void en_param_text(int i, int v, char *b)
{
    const char *s = 0;
    if (i == P_ETIME)
        s = ETIME_NAME[(unsigned)v < 5u ? v : 0];
    else if (i == P_ARC)
        s = ARC_NAME[(unsigned)v < 4u ? v : 0];
    else if (i == P_ALONE)
        s = v ? "On" : "Off";
    else if (i == P_MODE)
        s = EN_MODE_NAME[(unsigned)v < EN_NMODES ? v : 0];
    else if (i == P_ROOT)
        s = EN_NOTE_NAME[(unsigned)v < 12u ? v : 0];
    else if (i == P_VBASS)
        s = VBASS_NAME[(unsigned)v < EN_NVBASS ? v : 0];
    else if (i == P_VPAD)
        s = VPAD_NAME[(unsigned)v < EN_NVPAD ? v : 0];
    else if (i == P_VTOP)
        s = VTOP_NAME[(unsigned)v < EN_NVTOP ? v : 0];
    else if (i == P_VLEAD)
        s = VLEAD_NAME[(unsigned)v < EN_NVLEAD ? v : 0];
    if (s) {
        int k = 0;
        while (s[k] && k < 9) {
            b[k] = s[k];
            k++;
        }
        b[k] = 0;
        return;
    }
    if (i == P_BARS)
        v = BARS[(unsigned)v < 4u ? v : 0];
    if ((i == P_TUNE || i == P_LOCT) && v > 0)
        *b++ = '+';
    itoa_s(v, b);
}

/* ------------------------------------------------------- the pure parts --- */
int en_scale(uint32_t pool, int *steps)
{
    int i, m = 0;
    pool |= 1u;
    for (i = 0; i < 12; i++)
        if (pool >> i & 1u)
            steps[m++] = i;
    return m;
}

int en_chord_tones(uint32_t pool, int root, int deg, int *pcs)
{
    static const uint8_t OFF[7] = {0, 2, 4, 6, 1, 3, 5};   /* stacked thirds, then what's left */
    int st[12], m = en_scale(pool, st), want, n = 0, i, j;
    want = m >= 6 ? 4 : 3;
    deg = ((deg % m) + m) % m;
    for (i = 0; i < 7 && n < want; i++) {
        int pc = (root + st[(deg + OFF[i]) % m]) % 12, dup = 0;
        for (j = 0; j < n; j++)
            dup |= pcs[j] == pc;
        if (!dup)
            pcs[n++] = pc;
    }
    return n;
}

static int nearest(int from, int pc, int lo, int hi)    /* the note of class pc nearest from, in lo..hi */
{
    int n = from + ((pc - from) % 12 + 12) % 12;          /* at or above */
    if (n - from > 6)
        n -= 12;
    while (n < lo)
        n += 12;
    while (n > hi)
        n -= 12;
    return n;
}

void en_voice_lead(const int *from, const int *pcs, int nt, int *to, int lo, int hi)
{
    static const uint8_t PERM[24][4] = {
        {0, 1, 2, 3}, {0, 1, 3, 2}, {0, 2, 1, 3}, {0, 2, 3, 1}, {0, 3, 1, 2}, {0, 3, 2, 1},
        {1, 0, 2, 3}, {1, 0, 3, 2}, {1, 2, 0, 3}, {1, 2, 3, 0}, {1, 3, 0, 2}, {1, 3, 2, 0},
        {2, 0, 1, 3}, {2, 0, 3, 1}, {2, 1, 0, 3}, {2, 1, 3, 0}, {2, 3, 0, 1}, {2, 3, 1, 0},
        {3, 0, 1, 2}, {3, 0, 2, 1}, {3, 1, 0, 2}, {3, 1, 2, 0}, {3, 2, 0, 1}, {3, 2, 1, 0}};
    int t[4], p, v, best = 1 << 30;
    for (v = 0; v < 4; v++)
        t[v] = pcs[v < nt ? v : 0];                        /* three tones: the root doubled */
    for (p = 0; p < 24; p++) {
        int c = 0, n[4], a, b;
        for (v = 0; v < 4; v++) {
            n[v] = nearest(from[v], t[PERM[p][v]], lo, hi);
            c += n[v] > from[v] ? n[v] - from[v] : from[v] - n[v];
        }
        for (a = 0; a < 4; a++)                            /* no two voices on one note */
            for (b = a + 1; b < 4; b++)
                if (n[a] == n[b])
                    c += 40;
        if (c < best) {
            best = c;
            for (v = 0; v < 4; v++)
                to[v] = n[v];
        }
    }
}

const char *en_chord_name(const int *pcs, int n, char *buf)
{
    uint32_t iv = 0;
    int i, k = 0, third, fifth;
    const char *q = "", *r = EN_NOTE_NAME[pcs[0] % 12];
    for (i = 1; i < n; i++)
        iv |= 1u << ((pcs[i] - pcs[0] + 12) % 12);
    third = iv >> 4 & 1u ? 4 : iv >> 3 & 1u ? 3 : 0;
    fifth = iv >> 7 & 1u ? 7 : iv >> 6 & 1u ? 6 : iv >> 8 & 1u ? 8 : 0;
    if (third == 4) {
        q = fifth == 8 ? "aug" : iv >> 11 & 1u ? "M7" : iv >> 10 & 1u ? "7" : iv >> 9 & 1u ? "6"
            : iv >> 2 & 1u ? "add9" : "";
    } else if (third == 3) {
        if (fifth == 6)
            q = iv >> 10 & 1u ? "m7b5" : iv >> 9 & 1u ? "dim7" : "dim";
        else
            q = iv >> 10 & 1u ? "m7" : iv >> 11 & 1u ? "mM7" : iv >> 9 & 1u ? "m6" : iv >> 2 & 1u ? "madd9" : "m";
    } else {
        q = iv >> 5 & 1u ? (iv >> 10 & 1u ? "7sus4" : "sus4") : iv >> 2 & 1u ? "sus2" : "5";
    }
    while (*r)
        buf[k++] = *r++;
    while (*q)
        buf[k++] = *q++;
    buf[k] = 0;
    return buf;
}


int en_step_note(uint32_t pool, int root, int oct, int li)
{
    int st[12], m = en_scale(pool, st);
    if (li < 0)
        li = 0;
    return 55 + (root + 5) % 12 + 12 * oct + 12 * (li / m) + st[li % m];
}

/* ------------------------------------------------------------ commands --- */
enum { C_SET, C_PLAY, C_CLIMB, C_SEED, C_PANIC, C_CLOCK, C_REGROW, C_KON, C_KOFF, C_KALL };
#define QN 128u
static uint32_t q[QN];
static volatile uint32_t q_w, q_r;
static void post(uint32_t c, int a, int b)
{
    uint32_t w = q_w;
    if (w - q_r >= QN)
        return;                                   /* full: dropped (never, at the UI's rate) */
    q[w % QN] = c << 24 | ((uint32_t)a & 0xFFu) << 16 | ((uint32_t)b & 0xFFFFu);
    BARRIER();
    q_w = w + 1;
}
void en_set(int p, int v) { post(C_SET, p, v); }
void en_play(int on) { post(C_PLAY, on, 0); }
void en_climb(void) { post(C_CLIMB, 0, 0); }
void en_seed(uint32_t s) { post(C_SEED, 0, (int)(s & 0xFFFFu)); }
void en_panic(void) { post(C_PANIC, 0, 0); }
void en_clock(int msg) { post(C_CLOCK, msg, 0); }
void en_regrow(void) { post(C_REGROW, 0, 0); }
void en_key_on(int note, int vel) { post(C_KON, note & 0x7F, vel & 0x7F); }
void en_key_off(int note) { post(C_KOFF, note & 0x7F, 0); }
void en_keys_off(void) { post(C_KALL, 0, 0); }

/* -------------------------------------------------------------- state --- */
volatile uint8_t en_playing, en_ext;
volatile uint8_t en_chord_root, en_chord_n, en_chord_pcs[4];
volatile uint8_t en_slot, en_phase, en_arcing;
volatile float en_slot_pos, en_build, en_level;
volatile uint8_t en_pad_note[EN_NPAD], en_bass_note, en_lead_note, en_lead_auto;
volatile uint32_t en_bars;

static int16_t par[P_NPARAMS];
static uint32_t pool = 0xAADu;                  /* Ionian until told */
static int nsteps, steps[12];                   /* the scale */
static int deg;                                 /* the chord's scale degree */
static int chord_pcs[4], chord_nt;
static float tunefac = 1.0f;
static uint32_t rng = 0x9E3779B9u;

static uint32_t rnd(void)                       /* Marsaglia's xorshift (Xorshift RNGs, 2003): shifts 13, 17, 5 */
{
    uint32_t x = rng;
    x = x ^ (x << 13);
    x = x ^ (x >> 17);
    rng = x ^ (x << 5);
    return rng;
}
static float frand(void) { return (float)(rnd() >> 8) * (1.0f / 16777216.0f); }
static int irand(int n) { return n > 0 ? (int)((rnd() >> 8) % (uint32_t)n) : 0; }

static void midi(uint32_t st, uint32_t d1, uint32_t d2) { en_midi_out(st, d1, d2); }

static float mtof(float n) { return 440.0f * tunefac * fm_exp2f((n - 69.0f) * (1.0f / 12.0f)); }

/* a sine table: 1024 points a turn, plus one */
#define SN 1024
static float sint[SN + 1];
static inline float sine01(float ph)            /* ph in turns, 0 <= ph < 1 */
{
    float x = ph * (float)SN;
    int i = (int)x;
    float f = x - (float)i;
    return sint[i] + (sint[i + 1] - sint[i]) * f;
}

/* a state-variable filter (Zavalishin's trapezoidal form): coefficients for a cutoff and a damping k = 1 / Q */
typedef struct {
    float a, b;
} svf_t;
static void svf_coefs(float *c, float f, float k)
{
    float g = fm_tanf(FM_PI * fm_clampf(f, 30.0f, 16000.0f) * (1.0f / EN_SR));
    c[0] = 1.0f / (1.0f + g * (g + k));
    c[1] = g * c[0];
    c[2] = g * c[1];
    c[3] = k;
}
static inline float svf_lp(svf_t *s, const float *c, float x)
{
    float v3 = x - s->b, v1 = c[0] * s->a + c[1] * v3, v2 = s->b + c[1] * s->a + c[2] * v3;
    s->a = fm_flush(2.0f * v1 - s->a);
    s->b = fm_flush(2.0f * v2 - s->b);
    return v2;
}
static inline float svf_bp(svf_t *s, const float *c, float x)   /* the band-pass: 1 at its centre */
{
    float v3 = x - s->b, v1 = c[0] * s->a + c[1] * v3, v2 = s->b + c[1] * s->a + c[2] * v3;
    s->a = fm_flush(2.0f * v1 - s->a);
    s->b = fm_flush(2.0f * v2 - s->b);
    return c[3] * v1;
}
static inline float blep_saw(float t, float dt)
{
    float y = 2.0f * t - 1.0f;
    if (t < dt) {
        float x = t / dt;
        y -= x + x - x * x - 1.0f;
    } else if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        y -= x * x + x + x + 1.0f;
    }
    return y;
}
static inline float smooth01(float lo, float hi, float x)   /* 0 under lo, 1 over hi, eased between */
{
    float t = fm_clampf((x - lo) / (hi - lo), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/* ------------------------------------------------- reverb: Dattorro's plate --- */
/* J. Dattorro, "Effect Design, Part 1", JAES 1997 (as in FoMni): a predelay, four input diffusers,
 * then a figure-eight tank of two halves, each a modulated allpass, a delay, a damping lowpass, an
 * allpass and a delay, feeding the other half. Stereo out from seven taps a side. The paper's lengths
 * are for 29761 Hz; DS() scales them to 44.1 kHz. */
#define DS(n) (((n) * 14818 + 5000) / 10000)          /* 44100 / 29761 */
#define PRE_N 1323                                   /* 30 ms */
#define EXC DS(16)
enum { L_PRE, L_IN1, L_IN2, L_IN3, L_IN4, L_APL, L_D1L, L_AP2L, L_D2L, L_APR, L_D1R, L_AP2R, L_D2R, L_N };
static const int DL_LEN[L_N] = {PRE_N, DS(142), DS(107), DS(379), DS(277), DS(672) + EXC + 2, DS(4453), DS(1800),
                                DS(3720), DS(908) + EXC + 2, DS(4217), DS(2656), DS(3163)};
#define DL_TOTAL (PRE_N + DS(142) + DS(107) + DS(379) + DS(277) + DS(672) + DS(4453) + DS(1800) + DS(3720) + DS(908) + \
                  DS(4217) + DS(2656) + DS(3163) + 2 * (EXC + 2))
static float pl_buf[DL_TOTAL] EN_POOL;
typedef struct {
    float *b;
    int n, i;
} dl_t;
static dl_t dl[L_N];
static float pl_bw, pl_damp_l, pl_damp_r, pl_decay = 0.5f, pl_decay_t = 0.5f, pl_dd2 = 0.5f, lfo_s, lfo_c = 1.0f;

static inline float tap(const dl_t *d, int k)
{
    int j = d->i - k;
    return d->b[j < 0 ? j + d->n : j];
}
static inline void push(dl_t *d, float x)
{
    d->b[d->i] = x;
    if (++d->i >= d->n)
        d->i = 0;
}
static inline float allpass(dl_t *d, int len, float x, float g)
{
    float z = tap(d, len), v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}
static inline float allpass_mod(dl_t *d, float len, float x, float g)
{
    int k = (int)len;
    float f = len - (float)k, z = tap(d, k) + (tap(d, k + 1) - tap(d, k)) * f, v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}

static inline void reverb(float in, float *ol, float *or_)
{
    float x, a, b, fb_l = tap(&dl[L_D2R], DS(3163)), fb_r = tap(&dl[L_D2L], DS(3720));
    push(&dl[L_PRE], in);
    x = tap(&dl[L_PRE], PRE_N);
    pl_bw += 0.6f * (x - pl_bw);
    x = allpass(&dl[L_IN1], DS(142), pl_bw, 0.75f);
    x = allpass(&dl[L_IN2], DS(107), x, 0.75f);
    x = allpass(&dl[L_IN3], DS(379), x, 0.625f);
    x = allpass(&dl[L_IN4], DS(277), x, 0.625f);
    {
        float s = lfo_s + 0.0001f * lfo_c, c = lfo_c - 0.0001f * s;
        lfo_s = s;
        lfo_c = c;
    }
    a = allpass_mod(&dl[L_APL], (float)DS(672) + (float)EXC * lfo_s, x + pl_decay * fb_l, -0.7f);
    push(&dl[L_D1L], a);
    b = tap(&dl[L_D1L], DS(4453));
    pl_damp_l += 0.45f * (b - pl_damp_l);
    b = allpass(&dl[L_AP2L], DS(1800), pl_damp_l * pl_decay, pl_dd2);
    push(&dl[L_D2L], b);
    a = allpass_mod(&dl[L_APR], (float)DS(908) + (float)EXC * lfo_c, x + pl_decay * fb_r, -0.7f);
    push(&dl[L_D1R], a);
    b = tap(&dl[L_D1R], DS(4217));
    pl_damp_r += 0.45f * (b - pl_damp_r);
    b = allpass(&dl[L_AP2R], DS(2656), pl_damp_r * pl_decay, pl_dd2);
    push(&dl[L_D2R], b);
    *ol = 0.6f * (tap(&dl[L_D1R], DS(266)) + tap(&dl[L_D1R], DS(2974)) - tap(&dl[L_AP2R], DS(1913)) +
                  tap(&dl[L_D2R], DS(1996)) - tap(&dl[L_D1L], DS(1990)) - tap(&dl[L_AP2L], DS(187)) -
                  tap(&dl[L_D2L], DS(1066)));
    *or_ = 0.6f * (tap(&dl[L_D1L], DS(353)) + tap(&dl[L_D1L], DS(3627)) - tap(&dl[L_AP2L], DS(1228)) +
                   tap(&dl[L_D2L], DS(2673)) - tap(&dl[L_D1R], DS(2111)) - tap(&dl[L_AP2R], DS(335)) -
                   tap(&dl[L_D2R], DS(121)));
}

static void plate_init(void)
{
    float *p = pl_buf;
    int k, i;
    for (k = 0; k < L_N; k++) {
        dl[k].b = p;
        dl[k].n = DL_LEN[k];
        dl[k].i = 0;
        p += DL_LEN[k];
    }
    for (i = 0; i < DL_TOTAL; i++)
        pl_buf[i] = 0.0f;
    pl_bw = pl_damp_l = pl_damp_r = 0.0f;
    lfo_s = 0.0f;
    lfo_c = 1.0f;
}


/* ----------------------------------------------------- echo: on the tempo --- */
/* Two lines of one length, a note value at the tempo. The input goes into the left line. The left line's output
 * goes into the right line, and the right's back into the left, so the repeats fall left, right, left, each one
 * note value after the last, each a little darker and thinner. The lines run at a quarter rate (11 kHz, 16-bit).
 * At that rate a tone over 5.5 kHz going in folds down, and a tone at f coming out has a mirror at 11 kHz - f: a
 * low-pass at ECHO_CUT before the lines and two after them keep both out. */
#define ECHO_CUT 3500.0f
#define ECHO_N 31000                             /* 2.8 s at 11.025 kHz: a half note at 50 bpm */
#define ECHO_SR 11025.0f
static int16_t echo_a[ECHO_N] EN_POOL, echo_b[ECHO_N] EN_POOL;
static int echo_w, echo_ph;
static float echo_acc, echo_len, echo_len_t, echo_fb;
static float ea_lp, ea_hp, eb_lp, eb_hp, ea_p, ea_c, eb_p, eb_c;
static svf_t echo_in, echo_ol[2], echo_or[2];
static float echo_c[4];

static inline float echo_read(const int16_t *b, float d)   /* d quarter-rate samples ago */
{
    int k = (int)d, i0, i1;
    float f = d - (float)k, a, c;
    i0 = echo_w - k;
    i1 = i0 - 1;
    if (i0 < 0)
        i0 += ECHO_N;
    if (i1 < 0)
        i1 += ECHO_N;
    a = (float)b[i0];
    c = (float)b[i1];
    return (a + (c - a) * f) * (1.0f / 12000.0f);
}
static inline int16_t s16(float x)
{
    x *= 12000.0f;
    return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x);
}

static void echo_time(void)
{
    int i = par[P_ETIME];
    float beat, t;
    if (par[P_TEMPO] <= 0)
        return;                                  /* not yet (en_init applies in order) */
    beat = 60.0f / (float)par[P_TEMPO];
    t = ETIME_BEATS[i] * beat;
    while (t * ECHO_SR > (float)(ECHO_N - 8) && i > 0)
        t = ETIME_BEATS[--i] * beat;             /* too long for the line: the next shorter */
    echo_len_t = t * ECHO_SR - 1.0f;             /* the write lands one sample after the read */
    if (echo_len <= 0.0f)
        echo_len = echo_len_t;
}

static inline void echo(float in, float *el, float *er)
{
    echo_acc += svf_lp(&echo_in, echo_c, in);
    if (++echo_ph >= 4) {
        float a, b;
        echo_ph = 0;
        echo_len += (echo_len_t - echo_len) * 0.0008f;
        a = echo_read(echo_a, echo_len);
        b = echo_read(echo_b, echo_len);
        ea_lp += 0.6f * (a - ea_lp);
        eb_lp += 0.6f * (b - eb_lp);
        ea_hp += 0.03f * (ea_lp - ea_hp);
        eb_hp += 0.03f * (eb_lp - eb_hp);
        if (++echo_w >= ECHO_N)
            echo_w = 0;
        echo_a[echo_w] = s16(echo_acc * 0.25f + echo_fb * (eb_lp - eb_hp));
        echo_b[echo_w] = s16(echo_fb * (ea_lp - ea_hp));
        echo_acc = 0.0f;
        ea_p = ea_c;
        eb_p = eb_c;
        ea_c = a;
        eb_c = b;
    }
    {
        float f = (float)echo_ph * 0.25f;
        *el = svf_lp(&echo_ol[1], echo_c, svf_lp(&echo_ol[0], echo_c, ea_p + (ea_c - ea_p) * f));
        *er = svf_lp(&echo_or[1], echo_c, svf_lp(&echo_or[0], echo_c, eb_p + (eb_c - eb_p) * f));
    }
}

/* ------------------------------------------------------------------ time --- */
static float step_len = 4000.0f;                /* samples a sixteenth */
static float since_tick;                        /* samples since the sixteenth began */
static uint32_t sixteenth;                      /* the next sixteenth */
static int pulse;
static float pulse_left;
static uint32_t ext_age;
static uint32_t bar_no;                         /* bars begun since the start */

/* ------------------------------------------------------------ the layers --- */
static float run;                               /* the layers' gate: 0 at rest, 1 playing */
static float build;                             /* 0..1, smoothed */
static float mid;                               /* 0 the middle left free .. 1 filled (Alone) */
static float bloom = 1.0f, bloom2 = 1.0f;       /* each chord's swell: the pad's, the shimmer's after it */
static float lfo_ph[6];                         /* slow sines, turns */
static const float LFO_HZ[6] = {0.071f, 0.113f, 0.047f, 0.09f, 0.031f, 0.059f};

/* the instrument of each layer (P_VBASS..P_VLEAD). A change fades the layer out, swaps it, and fades it in. */
static int v_cur[4];
static float v_fade[4] = {1.0f, 1.0f, 1.0f, 1.0f};
static float dense;                             /* 0..1: how many of the pulse's and the arpeggio's gaps the build has filled */

static struct {
    float ph[3], f;                             /* ph[2]: a saw an octave up */
    int note;
} pad[EN_NPAD];
static svf_t pad_fl, pad_fr, pad_fl2, pad_fr2;    /* two stages a side: 24 dB an octave */
static float pad_c[4], pad_g, pad_gs;            /* pad_gs follows pad_g a sample at a time: no steps in the swell */
static float pad_up;                             /* the octave saw's level: the climb brings it in */
static float ens_slow, ens_fast;                 /* the strings' ensemble: two wobbles, turns */
static svf_t ch_f[2][2];                         /* the choir's two formants, a side each */
static float ch_c[3][4];                         /* the formants' coefficients, and the low-pass's after them */
static float ch_lvl = 1.0f;                      /* less while the vowel is closed: the formants pass what a low-pass stops */

static struct {
    float ph[4], f;                             /* the sine, its octave, two saws */
    svf_t fl;
    int note;
} bass;
static float bass_g, bass_drive, bass_c[4];
static float bass_mul = 1.0f;                    /* Pluck: 1 on the root, 2 on its octave */
static float bass_pl;                            /* Pluck: the pulse smoothed again, the saw's gain and its low-pass's opening */

static struct {
    float ph[4], f;
} growl;
static svf_t gr_fl, gr_fr;
static float gr_c[4], gr_g, gr_drive;

static struct {
    float ph[2], amp, tgt;
    uint32_t left;
} shim[EN_NPAD];
static float shim_g, shim_trem, pad_trem;

static struct {                                 /* the arpeggio: one plucked saw */
    float ph, f, env, e, fenv, gl;
    svf_t fl;
    int step, pan, pat;
} arp;
static float ttone;                              /* the top's tone: -1 dark, 0 as it is, 1 bright */
static float arp_c[4], arp_g, arp_dec = 0.9999f;

#define EN_NBELL 4
static struct {                                 /* the bells: a triangle on the note and one on its twelfth */
    float p, p3, f, env, env3, e;
} bell[EN_NBELL];
static svf_t bell_fl, bell_fr;
static float bell_c[4], bell_g, bell_g3, bell_dec = 0.9999f, bell_dec3 = 0.999f;
static int bell_next, bell_last, bell_up, bell_again;   /* the walk: its note, which way it goes, struck twice */

#define CH_N 512
enum { CH_PAD, CH_TOP, CH_LEAD, CH_BASS, CH_UNITS };
typedef struct {                                /* a chorus: its delay, its triangle in turns, its amount */
    float buf[CH_N], lp, hp[2], ph, amt, sw;
    uint32_t w;
    int empty;                                  /* at amount 0 it does not run: its delay was emptied once */
} chorus_t;
static chorus_t cho[CH_UNITS];
/* The whole mix's level. The layers get louder as the build rises, by about 10 dB, and out_lvl takes that back: the
 * mix keeps its power over the lower half of the build and gains 2 dB over the upper half. */
static float out_lvl = 1.0f;
/* The output. A soft clip bent from the start (tanh) colours a dense chord with overtones and mixing tones long
 * before full scale, and they sound rough. So out_clip is straight up to 0.7 and bends only over it, and the limiter
 * before it keeps the mix under 0.65: over that it turns the whole mix down within about 1.5 ms and lets it back up
 * over about a third of a second. MASTER's gain comes before the limiter: over about 70 % it makes the mix denser,
 * not rougher. */
#define LIM_T 0.65f
#define KNEE 0.7f
static float lim_g = 1.0f;
static inline float out_clip(float x)
{
    const float a = fm_fabsf(x);
    float y;
    if (a <= KNEE)
        return x;
    y = KNEE + (1.0f - KNEE) * fm_tanhf((a - KNEE) * (1.0f / (1.0f - KNEE)));
    return x < 0.0f ? -y : y;
}


static float thr_env, thr_g = 1.0f, thr_decay = 0.9995f, thr_depth;   /* the pulse: a gain on the low layers */

/* the lead: one voice. held[] are the player's keys, the last one sounds. A machine note is lead.autoplay. */
static struct {
    float ph[2], f, ft, env, vel, age, vib;
    svf_t fl;
    int gate, note, autoplay;
} lead;
static float lead_c[4], lead_g;
static int held[4], nheld;

/* -------------------------------------------------------------- harmony --- */
static uint8_t loop_deg[EN_NSLOT];
static int nslots = 1, bars_per = 2, slot, bar_in_slot, loop_dirty;

static int phase, phase_bar, phase_len = 8, climb_asked;   /* the arc's */

static void scale_set(void) { nsteps = en_scale(pool, steps); }

/* Vary: what a pass through the loop changes. At 0 nothing is drawn and the loop repeats exactly. The first pass
 * after a start is the loop as it is written. The kinds of change come in one after another as Vary is turned up,
 * each from its own value, and each happens more often from there to 100:
 *   VY_MOVES  The bass goes to the chord's fifth half way, or steps to the next chord's root over the last beat. The
 *             arpeggio changes its order by the bar, rests, and puts a note an octave up. The pad moves to another
 *             range where the loop starts, so its chords turn over.
 *   VY_TINT   A chord gains or loses its seventh, gains its ninth, or holds its fourth or its second for its third
 *             (the loop's first chord keeps its third).
 *   VY_SUB    A chord of the loop, never its first, gives way to the chord a third over or under it: two notes are
 *             shared. One a pass, two from Vary 70. A loop of one chord gives way every other pass at most.
 *   VY_REST   At calm, a pass plays without the bass. With the arpeggio on top, it may play without the pad instead:
 *             the top never rests, or only the low layers would be left.
 *   VY_PART   At calm, a pass plays the loop moved to other chords of the scale. The loop comes back after it.
 *   VY_BORROW The lead's own phrases and the bells play a note from a neighbouring scale now and then (en_borrow).
 * The bells also repeat a note from VY_MOVES and strike a scale note beside the chord's from VY_TINT. */
enum { VY_MOVES = 0, VY_TINT = 10, VY_SUB = 20, VY_REST = 30, VY_PART = 40, VY_BORROW = 40 };
enum { TINT_NONE, TINT_SEVENTH, TINT_NINTH, TINT_SUS };
static int tint, reg;                           /* this chord's tint, and the pad's range in semitones over its lowest */
static int subs;                                /* the substitutes played in this pass */
static int rest;                                /* this pass: bit 0 the bass rests, bit 1 the pad */
static int part;                                /* this pass: the loop moved up so many scale degrees */
static int stated;                              /* the loop has played through once since the start */
static float rest_g[2] = {1.0f, 1.0f};          /* the gains of the two layers that rest */
static struct {
    int ok, slot, deg, tint, reg, sub, rest, part;
} nxt;                                          /* the chord after this one, decided ahead: the bass steps to its root */

static int chance(float p, int from)            /* p at Vary 100, less under it, never at Vary from or under */
{
    const int v = par[P_VARY];
    return stated && v > from && frand() < p * (float)(v - from) / (float)(100 - from);
}

static int fifth_ok(int d)                      /* the chord on degree d has a perfect fifth */
{
    int pcs[4];
    return en_chord_tones(pool, par[P_ROOT], d, pcs) >= 3 && (pcs[2] - pcs[0] + 12) % 12 == 7;
}

static int part_new(void)                       /* a move of the whole loop that leaves every chord a perfect fifth, or 0 */
{
    const int first = irand(4);
    int k, i;
    for (k = 0; k < 4; k++) {
        const int up = 2 + (first + k) % 4;
        for (i = 0; i < nslots && fifth_ok(loop_deg[i] + up); i++)
            ;
        if (i == nslots)
            return up;
    }
    return 0;
}

static void plan(int s, int vary)               /* the chord of slot s: as the loop has it, or varied */
{
    static const int8_t REG[4] = {0, 2, 4, 7};
    const int calm = phase == EN_CALM;
    nxt.ok = 1;
    nxt.slot = s;
    nxt.deg = loop_deg[s];
    nxt.tint = TINT_NONE;
    nxt.reg = par[P_VARY] ? reg : 0;
    nxt.sub = 0;
    nxt.rest = s ? rest : 0;
    nxt.part = s && vary ? part : 0;
    if (!vary)
        return;
    if (!s) {
        if (calm && !rest && chance(0.8f, VY_REST))
            nxt.rest = par[P_VTOP] == VT_ARP && par[P_TOP] >= 24 && irand(2) ? 2 : 1;
        if (calm && !part && nsteps >= 6 && chance(0.6f, VY_PART))
            nxt.part = part_new();
        if (chance(0.9f, VY_MOVES))
            nxt.reg = REG[irand(4)];
    }
    if (nsteps >= 6) {                           /* a scale of stacked thirds */
        if (nxt.part) {
            nxt.deg = (nxt.deg + nxt.part) % nsteps;
        } else if ((s ? subs < 1 + (par[P_VARY] >= 70) : nslots == 1 && !subs) && chance(0.5f, VY_SUB)) {
            const int after = loop_deg[s + 1 < nslots ? s + 1 : 0];
            int up = irand(2) ? 2 : nsteps - 2, k;
            for (k = 0; k < 2 && !nxt.sub; k++, up = nsteps - up) {
                const int d = (loop_deg[s] + up) % nsteps;
                if (fifth_ok(d) && d != deg && d != after) {   /* not the chord before it or the one after */
                    nxt.deg = d;
                    nxt.sub = 1;
                }
            }
        }
        if (chance(0.8f, VY_TINT))
            nxt.tint = 1 + irand(s ? 3 : 2);
    }
}

static void bass_to(int note)
{
    if (note == bass.note)
        return;
    if (en_playing) {
        midi(0x81, (uint32_t)bass.note, 0);
        midi(0x91, (uint32_t)note, 90);
    }
    bass.note = note;
    en_bass_note = (uint8_t)note;
}

static int scale_next(int note, int dir)        /* the scale's next note over it (dir 1) or under it (-1) */
{
    int k;
    for (k = 1; k < 12; k++)
        if (pool >> ((note + dir * k - par[P_ROOT] + 120) % 12) & 1u)
            break;
    return note + dir * k;
}

static void chord_set(int d)                    /* the chord on degree d: the pad's notes, the sub's, the screen's */
{
    int pcs[4], from[EN_NPAD], to[EN_NPAD], nt, i, four = par[P_COLOUR];
    deg = d;
    nt = en_chord_tones(pool, par[P_ROOT], d, pcs);
    if (nt == 4 && tint) {
        const int second = (par[P_ROOT] + steps[(d % nsteps + 1) % nsteps]) % 12;
        const int fourth = (par[P_ROOT] + steps[(d % nsteps + 3) % nsteps]) % 12;
        if (tint == TINT_SEVENTH) {
            four = !four;
        } else if (tint == TINT_NINTH) {
            pcs[3] = second;
            four = 1;
        } else if ((fourth - pcs[0] + 12) % 12 == 5) {
            pcs[1] = fourth;
        } else if ((second - pcs[0] + 12) % 12 == 2) {
            pcs[1] = second;
        }
    }
    for (i = 0; i < 3 && i < nt; i++)
        en_chord_pcs[i] = (uint8_t)pcs[i];
    en_chord_n = (uint8_t)(nt < 3 ? nt : 3);
    en_chord_root = (uint8_t)pcs[0];
    if (!four && nt > 3)
        nt = 3;
    chord_nt = nt;
    for (i = 0; i < nt; i++)
        chord_pcs[i] = pcs[i];
    for (i = 0; i < EN_NPAD; i++)
        from[i] = pad[i].note;
    i = reg + (int)(7.0f * smooth01(0.35f, 1.0f, build) + 0.5f);   /* the build lifts the pad, a fifth at the peak */
    if (i > 12)
        i = 12;
    en_voice_lead(from, pcs, nt, to, 45 + i, 64 + i);
    for (i = 0; i < EN_NPAD; i++)
        if (to[i] != pad[i].note) {
            if (en_playing) {
                midi(0x80, (uint32_t)pad[i].note, 0);
                midi(0x90, (uint32_t)to[i], 70);
            }
            pad[i].note = to[i];
            en_pad_note[i] = (uint8_t)to[i];
        }
    bass_to(nearest(bass.note, pcs[0], 31, 42));
    if (bloom > 0.3f)
        bloom = 0.3f;                            /* the chord swells in */
    arp.step = 0;
}

static void bass_move(uint32_t step)            /* Vary: the bass, at sixteenth step of a bar */
{
    if (loop_dirty)
        return;
    if (step == 12u && bar_in_slot == bars_per - 1) {
        int pcs[4], to, via;
        plan(slot + 1 < nslots ? slot + 1 : 0, 1);
        if (!chance(0.8f, VY_MOVES))
            return;
        en_chord_tones(pool, par[P_ROOT], nxt.deg, pcs);
        to = nearest(bass.note, pcs[0], 31, 42);
        via = scale_next(to, to > bass.note ? -1 : 1);
        if (to != bass.note && via != bass.note)
            bass_to(via);
    } else if ((bars_per == 1 ? step == 8u : step == 0u && bar_in_slot == bars_per / 2) && chord_nt >= 3 &&
               (chord_pcs[2] - chord_pcs[0] + 12) % 12 == 7 && chance(0.6f, VY_MOVES)) {
        bass_to(nearest(bass.note, chord_pcs[2], 31, 42));
    }
}

/* The arpeggio's next note, at sixteenth step of a bar: the pad's notes an octave up, and the lowest again over
 * them. Order 0 goes up and down, 1 up, 2 down, 3 from both ends to the middle. */
static void arp_tick(uint32_t step)
{
    int nt[EN_NPAD + 1], n = 0, i, j, k;
    if (!par[P_VARY])
        arp.pat = 0;
    else if (!step && chance(0.8f, VY_MOVES))
        arp.pat = irand(4);
    for (i = 0; i < EN_NPAD; i++) {              /* the pad's notes, low to high, each once */
        int x = pad[i].note;
        for (j = 0; j < n && nt[j] != x; j++)
            ;
        if (j < n)
            continue;
        for (j = n; j > 0 && nt[j - 1] > x; j--)
            nt[j] = nt[j - 1];
        nt[j] = x;
        n++;
    }
    nt[n] = nt[0] + 12;
    if (arp.pat == 0) {
        k = arp.step % (2 * n);
        i = k <= n ? k : 2 * n - k;
    } else {
        k = arp.step % (n + 1);
        i = arp.pat == 1 ? k : arp.pat == 2 ? n - k : k & 1 ? n - k / 2 : k / 2;
    }
    arp.step = k + 1;
    if (step && chance(0.25f, VY_MOVES))
        return;                                  /* a rest */
    i = nt[i] + 12;
    if (chance(0.2f, VY_MOVES))
        i += 12;
    while (i > 84)
        i -= 12;                                 /* nothing over about 1 kHz: the climb lifts the pad */
    arp.f = mtof((float)i);
    arp.env = arp.fenv = 1.0f;
    arp.pan ^= 1;
}

static int clear_of(const int *pad4, int note)   /* no note of the pad is a semitone from note, in any octave */
{
    int i;
    for (i = 0; i < EN_NPAD; i++) {
        const int d = ((pad4[i] - note) % 12 + 12) % 12;
        if (d == 1 || d == 11)
            return 0;
    }
    return 1;
}
int en_borrow(uint32_t pool, int root, const int *pad4, int note, int up)
{
    int sharp = -1, flat = -1, r, k;
    for (r = 0; r < 12; r++) {                   /* the scale as a row of fifths: the note past each end of it */
        if (!(pool >> r & 1u))
            continue;
        if (!(pool >> (r + 7) % 12 & 1u))
            sharp = (r + 7) % 12;
        if (!(pool >> (r + 5) % 12 & 1u))
            flat = (r + 5) % 12;
    }
    for (k = 0; k < 2; k++) {
        const int c = note + ((k == 0) == (up != 0) ? 1 : -1), rel = ((c - root) % 12 + 12) % 12;
        if (rel != sharp && rel != flat)
            continue;
        if ((rel == 3 && (pool >> 4 & 1u)) || (rel == 4 && (pool >> 3 & 1u)))
            continue;
        if (clear_of(pad4, c))
            return c;
    }
    return note;
}

int en_bell_next(const int *pad4, int last, int *up, int skip)
{
    int nt[8], n = 0, x, i, at = 0, to;
    for (x = 57; x <= 72; x++)
        for (i = 0; i < EN_NPAD; i++)
            if ((pad4[i] - x) % 12 == 0) {
                nt[n++] = x;
                break;
            }
    if (n < 2)
        return n ? nt[0] : 0;
    while (at < n - 1 && nt[at] < last)          /* where the walk is: the first note not under the last one struck */
        at++;
    to = at + (*up ? skip : -skip);
    if (to >= n) {
        to = nt[n - 1] == last ? n - 2 : n - 1;
        *up = 0;
    } else if (to < 0) {
        to = nt[0] == last ? 1 : 0;
        *up = 1;
    }
    return nt[to];
}

/* A bell is struck, and the one struck longest ago gives way. The bells walk through the chord's notes (a bell's
 * first moment has its twelfth, three times its note, so they stop at C5). Vary makes the walk skip a note, turn
 * early, rest, or strike a note twice (never three times). It also makes a bell strike the scale's note beside its
 * own, or a borrowed one, where no note of the pad is a semitone from it. */
static void bell_tick(uint32_t step)
{
    int nt[EN_NPAD], i, note;
    if (step && chance(0.25f, VY_MOVES))
        return;
    for (i = 0; i < EN_NPAD; i++)
        nt[i] = pad[i].note;
    if (bell_last && !bell_again && chance(0.2f, VY_MOVES)) {
        bell_again = 1;
    } else {
        if (chance(0.35f, VY_MOVES))
            bell_up = !bell_up;
        bell_last = en_bell_next(nt, bell_last, &bell_up, chance(0.4f, VY_MOVES) ? 2 : 1);
        bell_again = 0;
    }
    note = bell_last;
    if (chance(0.25f, VY_TINT)) {
        const int x = scale_next(note, irand(2) ? 1 : -1);
        if (clear_of(nt, x))
            note = x;
    } else if (chance(0.3f, VY_BORROW)) {
        note = en_borrow(pool, par[P_ROOT], nt, note, irand(2));
    }
    bell[bell_next].f = mtof((float)note);
    bell[bell_next].env = bell[bell_next].env3 = 1.0f;
    bell_next = (bell_next + 1) % EN_NBELL;
}


static void loop_set(void)
{
    nslots = en_loop_slots(par, loop_deg);
    bars_per = BARS[(unsigned)par[P_BARS] < 4u ? par[P_BARS] : 0];
    nxt.ok = 0;
    if (en_playing) {
        loop_dirty = 1;                          /* taken on the next bar */
    } else {
        slot = bar_in_slot = 0;
        en_slot = 0;
        tint = 0;
        if (nsteps)
            chord_set(loop_deg[0]);
    }
}

/* ------------------------------------------------------------------ the arc --- */
/* A climb and a fall, in units of whole loops (at least eight bars): calm, climb, peak, fall. Arc sets the lengths.
 * With Arc off, the sound stays calm until en_climb() asks for one climb. */
static const uint8_t ARC_LEN[4][4] = {{4, 3, 2, 1}, {2, 2, 1, 1}, {4, 3, 2, 1}, {8, 4, 2, 1}};

static int unit_bars(void)
{
    int p = nslots * bars_per, u = p;
    while (u < 8)
        u += p;
    return u;
}
static void phase_set(int ph, int to_boundary)   /* to_boundary: it ends where a unit ends */
{
    int u = unit_bars(), len = ARC_LEN[(unsigned)par[P_ARC] < 4u ? par[P_ARC] : 0][ph] * u;
    if (to_boundary) {
        int r = u - (int)(bar_no % (uint32_t)u);
        len = len - u + r;
        if (len < 2)
            len += u;
    }
    phase = ph;
    phase_bar = 0;
    phase_len = len;
    en_phase = (uint8_t)ph;
}
static void arc_bar(void)
{
    if (++phase_bar < phase_len)
        return;
    if (phase == EN_CALM) {
        if (par[P_ARC])
            phase_set(EN_CLIMB, 0);
        else
            phase_bar = 0;
    } else if (phase == EN_FALL) {
        climb_asked = 0;
        phase_set(EN_CALM, 0);
    } else {
        phase_set(phase + 1, 0);
    }
}
static float arc_value(void)                    /* 0 calm .. 1 the peak */
{
    float f = ((float)phase_bar + (float)((sixteenth - 1u) & 15u) * (1.0f / 16.0f)) / (float)phase_len;
    f = fm_clampf(f, 0.0f, 1.0f);
    if (phase == EN_CLIMB)
        return 0.35f * f + 0.65f * f * f * f;    /* slowly at first, then into the peak */
    if (phase == EN_PEAK)
        return 1.0f;
    if (phase == EN_FALL) {
        f = fm_maxf(1.0f - 2.2f * f, 0.0f);
        return f * f;
    }
    return 0.0f;
}

/* ----------------------------------------------------------------- the lead --- */
static int lead_base_oct(void) { return par[P_LOCT]; }
static int li_note(int li) { return en_step_note(pool, par[P_ROOT], lead_base_oct(), li); }
static int li_pc(int li) { return (par[P_ROOT] + steps[li % nsteps]) % 12; }
#define LI_MAX 17                                /* the top white key and a step over it */
static int note_li(int note)                    /* the scale step nearest a note */
{
    int li, best = 0, bd = 1000;
    for (li = 0; li <= LI_MAX + 14; li++) {
        int d = li_note(li) - note;
        d = d < 0 ? -d : d;
        if (d < bd) {
            bd = d;
            best = li;
        }
    }
    return best;
}
static int li_near(int li, int fifth_only)      /* the nearest step that is a chord note (or its root or fifth) */
{
    int d;
    for (d = 0; d < 8; d++) {
        int s, k;
        for (s = -1; s <= 1; s += 2) {
            int c = li + s * d;
            if (c < 0 || c > LI_MAX)
                continue;
            for (k = 0; k < chord_nt; k++)
                if (li_pc(c) == chord_pcs[k] && (!fifth_only || k == 0 || k == 2))
                    return c;
        }
    }
    return li < 0 ? 0 : li > LI_MAX ? LI_MAX : li;
}

static void lead_sound(int note, int vel, int autoplay)
{
    if (lead.gate && lead.note != note)
        midi(0x82, (uint32_t)lead.note, 0);
    if (!lead.gate || lead.note != note)
        midi(0x92, (uint32_t)note, (uint32_t)vel);
    lead.ft = (float)note;
    if (!lead.gate) {
        if (lead.env < 0.02f)
            lead.f = lead.ft;                    /* from silence: no glide in */
        lead.age = 0.0f;
    }
    lead.gate = 1;
    lead.note = note;
    lead.vel = 0.35f + 0.65f * (float)vel * (1.0f / 127.0f);
    lead.autoplay = autoplay;
    en_lead_note = (uint8_t)note;
    en_lead_auto = (uint8_t)autoplay;
}
static void lead_quiet(void)
{
    if (lead.gate)
        midi(0x82, (uint32_t)lead.note, 0);
    lead.gate = lead.autoplay = 0;
    en_lead_note = en_lead_auto = 0;
}

/* The machine's phrases: a queue of notes on the grid. A phrase the player plays (three notes or more, then two
 * beats of silence) becomes the theme, and with Alone on the machine answers it: the same rhythm, its notes moved,
 * ending on the chord's root or fifth. With Alone on it also plays the theme and answers by itself, with rests. */
#define LEAD_Q 32
#define PH_MAX 12
static struct {
    uint32_t at;
    int8_t li;
    uint8_t len;
} lq[LEAD_Q];
static int lq_n, lq_i;
static uint32_t lead_off_at;
static int8_t theme_li[PH_MAX], cap_li[PH_MAX];
static uint8_t theme_at[PH_MAX], cap_at[PH_MAX];
static int theme_n, theme_user, theme_fresh, cap_n, rest_bars;
static uint32_t cap_start, cap_on, cap_off;

static uint32_t now16(void)                     /* the sixteenth nearest now */
{
    uint32_t s = sixteenth ? sixteenth - 1u : 0u;
    return since_tick > 0.5f * step_len ? s + 1u : s;
}
static void lead_forget(void)
{
    lq_n = lq_i = 0;
    theme_n = cap_n = 0;
    rest_bars = 1;
    if (lead.autoplay)
        lead_quiet();
}

static int vary(int8_t *out, int answer)        /* the theme, changed a little; returns its length in sixteenths */
{
    int i, k = irand(3), tr = (irand(2) ? 1 : -1) * (1 + irand(2));
    for (i = 0; i < theme_n; i++) {
        int d = theme_li[i];
        if (k == 0)
            d += tr;                             /* the same shape from another step */
        else if (k == 1)
            d = 2 * theme_li[0] - d;             /* upside down */
        else if (i > 0 && i >= theme_n / 2)
            d = out[i - 1] + (irand(2) ? 1 : -1) * (1 + irand(2));   /* a new tail */
        d = d < 0 ? 0 : d > LI_MAX ? LI_MAX : d;
        if ((theme_at[i] & 3u) == 0u)
            d = li_near(d, 0);                   /* on the beat: a chord note */
        if (i > 0 && d == out[i - 1])
            d += d < LI_MAX ? 1 : -1;            /* never the same note twice */
        out[i] = (int8_t)d;
    }
    if (answer)
        out[theme_n - 1] = (int8_t)li_near(out[theme_n - 1], 1);
    return theme_at[theme_n - 1] + 8;
}
static uint32_t schedule(const int8_t *li, uint32_t start)   /* the theme's rhythm with these notes; its end */
{
    int i;
    for (i = 0; i < theme_n && lq_n < LEAD_Q; i++) {
        int len = i + 1 < theme_n ? theme_at[i + 1] - theme_at[i] : 8;
        lq[lq_n].at = start + theme_at[i];
        lq[lq_n].li = li[i];
        lq[lq_n].len = (uint8_t)(len < 1 ? 1 : len);
        lq_n++;
    }
    return start + theme_at[theme_n - 1] + 8u;
}
static void motif_new(void)                     /* a theme of the machine's own: three to five notes */
{
    static const uint8_t GAP[6] = {2, 2, 4, 4, 6, 8};
    int i, d = li_near(nsteps + irand(nsteps), 0), at = 0;
    theme_n = 3 + irand(3);
    for (i = 0; i < theme_n; i++) {
        theme_li[i] = (int8_t)d;
        theme_at[i] = (uint8_t)at;
        at += GAP[irand(6)];
        d += (irand(2) ? 1 : -1) * (irand(10) < 7 ? 1 : 2);
        d = d < 2 ? 2 : d > LI_MAX - 1 ? LI_MAX - 1 : d;
    }
    theme_user = 0;
    theme_fresh = 1;
}
static void lead_phrase(uint32_t s, int answer_only)   /* queue a call and its answer, or the answer alone */
{
    int8_t li[PH_MAX];
    uint32_t end = s;
    int i;
    lq_n = lq_i = 0;
    if (!answer_only) {
        if (theme_fresh)
            for (i = 0; i < theme_n; i++)
                li[i] = theme_li[i];
        else
            vary(li, 0);
        theme_fresh = 0;
        end = schedule(li, s);
        end = ((end + 3u) & ~3u) + 4u;
    }
    vary(li, 1);
    end = schedule(li, end);
    rest_bars = (int)((float)(2 + irand(4)) * (1.0f - 0.75f * build)) + (int)((end - s) / 16u);   /* shorter in a climb */
}
static void lead_tick(uint32_t s)
{
    if (lead.autoplay && s >= lead_off_at)
        lead_quiet();
    while (lq_i < lq_n && lq[lq_i].at <= s) {
        if (lq[lq_i].at == s && !nheld) {
            int note = li_note(lq[lq_i].li);
            if ((s & 3u) && lq_i + 1 < lq_n && chance(0.3f, VY_BORROW)) {   /* between the beats, not its last note */
                int nt[EN_NPAD], i;
                for (i = 0; i < EN_NPAD; i++)
                    nt[i] = pad[i].note;
                note = en_borrow(pool, par[P_ROOT], nt, note, irand(2));
            }
            if (build > 0.6f && note + 12 <= 84)
                note += 12;                      /* near the peak it plays an octave up */
            lead_sound(note, 84, 1);
            lead_off_at = s + lq[lq_i].len;
        }
        lq_i++;
    }
    if (cap_n && !nheld && s - cap_off >= 8u) {  /* two beats after the player's last note */
        if (cap_n >= 3 && par[P_ALONE]) {
            int i;
            for (i = 0; i < cap_n; i++) {
                theme_li[i] = cap_li[i];
                theme_at[i] = cap_at[i];
            }
            theme_n = cap_n;
            theme_user = 1;
            theme_fresh = 0;
            lead_phrase(((s + 3u) & ~3u) + 4u, 1);
        }
        cap_n = 0;
    }
}
static void lead_bar(uint32_t s)                /* with Alone on: a phrase of its own after a rest */
{
    if (!par[P_ALONE] || nheld || cap_n || lq_i < lq_n || lead.autoplay)
        return;
    if (rest_bars > 0) {
        rest_bars--;
        return;
    }
    if (!theme_n || (!theme_user && irand(4) == 0))
        motif_new();
    lead_phrase(s, 0);
}

static void key_on(int note, int vel)
{
    int i;
    for (i = 0; i < nheld; i++)
        if (held[i] == note)
            return;
    if (nheld == 4) {
        for (i = 0; i < 3; i++)
            held[i] = held[i + 1];
        nheld = 3;
    }
    held[nheld++] = note;
    lq_n = lq_i = 0;                             /* the player leads */
    lead_sound(note, vel, 0);
    if (en_playing && nsteps) {
        uint32_t now = now16();
        if (!cap_n || now - cap_on > 32u || now - cap_start > 200u || cap_n >= PH_MAX) {
            cap_n = 0;
            cap_start = now;
        }
        cap_at[cap_n] = (uint8_t)(now - cap_start);
        cap_li[cap_n++] = (int8_t)note_li(note);
        cap_on = now;
    }
}
static void key_off(int note)
{
    int i, k = 0;
    for (i = 0; i < nheld; i++)
        if (held[i] != note)
            held[k++] = held[i];
    if (k == nheld)
        return;
    nheld = k;
    cap_off = now16();
    if (nheld)
        lead_sound(held[nheld - 1], 80, 0);
    else if (!lead.autoplay)
        lead_quiet();
}
static void keys_release(void)
{
    nheld = 0;
    cap_off = now16();
    if (!lead.autoplay)
        lead_quiet();
}

/* ------------------------------------------------------------- the grid --- */
static void bar(uint32_t s)
{
    if (bar_no) {
        if (++bar_in_slot >= bars_per || loop_dirty) {
            if (bar_in_slot >= bars_per) {
                bar_in_slot = 0;
                slot++;
            }
            if (slot >= nslots) {
                slot = 0;
                stated = 1;
            }
            en_slot = (uint8_t)slot;
            if (loop_dirty)
                plan(slot, 0);                   /* a loop just changed plays as the player set it */
            else if (!nxt.ok || nxt.slot != slot)
                plan(slot, 1);
            loop_dirty = nxt.ok = 0;
            tint = nxt.tint;
            reg = nxt.reg;
            rest = nxt.rest;
            part = nxt.part;
            subs = slot ? subs + nxt.sub : nxt.sub;
            chord_set(nxt.deg);
        }
        arc_bar();
    }
    lead_bar(s);
    bar_no++;
}

static uint32_t pulse_mask(void) { return par[P_PRATE] ? 1u : 3u; }   /* the pulse falls where s & mask is 0 */

/* The build fills the gaps between the pulses, and between the arpeggio's notes, one at a time: the last gap of the
 * bar first, then the one half a bar before it. At dense 1 every gap is filled and both play twice as fast. period is
 * the sixteenths from one note to the next: 4 or 2. */
static int filled(uint32_t s, uint32_t period)
{
    static const uint8_t RANK[8] = {7, 3, 5, 1, 6, 2, 4, 0};
    const uint32_t gap = (s & 15u) / period;
    if ((s & (period - 1u)) != period / 2u)
        return 0;
    return dense * (float)(16u / period) > (float)RANK[period == 2u ? gap : 2u * gap + 1u];
}
static void tick(void)                          /* a sixteenth begins */
{
    uint32_t s = sixteenth;
    if (en_ext && since_tick > 500.0f)
        step_len += 0.5f * (since_tick - step_len);   /* the clock's tempo, for the pulse's and the tremolo's shapes */
    since_tick = 0.0f;
    sixteenth = s + 1u;
    if ((s & 15u) == 0u)
        bar(s);
    if ((s & pulse_mask()) == 0u || filled(s, pulse_mask() + 1u)) {
        thr_env = 1.0f;                          /* the pulse */
        bass_mul = (s & 15u) == 0u || bass_mul > 1.5f ? 1.0f : 2.0f;   /* Pluck: the root on the bar, then in turn */
    }
    if (en_playing && par[P_VARY])
        bass_move(s & 15u);
    if (v_cur[2] == VT_ARP && en_playing && ((s & 1u) == 0u || filled(s, 2u)))
        arp_tick(s & 15u);                       /* the arpeggio: eighths */
    if (v_cur[2] == VT_BELLS && en_playing && ((s & 7u) == 0u || ((s & 7u) == 4u && dense > 0.5f)))
        bell_tick(s & 15u);                      /* the bells: half notes, quarters in the upper half of the build */
    lead_tick(s);
    en_bars = sixteenth;
}

/* ------------------------------------------------------------ parameters --- */
static void tempo_set(void)
{
    step_len = EN_SR * 60.0f / ((float)par[P_TEMPO] * 4.0f);
}
static void notes_off(void)
{
    en_midi_out(0xB0, 123, 0);
    en_midi_out(0xB1, 123, 0);
    en_midi_out(0xB2, 123, 0);
}

static void apply(int p, int v)
{
    const en_param_t *pi = &PARAMS[p];
    v = v < pi->lo ? pi->lo : v > pi->hi ? pi->hi : v;
    par[p] = (int16_t)v;
    switch (p) {
    case P_TEMPO:
        tempo_set();
        echo_time();
        break;
    case P_ETIME: echo_time(); break;
    case P_REPEATS: echo_fb = 0.8f * (float)v * 0.01f; break;
    case P_SIZE: pl_decay_t = 0.6f + 0.375f * (float)v * 0.01f; break;   /* to 0.975: a long hall */
    case P_TUNE: tunefac = fm_exp2f((float)v * (1.0f / 1200.0f)); break;
    case P_ROOT:
        if (nsteps)
            chord_set(deg);
        break;
    case P_MODE:
        if (nsteps) {
            pool = (EN_MODE_POOL[v] | 1u) & 0xFFFu;
            scale_set();
            chord_set(deg);
            lead_forget();                       /* its steps mean other notes now */
        }
        break;
    case P_COLOUR:
        if (nsteps)
            chord_set(deg);
        break;
    case P_LOOP: case P_BARS: case P_C1: case P_C2: case P_C3: case P_C4: loop_set(); break;
    case P_ALONE:
        if (!v) {
            lq_n = lq_i = 0;
            if (lead.autoplay)
                lead_quiet();
        }
        break;
    default: break;
    }
}

static void quiet(void)
{
    int i;
    run = 0.0f;
    pad_g = pad_gs = bass_g = gr_g = shim_g = 0.0f;
    for (i = 0; i < EN_NPAD; i++)
        shim[i].amp = 0.0f;
    arp.env = arp.e = 0.0f;
    lead.env = 0.0f;
    nheld = 0;
    lq_n = lq_i = 0;
    lead_quiet();
    for (i = 0; i < ECHO_N; i++)
        echo_a[i] = echo_b[i] = 0;
    notes_off();
}

void en_init(void)
{
    static const uint8_t PAD0[EN_NPAD] = {52, 55, 59, 64};
    int i, k;
    for (i = 0; i <= SN; i++)
        sint[i] = fm_sinf((float)i * (FM_TWO_PI / (float)SN));
    plate_init();
    echo_w = echo_ph = 0;
    echo_len = echo_acc = 0.0f;
    ea_lp = ea_hp = eb_lp = eb_hp = ea_p = ea_c = eb_p = eb_c = 0.0f;
    echo_in.a = echo_in.b = 0.0f;
    echo_ol[0] = echo_ol[1] = echo_or[0] = echo_or[1] = echo_in;
    svf_coefs(echo_c, ECHO_CUT, 1.414f);
    q_r = q_w = 0;
    en_playing = en_ext = 0;
    nsteps = 0;
    sixteenth = bar_no = 0;
    since_tick = 0.0f;
    slot = bar_in_slot = loop_dirty = 0;
    phase = phase_bar = climb_asked = 0;
    en_phase = 0;
    build = mid = 0.0f;
    bloom = bloom2 = 1.0f;
    thr_env = 0.0f;
    thr_g = 1.0f;
    for (i = 0; i < EN_NPAD; i++) {
        pad[i].note = PAD0[i];
        pad[i].ph[0] = 0.21f * (float)i;
        pad[i].ph[1] = 0.37f + 0.13f * (float)i;
        pad[i].ph[2] = 0.11f * (float)i;
        pad[i].f = 0.0f;
        shim[i].ph[0] = shim[i].ph[1] = 0.0f;
        shim[i].amp = shim[i].tgt = 0.0f;
        shim[i].left = 0;
    }
    bass.note = 31;
    bass.f = 0.0f;
    bass.ph[0] = bass.ph[1] = bass.ph[2] = 0.0f;
    bass.ph[3] = 0.4f;
    arp.ph = arp.env = arp.e = arp.fenv = 0.0f;
    arp.gl = 0.4f;
    arp.f = 220.0f;
    arp.step = arp.pan = arp.pat = 0;
    tint = reg = subs = rest = part = stated = nxt.ok = 0;
    dense = 0.0f;
    rest_g[0] = rest_g[1] = 1.0f;
    ens_slow = ens_fast = 0.0f;
    growl.f = 0.0f;
    for (i = 0; i < 4; i++)
        growl.ph[i] = 0.23f * (float)i;
    lead.gate = lead.autoplay = 0;
    lead.env = lead.age = lead.vib = 0.0f;
    lead.ph[0] = lead.ph[1] = 0.0f;
    lead.f = lead.ft = 64.0f;
    pad_fl.a = pad_fl.b = pad_fr.a = pad_fr.b = 0.0f;
    pad_fl2 = pad_fr2 = gr_fl = gr_fr = lead.fl = bass.fl = arp.fl = bell_fl = bell_fr = pad_fl;
    ch_f[0][0] = ch_f[0][1] = ch_f[1][0] = ch_f[1][1] = pad_fl;
    for (i = 0; i < EN_NBELL; i++) {
        bell[i].p = bell[i].p3 = bell[i].env = bell[i].env3 = bell[i].e = 0.0f;
        bell[i].f = 220.0f;
    }
    bell_next = bell_last = bell_again = 0;
    bell_up = 1;
    lim_g = 1.0f;
    for (k = 0; k < CH_UNITS; k++) {
        for (i = 0; i < CH_N; i++)
            cho[k].buf[i] = 0.0f;
        cho[k].lp = cho[k].hp[0] = cho[k].hp[1] = cho[k].amt = 0.0f;
        cho[k].sw = EN_SR * 0.00184f;
        cho[k].ph = (float)k * (1.0f / CH_UNITS);     /* they do not move together */
        cho[k].w = 0;
        cho[k].empty = 1;
    }
    bass_mul = 1.0f;
    bass_pl = 0.0f;
    for (i = 0; i < P_NPARAMS; i++)
        apply(i, PARAMS[i].def);
    for (i = 0; i < 4; i++) {
        v_cur[i] = par[P_VBASS + i];
        v_fade[i] = 1.0f;
    }
    pool = (EN_MODE_POOL[par[P_MODE]] | 1u) & 0xFFFu;
    scale_set();
    quiet();
    lead_forget();
    loop_set();
    phase_set(EN_CALM, 0);
    pl_decay = pl_decay_t;
}

/* ------------------------------------------------------------ transport --- */
static void clock_pulse(void)
{
    if (pulse == 0)
        tick();
    if (!en_ext)
        midi(0xF8, 0, 0);
    if (++pulse >= 6)
        pulse = 0;
}

static void play_start(int from_top)
{
    int i;
    if (from_top) {
        pulse = 0;
        sixteenth = bar_no = 0;
        slot = bar_in_slot = loop_dirty = 0;
        en_slot = 0;
        climb_asked = 0;
        tint = reg = subs = rest = part = stated = nxt.ok = 0;
        chord_set(loop_deg[0]);
        phase_set(EN_CALM, 0);
        lead_forget();
    }
    pulse_left = 0.0f;
    since_tick = 0.0f;
    en_playing = 1;
    for (i = 0; i < EN_NPAD; i++)
        midi(0x90, (uint32_t)pad[i].note, 70);
    midi(0x91, (uint32_t)bass.note, 90);
    if (!en_ext)
        midi(from_top ? 0xFA : 0xFB, 0, 0);
}

static void play_stop(void)
{
    en_playing = 0;
    lq_n = lq_i = 0;
    if (lead.autoplay)
        lead_quiet();
    if (!en_ext)
        midi(0xFC, 0, 0);
    notes_off();
}

static void drain(void)
{
    while (q_r != q_w) {
        uint32_t c = q[q_r % QN];
        int a = (int)(c >> 16 & 0xFFu), b = (int)(int16_t)(c & 0xFFFFu);
        BARRIER();
        q_r++;
        switch (c >> 24) {
        case C_SET:
            if (a < P_NPARAMS)
                apply(a, b);
            break;
        case C_PLAY:
            if (a && !en_playing)
                play_start(1);
            else if (!a && en_playing)
                play_stop();
            break;
        case C_CLIMB:
            if (phase == EN_CALM) {
                climb_asked = 1;
                phase_set(EN_CLIMB, 1);
            } else if (phase != EN_FALL) {
                phase_set(EN_FALL, 1);
            }
            break;
        case C_KON: key_on(a, b); break;
        case C_KOFF: key_off(a); break;
        case C_KALL: keys_release(); break;
        case C_SEED:
            rng ^= (uint32_t)(b & 0xFFFF) * 2654435761u;
            if (!rng)
                rng = 1u;
            break;
        case C_CLOCK:
            en_ext = 1;
            ext_age = 0;
            if (a == EN_CLK_TICK) {
                if (en_playing)
                    clock_pulse();
            } else if (a == EN_CLK_START) {
                play_start(1);
            } else if (a == EN_CLK_CONTINUE) {
                if (!en_playing)
                    play_start(0);
            } else if (en_playing) {
                play_stop();
            }
            break;
        case C_PANIC: quiet(); break;
        case C_REGROW:
            climb_asked = 0;
            phase_set(EN_CALM, 1);
            lead_forget();
            if (bloom > 0.3f)
                bloom = 0.3f;
            break;
        }
    }
}

/* --------------------------------------------------------------- render --- */
#define BLK 256
static float mixl[BLK], mixr[BLK], rsend[BLK], esend[BLK], thr[BLK], trm[BLK];

static inline float wrap1(float x) { return x - (float)(int)x; }   /* x >= 0 */

/* each pad's level, so that they are as loud as each other. The Strings pass one low-pass stage. */
static const float PAD_LVL[EN_NVPAD] = {1.0f, 1.0f, 0.8f, 0.63f, 2.0f};

static inline float organ(float p, float g2, float g3)   /* a sine at phase p, its octave and its twelfth */
{
    float q = p + p, r = q + p;
    if (q >= 1.0f)
        q -= 1.0f;
    r -= (float)(int)r;
    return sine01(p) + g2 * sine01(q) + g3 * sine01(r);
}

/* The pad: four notes, two oscillators a note, a side each, then the low-pass. Saw: saws a few cents apart. Hollow:
 * pulses whose width drifts. Strings: saws that an ensemble of a slow and a fast wobble detunes, an octave saw over
 * them, and a gentler low-pass. Organ: sines with their octave and twelfth. Choir: the Strings' saws through two
 * formants in place of the low-pass. pad_up is the octave saw that a climb brings in. */
static void render_pad(uint32_t n)
{
    static const float PL[EN_NPAD] = {0.85f, 0.35f, 0.7f, 0.45f};
    const int v = v_cur[1];
    /* the octave saw: the Strings have some of it always, and it is what the climb brightens the Organ with */
    const float up = v == VP_ORGAN ? 0.15f + 1.5f * pad_up : pad_up + (v == VP_STRINGS ? 0.3f : 0.0f);
    const float lvl = PAD_LVL[v] * (v == VP_CHOIR ? ch_lvl : 1.0f);
    float bl[BLK], br[BLK];
    uint32_t j;
    int i;
    for (j = 0; j < n; j++)
        bl[j] = br[j] = 0.0f;
    for (i = 0; i < EN_NPAD; i++) {
        float cents = 6.0f + 3.0f * sine01(lfo_ph[i]);
        float det = fm_exp2f(cents * (1.0f / 1200.0f));
        float d0 = pad[i].f * det * (1.0f / EN_SR), d1 = pad[i].f / det * (1.0f / EN_SR);
        float d2 = pad[i].f * (2.0f / EN_SR);
        float p0 = pad[i].ph[0], p1 = pad[i].ph[1], p2 = pad[i].ph[2], gl = PL[i], gr = 1.2f - PL[i];
        if (v == VP_STRINGS || v == VP_CHOIR) {
            float s0 = wrap1(ens_slow + 0.25f * (float)i), f0 = wrap1(ens_fast + 0.37f * (float)i);
            d0 = pad[i].f * (1.0f / EN_SR) * (1.0f + 0.0038f * sine01(s0) + 0.0013f * sine01(f0));
            d1 = pad[i].f * (1.0f / EN_SR) *
                 (1.0f + 0.0038f * sine01(wrap1(s0 + 0.333f)) + 0.0013f * sine01(wrap1(f0 + 0.5f)));
        }
        if (v == VP_HOLLOW) {
            const float w0 = 0.5f + 0.14f * sine01(lfo_ph[i]), w1 = 0.5f - 0.12f * sine01(lfo_ph[(i + 1) & 3]);
            for (j = 0; j < n; j++) {
                float q0 = p0 + w0, q1 = p1 + w1, a, b;
                if (q0 >= 1.0f)
                    q0 -= 1.0f;
                if (q1 >= 1.0f)
                    q1 -= 1.0f;
                a = 0.6f * (blep_saw(p0, d0) - blep_saw(q0, d0));
                b = 0.6f * (blep_saw(p1, d1) - blep_saw(q1, d1));
                bl[j] += gl * a + gr * b * 0.5f;
                br[j] += gr * b + gl * a * 0.5f;
                p0 += d0;
                p1 += d1;
                if (p0 >= 1.0f)
                    p0 -= 1.0f;
                if (p1 >= 1.0f)
                    p1 -= 1.0f;
            }
        } else if (v == VP_ORGAN) {              /* the octave and the twelfth fade out towards 1.4 kHz */
            const float g2 = 0.5f * fm_clampf((1400.0f - 2.0f * pad[i].f) * (1.0f / 400.0f), 0.0f, 1.0f);
            const float g3 = 0.3f * fm_clampf((1400.0f - 3.0f * pad[i].f) * (1.0f / 400.0f), 0.0f, 1.0f);
            for (j = 0; j < n; j++) {
                float a = organ(p0, g2, g3), b = organ(p1, g2, g3);
                bl[j] += gl * a + gr * b * 0.5f;
                br[j] += gr * b + gl * a * 0.5f;
                p0 += d0;
                p1 += d1;
                if (p0 >= 1.0f)
                    p0 -= 1.0f;
                if (p1 >= 1.0f)
                    p1 -= 1.0f;
            }
        } else {
            for (j = 0; j < n; j++) {
                float a = blep_saw(p0, d0), b = blep_saw(p1, d1);
                bl[j] += gl * a + gr * b * 0.5f;
                br[j] += gr * b + gl * a * 0.5f;
                p0 += d0;
                p1 += d1;
                if (p0 >= 1.0f)
                    p0 -= 1.0f;
                if (p1 >= 1.0f)
                    p1 -= 1.0f;
            }
        }
        if (up > 0.001f)
            for (j = 0; j < n; j++) {
                float c = 0.7f * up * blep_saw(p2, d2);
                bl[j] += c;
                br[j] += c;
                p2 += d2;
                if (p2 >= 1.0f)
                    p2 -= 1.0f;
            }
        pad[i].ph[0] = p0;
        pad[i].ph[1] = p1;
        pad[i].ph[2] = p2;
    }
    for (j = 0; j < n; j++) {
        float g, l, r;
        pad_gs += (pad_g - pad_gs) * 0.004f;
        g = lvl * pad_gs * (1.0f - 0.25f * thr_depth * (1.0f - thr[j])) * (1.0f - pad_trem * trm[j]);
        if (v == VP_CHOIR) {                     /* two formants beside each other, then a low-pass over them */
            l = svf_lp(&pad_fl2, ch_c[2], svf_bp(&ch_f[0][0], ch_c[0], bl[j]) + 0.5f * svf_bp(&ch_f[0][1], ch_c[1], bl[j]));
            r = svf_lp(&pad_fr2, ch_c[2], svf_bp(&ch_f[1][0], ch_c[0], br[j]) + 0.5f * svf_bp(&ch_f[1][1], ch_c[1], br[j]));
        } else {
            l = svf_lp(&pad_fl, pad_c, bl[j]);
            r = svf_lp(&pad_fr, pad_c, br[j]);
            if (v != VP_STRINGS) {               /* the second stage: 24 dB an octave */
                l = svf_lp(&pad_fl2, pad_c, l);
                r = svf_lp(&pad_fr2, pad_c, r);
            }
        }
        l *= g;
        r *= g;
        mixl[j] += l;
        mixr[j] += r;
    }
}

static inline float drive(float x) { return x / (1.0f + (x < 0.0f ? -x : x)); }

/* The bass, driven as the build rises. Sub: a sine and its octave. Pulse: the sine and a saw under a low-pass that
 * each pulse opens. Reese: the sine and two detuned saws an octave up, low-passed. Pluck: the sine, and a saw that
 * each pulse plucks, on the root and on its octave in turn. */
static void render_bass(uint32_t n)
{
    const int v = v_cur[0];
    float d = bass.f * (1.0f / EN_SR), p0 = bass.ph[0], p1 = bass.ph[1], p2 = bass.ph[2], p3 = bass.ph[3];
    float d2 = v == VB_REESE ? 2.0f * d * 1.0045f : v == VB_PLUCK ? d * bass_mul : d;
    float d3 = v == VB_REESE ? 2.0f * d / 1.0045f : 2.0f * d2 * 1.003f;
    /* the pulse's saw is at the sine's pitch, and a saw's first partial is the sine turned over: taken off, they add */
    const float g3 = v == VB_REESE ? 1.0f : 0.5f, gs = v == VB_REESE ? 0.5f : -0.7f, g0 = v == VB_REESE ? 0.75f : 0.6f;
    float dr = bass_drive, norm = (1.0f + dr) / dr;
    uint32_t j;
    for (j = 0; j < n; j++) {
        float s, y;
        if (v == VB_SUB) {
            s = sine01(p0) + 0.3f * sine01(p1);
        } else {
            const float x = blep_saw(p2, d2) + g3 * blep_saw(p3, d3);
            float lp;
            if (v == VB_PLUCK) {                 /* two one-pole low-passes, moved every sample: a pluck has no click */
                float a;
                bass_pl += (thr[j] - bass_pl) * 0.004f;
                a = bass_c[0] + bass_c[1] * bass_pl;
                bass.fl.a += (x - bass.fl.a) * a;
                bass.fl.b += (bass.fl.a - bass.fl.b) * a;
                lp = 2.2f * bass_pl * bass.fl.b;
            } else {
                lp = svf_lp(&bass.fl, bass_c, x);
            }
            s = g0 * sine01(p0) + gs * lp;
            p2 += d2;
            p3 += d3;
            if (p2 >= 1.0f)
                p2 -= 1.0f;
            if (p3 >= 1.0f)
                p3 -= 1.0f;
        }
        y = drive(s * dr) * norm * bass_g * ((1.0f - thr_depth) + thr_depth * thr[j]);
        mixl[j] += y;
        mixr[j] += y;
        p0 += d;
        p1 += d + d;
        if (p0 >= 1.0f)
            p0 -= 1.0f;
        if (p1 >= 1.0f)
            p1 -= 1.0f;
    }
    bass.ph[0] = p0;
    bass.ph[1] = p1;
    bass.ph[2] = p2;
    bass.ph[3] = p3;
}

static void render_growl(uint32_t n)            /* saws on the root and its fifth, a pair each, driven, low-passed */
{
    static const float RATIO[4] = {1.0f, 1.0058f, 1.4983f, 1.4897f};
    float d[4], p[4], dr = gr_drive, norm = (1.0f + dr) / dr;
    uint32_t j;
    int i;
    for (i = 0; i < 4; i++) {
        d[i] = growl.f * RATIO[i] * (1.0f / EN_SR);
        p[i] = growl.ph[i];
    }
    for (j = 0; j < n; j++) {
        float a = blep_saw(p[0], d[0]), b = blep_saw(p[1], d[1]), c = blep_saw(p[2], d[2]), e = blep_saw(p[3], d[3]);
        float g = gr_g * ((1.0f - 0.6f * thr_depth) + 0.6f * thr_depth * thr[j]);
        float l = svf_lp(&gr_fl, gr_c, drive((a + 0.7f * c + 0.3f * b) * dr) * norm) * g;
        float r = svf_lp(&gr_fr, gr_c, drive((b + 0.7f * e + 0.3f * a) * dr) * norm) * g;
        mixl[j] += l;
        mixr[j] += r;
        rsend[j] += 0.15f * (l + r);
        for (i = 0; i < 4; i++) {
            p[i] += d[i];
            if (p[i] >= 1.0f)
                p[i] -= 1.0f;
        }
    }
    for (i = 0; i < 4; i++)
        growl.ph[i] = p[i];
}

/* sines an octave over the pad's notes, or on them where the octave is over 1 kHz, glinting, mostly in the reverb */
static void render_shimmer(uint32_t n)
{
    static const float PL[EN_NPAD] = {0.3f, 0.8f, 0.5f, 0.65f};
    uint32_t j;
    int i;
    for (i = 0; i < EN_NPAD; i++) {
        float f = pad[i].f * (pad[i].f > 500.0f ? 1.0f : 2.0f), d0 = f * (1.0f / EN_SR), d1 = f * 2.003f * (1.0f / EN_SR);
        float p0 = shim[i].ph[0], p1 = shim[i].ph[1], g = shim_g * shim[i].amp, gl = PL[i], gr = 1.1f - PL[i];
        /* no steady tone over 1 kHz: it pierces */
        const float g1 = d1 > 1000.0f / EN_SR ? 0.0f : 0.3f * (1.0f + ttone);
        if (g < 1e-5f)
            continue;
        if (ttone < 0.0f)                        /* a sine has nothing for a low-pass: the higher notes are softer instead */
            g /= 1.0f - 2.0f * ttone * f * f * (1.0f / (700.0f * 700.0f));
        for (j = 0; j < n; j++) {
            float y = (sine01(p0) + g1 * sine01(p1)) * g * (1.0f - shim_trem * trm[j]);
            mixl[j] += 0.4f * gl * y;
            mixr[j] += 0.4f * gr * y;
            p0 += d0;
            p1 += d1;
            if (p0 >= 1.0f)
                p0 -= 1.0f;
            if (p1 >= 1.0f)
                p1 -= 1.0f;
        }
        shim[i].ph[0] = p0;
        shim[i].ph[1] = p1;
    }
}

static void render_arp(uint32_t n)              /* a saw, plucked: its low-pass and its level fall after each note */
{
    float d = arp.f * (1.0f / EN_SR), p = arp.ph, e = arp.e, t = arp.env, gl = arp.gl;
    const float side = arp.pan ? 0.75f : 0.4f;
    uint32_t j;
    for (j = 0; j < n; j++) {
        float y;
        t *= arp_dec;
        e += (t - e) * 0.008f;                   /* in over 3 ms: no click */
        gl += (side - gl) * 0.008f;              /* the last note still rings when the next one changes sides */
        y = svf_lp(&arp.fl, arp_c, blep_saw(p, d)) * e * arp_g;
        mixl[j] += 0.6f * gl * y;
        mixr[j] += 0.6f * (1.15f - gl) * y;
        p += d;
        if (p >= 1.0f)
            p -= 1.0f;
    }
    arp.ph = p;
    arp.e = e;
    arp.env = t;
    arp.gl = gl;
}

/* The bells: struck, each rings out by itself. The twelfth dies away first, so a bell begins bright and ends as
 * the note alone. A low-pass keeps the first of it dark. */
static inline float tri(float p) { return 4.0f * (p < 0.5f ? p : 1.0f - p) - 1.0f; }
static void render_bells(uint32_t n)
{
    static const float PL[EN_NBELL] = {0.3f, 0.75f, 0.5f, 0.6f};
    float bl[BLK], br[BLK];
    uint32_t j;
    int i;
    for (j = 0; j < n; j++)
        bl[j] = br[j] = 0.0f;
    for (i = 0; i < EN_NBELL; i++) {
        float d = bell[i].f * (1.0f / EN_SR), d3 = 3.0f * d, p = bell[i].p, p3 = bell[i].p3;
        float t = bell[i].env, t3 = bell[i].env3, e = bell[i].e;
        /* the twelfth fades out towards 1.6 kHz */
        const float g3 = bell_g3 * fm_clampf((1600.0f - 3.0f * bell[i].f) * (1.0f / 500.0f), 0.0f, 1.0f);
        if (t < 1e-4f && e < 1e-4f)
            continue;
        for (j = 0; j < n; j++) {
            float y;
            t *= bell_dec;
            t3 *= bell_dec3;
            e += (t - e) * 0.008f;               /* in over 3 ms: no click */
            y = (tri(p) + g3 * t3 * tri(p3)) * e;
            bl[j] += PL[i] * y;
            br[j] += (1.05f - PL[i]) * y;
            p += d;
            p3 += d3;
            if (p >= 1.0f)
                p -= 1.0f;
            if (p3 >= 1.0f)
                p3 -= 1.0f;
        }
        bell[i].p = p;
        bell[i].p3 = p3;
        bell[i].env = t;
        bell[i].env3 = t3;
        bell[i].e = e;
    }
    for (j = 0; j < n; j++) {
        const float l = svf_lp(&bell_fl, bell_c, bl[j]) * bell_g, r = svf_lp(&bell_fr, bell_c, br[j]) * bell_g;
        mixl[j] += l;
        mixr[j] += r;
    }
}

/* The lead. Saw: two saws, low-passed. Bowed: the same, in slowly and out slowly, darker. Whistle: a sine and a
 * little of its octave. Brass: the saws under a low-pass that each note opens, a little driven. */
static void render_lead(uint32_t n)
{
    static const float ATT[EN_NVLEAD] = {0.0006f, 0.00013f, 0.0004f, 0.0003f};
    static const float REL[EN_NVLEAD] = {0.00008f, 0.00005f, 0.0001f, 0.00007f};
    static const float LVL[EN_NVLEAD] = {1.0f, 1.45f, 0.35f, 2.0f};   /* as loud as each other */
    const int v = v_cur[3];
    float f = mtof(lead.f) * (1.0f + lead.vib), d0 = f * 1.0029f * (1.0f / EN_SR), d1 = f * 0.9971f * (1.0f / EN_SR);
    float p0 = lead.ph[0], p1 = lead.ph[1], e = lead.env, tgt = lead.gate ? lead.vel : 0.0f;
    const float k = lead.gate ? ATT[v] : REL[v], g = lead_g * LVL[v];
    uint32_t j;
    if (v == VL_WHISTLE) {
        d0 = f * (1.0f / EN_SR);
        d1 = d0 + d0;
    }
    for (j = 0; j < n; j++) {
        float y;
        e += (tgt - e) * k;
        if (v == VL_WHISTLE)
            y = (sine01(p0) + 0.12f * sine01(p1)) * e * g;
        else if (v == VL_BRASS)
            y = drive(1.8f * svf_lp(&lead.fl, lead_c, 0.5f * (blep_saw(p0, d0) + blep_saw(p1, d1)))) * e * g;
        else
            y = svf_lp(&lead.fl, lead_c, 0.5f * (blep_saw(p0, d0) + blep_saw(p1, d1))) * e * g;
        mixl[j] += y;
        mixr[j] += y;
        p0 += d0;
        p1 += d1;
        if (p0 >= 1.0f)
            p0 -= 1.0f;
        if (p1 >= 1.0f)
            p1 -= 1.0f;
    }
    lead.ph[0] = p0;
    lead.ph[1] = p1;
    lead.env = e;
}

static float rev_send, echo_send;

/* A chorus as in a Juno-60, on what is in mixl and mixr when it runs. Both sides go into one short delay. Each side
 * keeps its own sound and adds the delay read at one place. A slow triangle moves the two places opposite ways
 * between 1.66 and 5.35 ms, so each side's overtones fade in and out one after another, and the pitch hardly moves.
 * Up to 50 the amount brings the delayed sound in. From there to 100 the places swing further, out to 0.5 and 6.5 ms,
 * and the triangle goes from 0.51 to 1.2 Hz: the pitch then moves about 25 cents, against the Juno's 11. The delay gets little under 150 Hz: there a delay this short takes the bottom away.
 * The triangle is worked out every CH_STEP samples, and the places move in a straight line between. */
#define CH_STEP 32u
static inline float ch_tap(const chorus_t *c, float delay)
{
    const float at = (float)c->w - delay + (float)CH_N;
    const uint32_t k = (uint32_t)at;
    const float f = at - (float)k;
    return c->buf[k & (CH_N - 1u)] + (c->buf[(k + 1u) & (CH_N - 1u)] - c->buf[k & (CH_N - 1u)]) * f;
}
static void chorus(chorus_t *c, uint32_t n)
{
    const float mid = EN_SR * 0.0035f, a = c->amt, top = fm_maxf(2.0f * a - 1.0f, 0.0f);
    const float swing = EN_SR * (0.00184f + 0.00116f * top), dsw = (swing - c->sw) / (float)n;   /* it glides there */
    const float wet = 0.9f * fm_minf(2.0f * a, 1.0f);
    const float hp = 6.2832f * 150.0f / EN_SR;
    const float rate = (0.513f + 0.687f * top) / EN_SR;
    uint32_t j = 0;
    if (a < 1e-4f) {
        if (!c->empty) {
            for (j = 0; j < CH_N; j++)
                c->buf[j] = 0.0f;
            c->lp = c->hp[0] = c->hp[1] = 0.0f;
            c->empty = 1;
        }
        c->sw = swing;
        return;
    }
    c->empty = 0;
    while (j < n) {
        const uint32_t m = n - j < CH_STEP ? n - j : CH_STEP, end = j + m;
        float d = c->sw * tri(c->ph), step;
        c->ph += (float)m * rate;
        if (c->ph >= 1.0f)
            c->ph -= 1.0f;
        c->sw += dsw * (float)m;
        step = (c->sw * tri(c->ph) - d) / (float)m;
        for (; j < end; j++) {
            float y;
            c->lp += (0.5f * (mixl[j] + mixr[j]) - c->lp) * 0.5f;   /* a delay of this kind is a little dull */
            c->hp[0] = fm_flush(c->hp[0] + (c->lp - c->hp[0]) * hp);
            y = c->lp - c->hp[0];
            c->hp[1] = fm_flush(c->hp[1] + (y - c->hp[1]) * hp);
            c->buf[c->w] = y - c->hp[1];
            mixl[j] += wet * ch_tap(c, mid + d);
            mixr[j] += wet * ch_tap(c, mid - d);
            c->w = (c->w + 1u) & (CH_N - 1u);
            d += step;
        }
    }
    c->sw = swing;
}
/* the layer in mixl and mixr through its chorus, and from there into the sum of the layers before it, into the
 * reverb (times rv) and into the echo (times ec); mixl and mixr are left empty */
static float suml[BLK], sumr[BLK];
static void layer_done(int unit, float rv, float ec, uint32_t n)
{
    uint32_t j;
    chorus(&cho[unit], n);
    for (j = 0; j < n; j++) {
        const float m = mixl[j] + mixr[j];
        suml[j] += mixl[j];
        sumr[j] += mixr[j];
        rsend[j] += rv * m;
        esend[j] += ec * m;
        mixl[j] = mixr[j] = 0.0f;
    }
}

static void render_chunk(int32_t *out, uint32_t n, float gain)
{
    static const float TOP_RV[EN_NVTOP] = {2.05f, 0.87f, 0.7f}, TOP_EC[EN_NVTOP] = {1.14f, 1.3f, 0.45f};
    uint32_t j;
    float t = since_tick, inv = 1.0f / step_len;
    for (j = 0; j < n; j++) {
        float x;
        mixl[j] = mixr[j] = suml[j] = sumr[j] = rsend[j] = esend[j] = 0.0f;
        thr_env *= thr_decay;
        thr_g += (thr_env - thr_g) * 0.012f;     /* the pulse's rise: about 2 ms */
        thr[j] = thr_g;
        x = (t + (float)j) * inv;
        x -= (float)(int)x;
        trm[j] = 0.5f - 0.5f * sine01(x < 0.75f ? x + 0.25f : x - 0.75f);   /* 0 on the sixteenth, 1 between */
    }
    if (run > 1e-4f)
        render_pad(n);
    layer_done(CH_PAD, 0.35f, 0.0f, n);
    if (run > 1e-4f && v_cur[2] == VT_SHIMMER && shim_g > 1e-5f)
        render_shimmer(n);
    if (v_cur[2] == VT_ARP && arp_g > 1e-5f && arp.env > 1e-4f)
        render_arp(n);
    if (v_cur[2] == VT_BELLS && bell_g > 1e-5f)
        render_bells(n);
    layer_done(CH_TOP, TOP_RV[v_cur[2]], TOP_EC[v_cur[2]], n);
    if (lead.gate || lead.env > 1e-4f)
        render_lead(n);
    layer_done(CH_LEAD, 0.5f, 0.5f, n);
    if (run > 1e-4f)
        render_bass(n);
    layer_done(CH_BASS, 0.0f, 0.0f, n);
    for (j = 0; j < n; j++) {
        mixl[j] = suml[j];
        mixr[j] = sumr[j];
    }
    if (run > 1e-4f && gr_g > 1e-5f)             /* the growl passes no chorus */
        render_growl(n);
    for (j = 0; j < n; j++) {
        float wl, wr, l, r, el, er;
        echo(esend[j] * echo_send, &el, &er);
        reverb((rsend[j] + 0.3f * (el + er)) * rev_send, &wl, &wr);
        float pk, want;
        l = (mixl[j] + el + wl) * gain * out_lvl;
        r = (mixr[j] + er + wr) * gain * out_lvl;
        pk = fm_maxf(fm_fabsf(l), fm_fabsf(r));
        want = pk > LIM_T ? LIM_T / pk : 1.0f;
        lim_g += (want - lim_g) * (want < lim_g ? 1.0f / (0.0015f * EN_SR) : 1.0f / (0.3f * EN_SR));
        out[2 * j] = (int32_t)(out_clip(l * lim_g) * 8300000.0f);
        out[2 * j + 1] = (int32_t)(out_clip(r * lim_g) * 8300000.0f);
    }
}

/* A level knob's gain, 0..1: the square of its value, so 70 is 6 dB under 100 and a mood's levels (80 at most) have
 * room over them. */
static float level(int p) { return (float)par[p] * (float)par[p] * 0.0001f; }

static void control(uint32_t n)                 /* once a chunk: the slow things */
{
    const float dt = (float)n * (1.0f / EN_SR);
    float b, warm, ceil_oct, cut, swell, t;
    int i, last2;
    for (i = 0; i < 6; i++) {
        lfo_ph[i] += LFO_HZ[i] * dt;
        if (lfo_ph[i] >= 1.0f)
            lfo_ph[i] -= 1.0f;
    }
    run += ((en_playing ? 1.0f : 0.0f) - run) * fm_minf(dt * (en_playing ? 1.2f : 0.7f), 1.0f);
    en_level = run;
    mid += ((par[P_ALONE] ? 1.0f : 0.0f) - mid) * fm_minf(dt * 0.8f, 1.0f);
    {
        float floor = (float)par[P_BUILD] * 0.01f;
        t = en_playing ? floor + (1.0f - floor) * arc_value() : floor;
    }
    build += (t - build) * fm_minf(dt * 1.2f, 1.0f);
    b = build;
    en_build = b;
    en_arcing = (uint8_t)(par[P_ARC] || phase != EN_CALM);
    dense = smooth01(0.45f, 0.8f, b);
    for (i = 0; i < 2; i++) {                    /* a layer that rests fades out over a few seconds, and in a little faster */
        const int off = phase == EN_CALM && (rest >> i & 1);
        rest_g[i] += ((off ? 0.0f : 1.0f) - rest_g[i]) * fm_minf(dt * (off ? 0.4f : 0.8f), 1.0f);
    }
    for (i = 0; i < 4; i++) {                    /* an instrument swapped: its layer out, changed, in again */
        if (v_cur[i] != par[P_VBASS + i]) {
            v_fade[i] -= dt * 40.0f;
            if (v_fade[i] <= 0.0f) {
                v_fade[i] = 0.0f;
                v_cur[i] = par[P_VBASS + i];
            }
        } else if (v_fade[i] < 1.0f) {
            v_fade[i] = fm_minf(v_fade[i] + dt * 40.0f, 1.0f);
        }
    }

    /* a chord's swell: down over the two sixteenths before the next chord, up again after it */
    last2 = en_playing && bar_in_slot == bars_per - 1 && ((sixteenth - 1u) & 15u) >= 14u;
    swell = 0.25f + 2.2f * (float)par[P_SWELL] * 0.01f;   /* seconds */
    t = last2 ? 0.3f : 1.0f;
    bloom += (t - bloom) * fm_minf(dt / (last2 ? 0.07f : swell * (1.0f - 0.5f * b)), 1.0f);
    bloom2 += (bloom - bloom2) * fm_minf(dt * 1.1f, 1.0f);

    /* the pulse */
    thr_depth = (float)par[P_PULSE] * 0.01f;
    thr_decay = fm_expf(-4.5f / (step_len * (float)(pulse_mask() + 1u) * (1.0f - 0.5f * dense)));

    /* pitches: the pad's and the sub's glide to their notes in about 40 ms */
    t = fm_minf(dt * 25.0f, 1.0f);
    for (i = 0; i < EN_NPAD; i++) {
        float f = mtof((float)pad[i].note);
        pad[i].f = pad[i].f > 1.0f ? pad[i].f + (f - pad[i].f) * t : f;
    }
    {
        float f = mtof((float)bass.note);
        bass.f = bass.f > 1.0f ? bass.f + (f - bass.f) * t : f;
        growl.f = bass.f * 2.0f;
    }

    /* the bass */
    bass_g = run * 0.9228f * level(P_BASS) * (0.35f + 0.65f * b) * v_fade[0] * rest_g[0];
    bass_drive = 0.6f + 1.8f * b;
    if (v_cur[0] == VB_PULSE) {                  /* each pulse opens its low-pass, further as the build rises */
        t = (1.0f - thr_depth) * 0.5f + thr_depth * thr_g;
        svf_coefs(bass_c, 100.0f * fm_exp2f((0.35f + 0.65f * t) * (1.4f + 1.4f * b)), 0.9f);
    } else if (v_cur[0] == VB_PLUCK) {           /* from 110 Hz, and how far each pluck opens it, as one-pole coefficients */
        bass_c[0] = 6.2832f * 110.0f / EN_SR;
        bass_c[1] = bass_c[0] * (fm_exp2f(1.5f + 1.0f * b) - 1.0f);
    } else {
        svf_coefs(bass_c, 130.0f * fm_exp2f(0.5f + 1.7f * b + 0.25f * sine01(lfo_ph[1])), 1.1f);
    }

    /* the pad: P_WARMTH, its Tone, is its cutoff at calm. Without Alone it stays under the middle at calm (about 500 Hz), and the
     * upper half of the build opens it to about 2.3 kHz. In the tremolo moods it trembles in sixteenths at the peak. */
    warm = (float)par[P_WARMTH] * 0.01f;
    t = smooth01(0.4f, 1.0f, b);
    ceil_oct = fm_minf(1.75f + 2.2f * t + 2.9f * mid, 4.65f);   /* octaves over 150 Hz */
    pad_trem = 0.45f * (float)par[P_TREM] * 0.01f * smooth01(0.55f, 1.0f, b);
    cut = fm_minf(0.4f + 1.6f * warm + 1.3f * b + 2.2f * t + 0.9f * mid, ceil_oct) + 1.3f * (bloom - 1.0f) +
          0.12f * sine01(lfo_ph[4]);
    svf_coefs(pad_c, 150.0f * fm_exp2f(cut), 1.3f);
    if (v_cur[1] == VP_CHOIR) {                  /* the vowel: "oo" while the pad is closed, "ah" when it is open */
        const float vow = fm_clampf((cut - 0.8f) * (1.0f / 2.6f), 0.0f, 1.0f);
        svf_coefs(ch_c[0], 320.0f * fm_exp2f(vow), 0.25f);
        svf_coefs(ch_c[1], 800.0f * fm_exp2f(0.45f * vow), 0.2f);
        svf_coefs(ch_c[2], 1300.0f * fm_exp2f(0.8f * vow), 1.2f);
        ch_lvl = 0.65f + 0.35f * vow;
    }
    pad_g = run * 0.6384f * level(P_PAD) * (0.28f + 0.72f * b) * bloom * v_fade[1] * rest_g[1] *
            (1.0f + 0.9f * (1.0f - mid) * (1.0f - warm) * (1.0f - t));   /* louder while it is closed and dark */
    pad_up = 0.45f * smooth01(0.5f, 0.95f, b);
    ens_slow = wrap1(ens_slow + 0.63f * dt);
    ens_fast = wrap1(ens_fast + 6.1f * dt);
    out_lvl = fm_exp2f(0.548f - 3.405f * b + 1.578f * b * b + 0.33f * smooth01(0.5f, 1.0f, b));

    /* the growl: a part of the bass, so the bass's level is its level too; at 54 it is the mood's own value */
    t = smooth01(0.3f, 1.0f, b) * (float)par[P_GROWL] * 0.01f * level(P_BASS) * (1.0f / 0.2916f);
    gr_g = run * 0.2f * t * (0.7f + 0.3f * bloom) * rest_g[0];
    gr_drive = 1.0f + 7.0f * fm_minf(t, 1.0f);
    cut = fm_minf(0.6f + 3.1f * b + 0.4f * sine01(lfo_ph[5]), 2.1f + 1.6f * smooth01(0.4f, 1.0f, b) + 1.9f * mid);
    svf_coefs(gr_c, 150.0f * fm_exp2f(cut), 0.9f);

    ttone = ((float)par[P_TTONE] - 50.0f) * 0.02f;
    if (ttone < 0.0f)                            /* further down it takes the notes themselves, not their brightness */
        ttone *= 0.5f;

    /* the shimmer: each voice glints on its own */
    shim_g = run * 0.3492f * level(P_TOP) * (0.2f + 0.8f * b) * bloom2 * v_fade[2];
    shim_trem = 0.85f * (float)par[P_TREM] * 0.01f * smooth01(0.45f, 0.95f, b);
    for (i = 0; i < EN_NPAD; i++) {
        if (shim[i].left <= n) {
            shim[i].tgt = 0.25f + 0.75f * frand();
            shim[i].left = (uint32_t)((1.5f + 5.0f * frand()) * EN_SR);
        } else {
            shim[i].left -= n;
        }
        shim[i].amp += (shim[i].tgt - shim[i].amp) * fm_minf(dt * 0.9f, 1.0f);
    }

    /* the arpeggio: each note opens its low-pass, further as the build rises */
    arp_g = run * 1.1109f * level(P_TOP) * (0.4f + 0.6f * b) * v_fade[2];
    arp_dec = fm_expf(-1.0f / (0.28f * EN_SR));
    arp.fenv *= fm_expf(-dt * 10.0f);
    svf_coefs(arp_c, 300.0f * fm_exp2f(arp.fenv * (1.0f + 1.6f * b + 0.6f * mid) + 0.24f + 1.5f * ttone), 0.8f);

    for (i = 0; i < CH_UNITS; i++)
        cho[i].amt += ((float)par[P_CHPAD + i] * 0.01f - cho[i].amt) * fm_minf(dt * 6.0f, 1.0f);

    /* the bells: more of the twelfth as the build rises, so their first moment is brighter */
    bell_g = run * 0.9f * level(P_TOP) * (0.45f + 0.55f * b) * v_fade[2];
    bell_g3 = 0.3f + 0.4f * b;
    bell_dec = fm_expf(-1.0f / (0.9f * EN_SR));
    bell_dec3 = fm_expf(-1.0f / (0.25f * EN_SR));
    svf_coefs(bell_c, 1100.0f * fm_exp2f(0.5f * b + 1.5f * ttone), 1.3f);

    /* the lead: brighter as the build rises */
    lead_g = 0.4688f * level(P_LEAD) * v_fade[3];
    {
        float gs = 0.004f + 0.4f * (float)par[P_GLIDE] * 0.01f * (float)par[P_GLIDE] * 0.01f;
        lead.f += (lead.ft - lead.f) * fm_minf(dt / gs, 1.0f);
        lead.age += dt;
        lfo_ph[3] += 5.2f * dt;
        if (lfo_ph[3] >= 1.0f)
            lfo_ph[3] -= (float)(int)lfo_ph[3];
        if (v_cur[3] == VL_BOWED) {
            lead.vib = 0.009f * smooth01(0.4f, 1.2f, lead.age) * sine01(lfo_ph[3]);
            svf_coefs(lead_c, 200.0f * fm_exp2f(3.2f * (float)par[P_LTONE] * 0.01f + 0.9f * b) * (0.4f + 0.6f * lead.env),
                      0.7f);
        } else if (v_cur[3] == VL_BRASS) {
            lead.vib = 0.007f * smooth01(0.35f, 1.0f, lead.age) * sine01(lfo_ph[3]);
            svf_coefs(lead_c, 170.0f * fm_exp2f(3.4f * (float)par[P_LTONE] * 0.01f + 0.9f * b) *
                                  (0.2f + 0.8f * lead.env * lead.env), 1.0f);
        } else {
            lead.vib = (v_cur[3] == VL_WHISTLE ? 0.008f * smooth01(0.1f, 0.5f, lead.age)
                                               : 0.006f * smooth01(0.3f, 0.9f, lead.age)) * sine01(lfo_ph[3]);
            svf_coefs(lead_c, 260.0f * fm_exp2f(3.6f * (float)par[P_LTONE] * 0.01f + 0.9f * b) * (0.55f + 0.45f * lead.env),
                      1.1f);
        }
    }

    /* the space */
    echo_send = (float)par[P_ECHO] * 0.01f;
    rev_send = 0.5f * (float)par[P_REVERB] * 0.01f;
    pl_decay += (pl_decay_t - pl_decay) * 0.002f;
    pl_dd2 = fm_clampf(pl_decay + 0.15f, 0.25f, 0.5f);
    en_slot_pos = en_playing ? ((float)(bar_in_slot * 16) + (float)((sixteenth - 1u) & 15u)) / (float)(bars_per * 16)
                             : 0.0f;
}

void en_render(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    const float gain = (float)gain_q12 * (1.0f / 4096.0f) * 2.0f;
    drain();
    if (en_ext && ++ext_age > 100u)
        en_ext = 0;
    while (n) {
        uint32_t k = n > BLK ? BLK : n;
        int timed = en_playing && !en_ext;
        if (timed) {
            if (pulse_left <= 0.0f) {
                clock_pulse();
                pulse_left += step_len * (1.0f / 6.0f);
            }
            if ((float)k > pulse_left)
                k = (uint32_t)pulse_left + 1u;
        }
        if (k > n)
            k = n;
        if (timed)
            pulse_left -= (float)k;
        control(k);
        render_chunk(out, k, gain);
        since_tick += (float)k;
        out += 2 * k;
        n -= k;
    }
}
