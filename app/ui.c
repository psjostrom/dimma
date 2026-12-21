/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 psjostrom */
/* DIMMA UI: the panel and the screen. The screen is read from a few steps away, with an instrument in hand, so the four knobs of
 * a page fill it: a row each, the knob's name and its value as large as they fit (FONT_V, app/big_font.h). Over them,
 * the page, the chord playing and where the loop is. Part of the unity build (after gfx.c and project.c); the host
 * simulator includes it too.
 *
 *   white keys         the lead, in the scale; with HOME held, any key sets the key's root
 *   with EDIT held     white keys enter a loop of your own, one to four chords
 *   PLAY               plays / rests                     REC   a climb starts now; during one, it falls
 *   SEL (SELECT down)  ALONE on / off                    OCT- / OCT+   the lead's octave
 *   ALGORITHM          the scale                         PRESETS       the mood (the key and the loop stay)
 *   SELECT             the pages, in turn
 *   HOME EDIT ARP SEQ ENV LFO FX GLO   the pages: PLAY, CHORDS, BASS, PAD, TOP, LEAD, SPACE, SETUP
 *   KNOB 1-4           the page's values, top to bottom
 *   SAVE               saves (it also saves by itself a few seconds after a change, while resting);
 *                      held 1.5 s: the mood back to its recipe */
#include "fastmath.h"
#include "big_font.h"

enum { V_PLAY, V_CHORDS, V_BASS, V_PAD, V_TOP, V_LEAD, V_SPACE, V_SETUP, NVIEWS };
static const char *const VIEW_NAME[NVIEWS] = {"PLAY", "CHORDS", "BASS", "PAD", "TOP", "LEAD", "SPACE", "SETUP"};
static const uint8_t VIEW_BTN[NVIEWS] = {B_HOME, B_EDIT, B_ARP, B_SEQ, B_ENV, B_LFO, B_FX, B_GLO};
enum { K_LEDS = 100, K_CPU, K_NONE };
static const uint8_t VIEW_KNOB[NVIEWS][4] = {
    {P_BUILD, P_ARC, P_TEMPO, P_VARY},
    {P_ROOT, P_MODE, P_LOOP, P_BARS},
    {P_VBASS, P_BASS, P_PULSE, P_CHBASS},
    {P_VPAD, P_PAD, P_WARMTH, P_CHPAD},
    {P_VTOP, P_TOP, P_TTONE, P_CHTOP},
    {P_VLEAD, P_LEAD, P_LTONE, P_CHLEAD},
    {P_ECHO, P_ETIME, P_REPEATS, P_REVERB},
    {P_TUNE, K_LEDS, K_CPU, K_NONE},
};
static const char *const KNOB_LABEL[NVIEWS][4] = {
    {"BUILD", "ARC", "TEMPO", "VARY"},
    {"KEY", "SCALE", "", "BARS"},
    {"SOUND", "LEVEL", "PULSE", "CHORUS"},
    {"SOUND", "LEVEL", "TONE", "CHORUS"},
    {"SOUND", "LEVEL", "TONE", "CHORUS"},
    {"SOUND", "LEVEL", "TONE", "CHORUS"},
    {"ECHO", "TIME", "REPEATS", "REVERB"},
    {"TUNE", "LIGHTS", "CPU", ""},
};

/* the screen's colours: a dark blue-black, pale text, a cold accent for what moves, a warm one for the climb */
#define K_BG RGB(6, 10, 16)
#define K_PANEL RGB(26, 40, 56)
#define K_LINE RGB(40, 54, 70)
#define K_DIM RGB(130, 150, 166)
#define K_TEXT RGB(236, 242, 246)
#define K_ACC RGB(124, 196, 222)
#define K_WARM RGB(240, 176, 96)
#define K_LOW RGB(214, 96, 70)

static struct {
    uint8_t view;
    uint32_t btn, keys, btn_used;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];               /* detents in the current quick run, per knob (accel) */
    uint32_t down_t[NB];               /* when each button went down */
    uint8_t reset_done;                /* SAVE held: the mood went back to its recipe this hold */
    uint8_t dirty;                     /* the project changed since the last save */
    uint32_t act_t;
    char msg[2][24];
    uint32_t msg_until;
    int8_t touched;                    /* the knob turned last (0..3): its row is lit for a moment */
    uint32_t touch_until;
    uint8_t key_note[NKEYS];           /* the note each held key plays (its octave as it was pressed) */
    uint8_t own[EN_NSLOT], own_n;      /* EDIT held: the chords tapped so far */
    uint32_t frame;
    uint32_t sig[5];                   /* what the header and each row show: redrawn when it changes */
} ui;

/* a message for a moment in the header, and to a screen reader (announce.c, fm1-reader) */
static void say(const char *a, const char *b)
{
    uint32_t i, k = 0;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    if (ann_on()) {
        for (i = 0; ui.msg[0][i]; i++)
            t[k++] = ui.msg[0][i];
        if (ui.msg[1][0])
            t[k++] = ' ';
        for (i = 0; ui.msg[1][i]; i++)
            t[k++] = ui.msg[1][i];
        t[k] = 0;
        ann_say(t, 0, ANN_NOW);
    }
}
void ui_say(const char *a, const char *b) { say(a, b); }

static void itoa_u(uint32_t v, char *b)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v && n < 11);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void caps(char *d, const char *s, int n)  /* s in capitals, at most n - 1 characters */
{
    int i;
    for (i = 0; i < n - 1 && s[i]; i++)
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}

static void mark_dirty(void) { ui.dirty = 1; }
int ui_dirty(void) { return ui.dirty != 0; }

/* ------------------------------------------------------------- chords --- */
static uint32_t pool_now(void) { return EN_MODE_POOL[proj.par[P_MODE]]; }

static void chord_text(int deg, char *b)        /* the chord on a scale degree, in the key: "Em", "C" */
{
    int pcs[4], n = en_chord_tones(pool_now(), proj.par[P_ROOT], deg, pcs);
    en_chord_name(pcs, n < 3 ? n : 3, b);
}
static void loop_text(char *b, int n)           /* the loop's chords, a space between */
{
    uint8_t deg[EN_NSLOT];
    int k = en_loop_slots(proj.par, deg), i, j = 0;
    for (i = 0; i < k; i++) {
        char c[12];
        int m;
        chord_text(deg[i], c);
        if (i && j < n - 1)
            b[j++] = ' ';
        for (m = 0; c[m] && j < n - 1; m++)
            b[j++] = c[m];
    }
    b[j] = 0;
}

/* ------------------------------------------------------------ values --- */
static int knob_get(int k) { return k < P_NPARAMS ? proj.par[k] : k == K_LEDS ? proj.leds : 0; }
static void knob_range(int k, int *lo, int *hi)
{
    *lo = k < P_NPARAMS ? en_param_info(k)->lo : 0;
    *hi = k < P_NPARAMS ? en_param_info(k)->hi : k == K_LEDS ? 2 : 0;
}
static void knob_text(int k, char *b)           /* 24 bytes */
{
    if (k == P_LOOP) {
        loop_text(b, 24);
    } else if (k == P_ROOT) {                    /* a note keeps its flat: "Eb" */
        const char *n = EN_NOTE_NAME[proj.par[P_ROOT]];
        while ((*b++ = *n++))
            ;
    } else if (k < P_NPARAMS) {
        char t[12];
        en_param_text(k, knob_get(k), t);
        caps(b, t, 12);
    } else if (k == K_LEDS) {                    /* On: the keys, and the unlit buttons glow; Keys: no glow */
        const char *n = proj.leds == 2 ? "KEYS" : proj.leds ? "ON" : "OFF";
        while ((*b++ = *n++))
            ;
    } else if (k == K_CPU) {
        itoa_u(plat_cpu_pct(), b);
        while (*b)
            b++;
        b[0] = '%';
        b[1] = 0;
    } else {
        b[0] = 0;
    }
}

static void knob_set(int k, int v)
{
    int lo, hi;
    if (k >= K_CPU)
        return;
    knob_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (v == knob_get(k))
        return;
    if (k < P_NPARAMS) {
        proj.par[k] = (int16_t)v;
        en_set(k, v);
    } else if (k == K_LEDS) {
        proj.leds = (uint8_t)v;
    }
    mark_dirty();
}

/* knob acceleration by speed (X0X's): a few clicks are one step each however quick, so small corrections stay exact;
 * a longer quick turn speeds up to 8 a detent, so half a turn sweeps 0-100. Small ranges never accelerate. */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a)
        return s;
    if (a > 1)
        dt /= a;
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 24 || accel_off || ui.enc_run[role] < 4u)
        return s;
    m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
    if (range < 100 && m > 3u)
        m = 3u;
    return s * (int32_t)m;
}

static void turn(int role, int k, int32_t e)
{
    int lo, hi;
    if (!e || k >= K_CPU)
        return;
    knob_range(k, &lo, &hi);
    knob_set(k, knob_get(k) + accel(role, e, hi - lo));
}

/* -------------------------------------------------------------- the key --- */
static void set_root(int pc)
{
    pc = (pc % 12 + 12) % 12;
    if (pc != proj.par[P_ROOT]) {
        proj.par[P_ROOT] = (int16_t)pc;
        en_set(P_ROOT, pc);
        mark_dirty();
    }
    say("KEY", EN_NOTE_NAME[pc]);
}

static void set_mode(int m)
{
    char t[12];
    m = (m % EN_NMODES + EN_NMODES) % EN_NMODES;
    proj.par[P_MODE] = (int16_t)m;
    en_set(P_MODE, m);
    caps(t, EN_MODE_NAME[m], sizeof t);
    say("SCALE", t);
    mark_dirty();
}

static void set_piece(int i)                    /* the mood playing kept as it is; mood i as it was left */
{
    char t[16];
    project_piece(i);
    project_apply();
    en_seed(plat_ms());
    en_regrow();
    caps(t, piece_name(proj.piece), sizeof t);
    say("MOOD", t);
    mark_dirty();
}

static void own_done(void)                      /* EDIT let go: the chords tapped become the loop */
{
    char t[24];
    int i;
    if (!ui.own_n)
        return;
    for (i = 0; i < EN_NSLOT; i++) {
        proj.par[P_C1 + i] = (int16_t)(i < ui.own_n ? ui.own[i] + 1 : 0);
        en_set(P_C1 + i, proj.par[P_C1 + i]);
    }
    proj.par[P_LOOP] = EN_NLOOPS;
    en_set(P_LOOP, EN_NLOOPS);
    ui.own_n = 0;
    loop_text(t, sizeof t);
    say("LOOP", t);
    mark_dirty();
}

/* ------------------------------------------------------------ buttons --- */
static void set_view(int v)
{
    ui.view = (uint8_t)v;
    ui.touch_until = 0;
}

static void button(int b)
{
    int v;
    for (v = 0; v < NVIEWS; v++)                 /* a page's button: its page */
        if (VIEW_BTN[v] == b) {
            if (b == B_EDIT)
                own_done();
            set_view(v);
            return;
        }
    switch (b) {
    case B_SEL:
        knob_set(P_ALONE, !proj.par[P_ALONE]);
        say(proj.par[P_ALONE] ? "ALONE" : "WITH YOU", 0);
        break;
    case B_PLAY:
        if (en_playing) {
            en_play(0);
            say("RESTING", 0);
        } else {
            en_seed(plat_ms());
            en_play(1);
            say("PLAYING", 0);
        }
        break;
    case B_REC:
        say(en_phase == EN_CALM ? "CLIMB" : "FALL", 0);
        en_climb();
        break;
    case B_OCTDN: case B_OCTUP: {
        char t[8];
        knob_set(P_LOCT, proj.par[P_LOCT] + (b == B_OCTUP ? 1 : -1));
        en_param_text(P_LOCT, proj.par[P_LOCT], t);
        say("OCTAVE", t);
        break;
    }
    case B_SAVE:
        if (project_save() == 0) {
            ui.dirty = 0;
            say("SAVED", 0);
        } else {
            say("NOT SAVED", "FLASH ERROR");
        }
        break;
    default: break;
    }
}

/* MIDI in (USB and the TRS jack): notes play the lead; clock and start / stop drive the grid */
static void midi_in(void)
{
    uint32_t pkt;
    while (plat_midi_in(&pkt, 0)) {
        uint32_t st = (pkt >> 8) & 0xFFu, n = (pkt >> 16) & 0x7Fu, v = pkt >> 24, kind = st & 0xF0u;
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu)
            en_clock(st == 0xF8u ? EN_CLK_TICK : st == 0xFAu ? EN_CLK_START : st == 0xFBu ? EN_CLK_CONTINUE : EN_CLK_STOP);
        else if (kind == 0x90u && v)
            en_key_on((int)n, (int)v);
        else if (kind == 0x80u || kind == 0x90u)
            en_key_off((int)n);
    }
}

#define RESET_HOLD 1500u

/* key 0 is F. A white key's place among the white keys, from 0; -1 for a black key */
static int white_of(uint32_t k)
{
    static const int8_t W[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};   /* by pitch class */
    uint32_t pc = (5u + k) % 12u, oct = (5u + k) / 12u;
    return W[pc] < 0 ? -1 : (int)oct * 7 + W[pc] - 3;
}

static void keys_input(uint32_t btn)
{
    uint32_t keys, ch, k;
    touch_poll();                                /* the sensed keys' presses and velocities */
    keys = touch_keys();
    ch = keys ^ ui.keys;
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        int w = white_of(k);
        if ((ch & keys) & bit) {
            ui.key_note[k] = 0;
            if (btn >> B_HOME & 1u) {            /* HOME held: the key's root */
                ui.btn_used |= 1u << B_HOME;
                set_root((int)((5u + k) % 12u));
            } else if (btn >> B_EDIT & 1u) {     /* EDIT held: a chord of a loop of your own */
                ui.btn_used |= 1u << B_EDIT;
                if (w >= 0 && ui.own_n < EN_NSLOT) {
                    char t[24];
                    int i, j = 0;
                    ui.own[ui.own_n++] = (uint8_t)(w % 7);
                    for (i = 0; i < ui.own_n; i++) {
                        char c[12];
                        int m;
                        chord_text(ui.own[i], c);
                        if (i)
                            t[j++] = ' ';
                        for (m = 0; c[m] && j < 22; m++)
                            t[j++] = c[m];
                    }
                    t[j] = 0;
                    say("LOOP", t);
                    set_view(V_CHORDS);
                }
            } else if (w >= 0) {
                int note = en_step_note(pool_now(), proj.par[P_ROOT], proj.par[P_LOCT], w), vel = touch_vel(k);
                ui.key_note[k] = (uint8_t)note;
                en_key_on(note, vel ? vel : 90);
            }
        } else if ((ch & ~keys) & bit) {
            if (ui.key_note[k])
                en_key_off(ui.key_note[k]);
            ui.key_note[k] = 0;
        }
    }
    ui.keys = keys;
    if (ch)
        ui.act_t = plat_ms();
}

static void input(void)
{
    uint32_t btn = plat_buttons(), ch, i;
    int32_t e;
    ch = btn ^ ui.btn;
    ui.btn = btn;
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            if (i == B_SAVE)
                ui.reset_done = 0;
            if (i == B_EDIT)
                ui.own_n = 0;
            if (i == B_PLAY)                   /* transport on the press */
                button((int)i);
        } else if (i == B_EDIT && (ui.btn_used & m)) {
            own_done();
        } else if (!(ui.btn_used & m) && i != B_PLAY) {
            button((int)i);
        }
    }
    if (btn || ch)
        ui.act_t = plat_ms();
    keys_input(btn);
    midi_in();
    if ((e = plat_enc(EN_SELECT)) != 0) {        /* SELECT: the pages */
        int v = (int)ui.view + (e > 0 ? 1 : -1);
        if (v >= 0 && v < NVIEWS)
            set_view(v);
    }
    if ((e = plat_enc(EN_ALGO)) != 0)
        set_mode(proj.par[P_MODE] + (e > 0 ? 1 : -1));
    if ((e = plat_enc(EN_PRESET)) != 0)
        set_piece(proj.piece + (e > 0 ? 1 : -1));
    if ((btn >> B_SAVE & 1u) && !ui.reset_done && plat_ms() - ui.down_t[B_SAVE] > RESET_HOLD) {
        char t[16];
        ui.reset_done = 1;                     /* held: the mood back to its recipe (not saved) */
        ui.btn_used |= 1u << B_SAVE;
        project_piece_reset();
        project_apply();
        en_regrow();
        caps(t, piece_name(proj.piece), sizeof t);
        say("RESET", t);
        mark_dirty();
    }
    for (i = 0; i < 4; i++)
        if ((e = plat_enc(EN_K1 + (int)i)) != 0) {
            turn(EN_K1 + (int)i, VIEW_KNOB[ui.view][i], e);
            ui.touched = (int8_t)i;
            ui.touch_until = plat_ms() + 1200u;
            ui.act_t = plat_ms();
        }
}

/* ------------------------------------------------------------- screen --- */
/* the header (48 px), then a row a knob (48 px each) */
#define HDR_H 48
#define ROW_H 48

static uint32_t hash(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t hash_s(uint32_t h, const char *s)
{
    while (*s)
        h = hash(h, (uint8_t)*s++);
    return h;
}

static void cv_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)   /* r up to 6 */
{
    static const uint8_t IN[7][6] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}, {3, 2, 1, 0, 0}, {4, 2, 1, 1, 0, 0}};
    int32_t j;
    if (r > 6)
        r = 6;
    if (r > h / 2)
        r = h / 2;
    cv_rect(x, y + r, w, h - 2 * r, c);
    for (j = 0; j < r; j++) {
        int32_t d = IN[r][j];
        cv_rect(x + d, y + j, w - 2 * d, 1, c);
        cv_rect(x + d, y + h - 1 - j, w - 2 * d, 1, c);
    }
}

/* the battery (plat_battery): 0 (low) .. 3 bars, 4 a USB host powers the FM-1, -1 not read yet. The simulator's
 * "battery N" (host.c) stands in for it */
#ifdef PLAT_HOST
static int8_t batt_host = -2;                  /* -2: plat_battery's */
static int batt(void) { return batt_host > -2 ? batt_host : plat_battery(); }
#else
#define batt() plat_battery()
#endif

/* The header. On the left the page's name, and under it the build: a bar that fills as the sound climbs (warm while
 * a climb is under way), with a tick where the BUILD knob sits; beside it a dot while unsaved and a red mark while
 * the battery is low. On the right the chord playing. Along the bottom the loop, a segment a chord, filling as the
 * chord plays. A message takes the header for a moment. */
static void draw_header(void)
{
    char c[12];
    int pcs[4], i, msg = plat_ms() < ui.msg_until, low = batt() >= 0 && batt() <= 1;
    uint8_t deg[EN_NSLOT];
    int ns = en_loop_slots(proj.par, deg);
    int32_t fill = (int32_t)(en_build * 96.0f + 0.5f), pos = (int32_t)(en_slot_pos * 32.0f);
    uint32_t h;
    for (i = 0; i < 4; i++)
        pcs[i] = en_chord_pcs[i];
    en_chord_name(pcs, en_chord_n, c);
    h = hash(hash(hash(2166136261u, ui.view | (uint32_t)en_playing << 4 | (uint32_t)ui.dirty << 5 | (uint32_t)msg << 6 |
                                        (uint32_t)low << 7 | (uint32_t)en_slot << 8 | (uint32_t)ns << 12 |
                                        (uint32_t)en_arcing << 16 | (uint32_t)proj.par[P_ALONE] << 17),
                   (uint32_t)fill | (uint32_t)pos << 8 | (uint32_t)proj.par[P_BUILD] << 16),
             0u);
    h = hash_s(h, c);
    if (msg)
        h = hash(hash_s(hash_s(h, ui.msg[0]), ui.msg[1]), ui.msg_until);
    if (h == ui.sig[0])
        return;
    ui.sig[0] = h;
    cv_begin(240, HDR_H, K_BG);
    if (msg) {
        if (ui.msg[1][0]) {
            cv_text(8, 0, &FONT_B, ui.msg[0], K_DIM);
            cv_text(8, 14, &FONT_W, ui.msg[1], K_TEXT);
        } else {
            cv_text(8, 8, &FONT_W, ui.msg[0], K_TEXT);
        }
    } else {
        int32_t x = 8 + 96 + 8;
        cv_text(8, 0, &FONT_M, VIEW_NAME[ui.view], en_playing ? K_ACC : K_DIM);
        cv_rect(8, 28, 96, 8, K_LINE);
        if (fill > 0)
            cv_rect(8, 28, fill, 8, en_arcing ? K_WARM : K_ACC);
        cv_rect(8 + proj.par[P_BUILD] * 96 / 100, 26, 2, 12, K_TEXT);
        if (proj.par[P_ALONE]) {
            cv_text(x, 23, &FONT_B, "ALONE", K_ACC);
            x += text_w(&FONT_B, "ALONE") + 6;
        }
        if (ui.dirty) {
            cv_round(x, 29, 6, 6, 3, K_DIM);
            x += 10;
        }
        if (low)
            cv_rect(x, 28, 10, 8, K_LOW);
        if (text_w(&FONT_V, c) <= 232 - x)
            cv_text(232 - text_w(&FONT_V, c), -1, &FONT_V, c, en_playing ? K_TEXT : K_DIM);
        else                                     /* a long name: smaller, over the build's bar and not across it */
            cv_text(232 - text_w(&FONT_W, c), -3, &FONT_W, c, en_playing ? K_TEXT : K_DIM);
    }
    {
        int32_t w = (240 - 16 - (ns - 1) * 4) / ns;
        for (i = 0; i < ns; i++) {
            int32_t x = 8 + i * (w + 4);
            cv_rect(x, 44, w, 3, K_LINE);
            if (en_playing && i == en_slot)
                cv_rect(x, 44, (int32_t)(en_slot_pos * (float)w) + 1, 3, K_ACC);
        }
    }
    cv_blit(0, 0);
}

/* A row: the knob's name on the left, its value on the right, in the largest face it fits. The loop has no name:
 * its chords take the row, the one playing in the accent. The knob being turned is drawn on a panel. */
static void draw_row(int r)
{
    int k = VIEW_KNOB[ui.view][r], hot = plat_ms() < ui.touch_until && ui.touched == r;
    const char *label = KNOB_LABEL[ui.view][r];
    const felucca_font_t *f = &FONT_V, *lf = &FONT_L;
    char v[24];
    int32_t lw, room;
    uint32_t h;
    knob_text(k, v);
    h = hash_s(hash(2166136261u, ui.view | (uint32_t)r << 4 | (uint32_t)hot << 8 |
                                     (k == P_LOOP ? (uint32_t)en_slot << 12 | (uint32_t)en_playing << 16 : 0u)),
               v);
    if (h == ui.sig[1 + r])
        return;
    ui.sig[1 + r] = h;
    cv_begin(240, ROW_H, K_BG);
    if (hot)
        cv_round(2, 1, 236, ROW_H - 2, 6, K_PANEL);
    else
        cv_rect(8, 0, 224, 1, K_LINE);
    lw = label[0] ? text_w(lf, label) + 12 : 0;
    room = 224 - lw;
    if (text_w(f, v) > room) {                   /* too wide: the name smaller, and then the value too */
        lf = &FONT_M;
        lw = label[0] ? text_w(lf, label) + 12 : 0;
        if (text_w(f, v) > 224 - lw)
            f = &FONT_W;
    }
    if (label[0])
        cv_text(8, lf == &FONT_L ? 9 : 13, lf, label, hot ? K_ACC : K_DIM);
    if (k == P_LOOP) {                           /* a chord at a time, so the one playing can be lit */
        uint8_t deg[EN_NSLOT];
        int ns = en_loop_slots(proj.par, deg), i;
        int32_t x = 8, y = f == &FONT_V ? 1 : 11;
        for (i = 0; i < ns; i++) {
            char c[12];
            chord_text(deg[i], c);
            x = cv_text(x, y, f, c, en_playing && i == en_slot ? K_ACC : K_TEXT) + text_w(f, " ");
        }
    } else {
        cv_text(232 - text_w(f, v), f == &FONT_V ? 1 : 11, f, v, K_TEXT);
    }
    cv_blit(0, HDR_H + r * ROW_H);
}

/* the lights: the page's button, PLAY while playing, SEL while alone, REC during a climb; on the white keys, the
 * scale dim, the notes of the chord playing half, and the keys held and the note the lead plays by itself bright
 * (Lights: On, the unlit buttons glow too; Keys, the keys only; Off, nothing) */
static void leds(void)
{
    uint32_t b = 1u << VIEW_BTN[ui.view], white = 0, chord = 0, bright = ui.keys, k;
    if (en_playing)
        b |= 1u << B_PLAY;
    if (proj.par[P_ALONE])
        b |= 1u << B_SEL;
    if (en_phase != EN_CALM)
        b |= 1u << B_REC;
    if (proj.leds)
        for (k = 0; k < NKEYS; k++) {
            int w = white_of(k), note, i;
            if (w < 0)
                continue;
            white |= 1u << k;
            note = en_step_note(pool_now(), proj.par[P_ROOT], proj.par[P_LOCT], w);
            for (i = 0; i < en_chord_n; i++)
                if (note % 12 == en_chord_pcs[i])
                    chord |= 1u << k;
            if (en_lead_auto && note == en_lead_note)
                bright |= 1u << k;
        }
    plat_lights(b, bright, proj.leds == 1 ? (1u << NB) - 1u : 0u, white, proj.leds ? 1 : 0);
    plat_lights_mid(0, chord);
}

/* AUTOSAVE: a few seconds after a change, while resting and quiet, nothing touched (a flash erase silences the audio
 * for a moment: never while it plays; SAVE saves then) */
#define AUTOSAVE_QUIET 4000u
static void autosave(void)
{
    uint32_t now = plat_ms();
    if (!ui.dirty || en_playing || ui.btn || ui.keys || en_lead_note || now - ui.act_t < AUTOSAVE_QUIET ||
        en_level > 0.01f)
        return;
    if (project_save() == 0)
        ui.dirty = 0;
}

void ui_init(void)
{
    memset(&ui, 0, sizeof ui);
    ui.touched = -1;
    touch_on(1);                                 /* velocity: the keys' readings on */
    lcd_fill(0, 0, 240, 240, K_BG);
    if (!en_playing)
        en_play(1);                              /* it plays from the start */
}

void ui_frame(void)
{
    int r;
    input();
    autosave();
    if (ui.frame % 3u == 0u) {                   /* 20 frames a second is plenty */
        draw_header();
        for (r = 0; r < 4; r++)
            draw_row(r);
    }
    leds();
    ann_tick(plat_ms());
    ui.frame++;
}

void ui_input_only(void) { input(); }
