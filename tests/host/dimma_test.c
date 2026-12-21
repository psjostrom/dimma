/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 psjostrom */
/* The instrument on the host: the pure parts (the loops, the lead's notes, chord names), the moods, and the render
 * (the loop repeats on the bar, the echo falls on the tempo, the climb is louder and brighter, the middle left free
 * at calm, no steady tone over 2 kHz, the lead answers and plays more in a climb, the pulse bass keeps the tempo,
 * every band of instruments stays bounded). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "dimma.h"

static int fails;
#define CHECK(c, ...)                                                                                              \
    do {                                                                                                           \
        if (!(c)) {                                                                                                \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                            \
            printf(__VA_ARGS__);                                                                                   \
            printf("\n");                                                                                          \
            fails++;                                                                                               \
        }                                                                                                          \
    } while (0)

/* MIDI out, with the sample it was sent in */
#define EV_MAX 4096
static struct {
    long at;
    uint8_t st, d1, d2, autoplay;
} ev[EV_MAX];
static int ev_n;
static long now;
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st == 0xF8u || ev_n >= EV_MAX)
        return;
    ev[ev_n].at = now;
    ev[ev_n].st = (uint8_t)st;
    ev[ev_n].d1 = (uint8_t)d1;
    ev[ev_n].d2 = (uint8_t)d2;
    ev_n++;
}

#define BLK 64
static int32_t buf[2 * BLK];
static float peak;
static double sum2, mid2, side2;
static long frames, side_on;                     /* the first frame where left and right differ */
static int bad;
/* a two-pole filter, twice in a row for a band-pass at 1300 Hz (the middle's level) or a high-pass at 3 kHz */
typedef struct {
    float a, b;
} f2_t;
static float f2(f2_t *s, float hz, float k, float x, int high)
{
    const float g = tanf(3.14159265f * hz / 44100.0f), a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1;
    float v3 = x - s->b, v1 = a1 * s->a + a2 * v3, v2 = s->b + a2 * s->a + a2 * g * v3;
    s->a = 2.0f * v1 - s->a;
    s->b = 2.0f * v2 - s->b;
    return high ? x - k * v1 - v2 : v1;
}
static f2_t bp[2], hp[2];
static double high2;                             /* the energy over 3 kHz */
static void measure_reset(void)
{
    peak = 0.0f;
    sum2 = mid2 = side2 = high2 = 0.0;
    frames = 0;
    side_on = -1;
}
static void run(float secs)
{
    long blocks = (long)(secs * 44100.0f / (float)BLK), b;
    int j;
    for (b = 0; b < blocks; b++) {
        en_render(buf, BLK, 2048);
        for (j = 0; j < BLK; j++) {
            float l = (float)buf[2 * j] / 8388608.0f, r = (float)buf[2 * j + 1] / 8388608.0f, m = 0.5f * (l + r);
            float v1 = f2(&bp[1], 1300.0f, 0.7f, f2(&bp[0], 1300.0f, 0.7f, m, 0), 0);
            float h = f2(&hp[1], 3000.0f, 1.414f, f2(&hp[0], 3000.0f, 1.414f, m, 1), 1);
            if (l != l || r != r)
                bad = 1;
            if (fabsf(l) > peak)
                peak = fabsf(l);
            if (fabsf(r) > peak)
                peak = fabsf(r);
            sum2 += (double)(m * m);
            mid2 += (double)(v1 * v1);
            high2 += (double)(h * h);
            side2 += (double)((l - r) * (l - r));
            if (side_on < 0 && fabsf(l - r) > 0.0008f)
                side_on = now + j;
        }
        frames += BLK;
        now += BLK;
    }
}
static float db(double s2) { return 10.0f * (float)log10(s2 / (double)(frames ? frames : 1) + 1e-12); }

static void fresh(void)
{
    en_init();
    en_set(P_VARY, 0);                           /* the loop as it is written; test_vary turns it up */
    ev_n = 0;
    now = 0;
    bad = 0;
    memset(bp, 0, sizeof bp);
    memset(hp, 0, sizeof hp);
    measure_reset();
}
static int in_scale(int note, int root, int mode) { return EN_MODE_POOL[mode] >> ((note - root + 120) % 12) & 1u; }

static void test_pure(void)
{
    int16_t par[P_NPARAMS];
    uint8_t deg[EN_NSLOT];
    char name[16];
    int pcs[4], n, m, li, i;
    for (i = 0; i < P_NPARAMS; i++)
        par[i] = en_param_info(i)->def;
    par[P_LOOP] = 4;
    n = en_loop_slots(par, deg);
    CHECK(n == 4 && deg[0] == 0 && deg[1] == 5 && deg[2] == 2 && deg[3] == 6, "loop 4 is i VI III VII");
    par[P_LOOP] = EN_NLOOPS;                     /* the player's own: the chords set, the unset skipped */
    par[P_C1] = 1, par[P_C2] = 0, par[P_C3] = 4, par[P_C4] = 0;
    n = en_loop_slots(par, deg);
    CHECK(n == 2 && deg[0] == 0 && deg[1] == 3, "own loop: %d chords", n);
    par[P_C1] = par[P_C3] = 0;
    CHECK(en_loop_slots(par, deg) == 1 && deg[0] == 0, "an empty own loop is the key's chord");

    for (m = 0; m < EN_NMODES; m++)              /* the lead's steps: in the scale, rising, step 0 the root */
        for (i = 0; i < 12; i++) {
            int last = 0;
            for (li = 0; li < EN_NWHITE; li++) {
                int note = en_step_note(EN_MODE_POOL[m], i, 0, li);
                CHECK(in_scale(note, i, m), "mode %d root %d step %d: note %d not in the scale", m, i, li, note);
                CHECK(note > last, "mode %d root %d: step %d does not rise", m, i, li);
                last = note;
            }
            CHECK(en_step_note(EN_MODE_POOL[m], i, 0, 0) % 12 == i, "step 0 is the root");
            CHECK(en_step_note(EN_MODE_POOL[m], i, 1, 3) == en_step_note(EN_MODE_POOL[m], i, 0, 3) + 12, "octave");
        }

    n = en_chord_tones(EN_MODE_POOL[MODE_AEOLIAN], 4, 0, pcs);
    CHECK(!strcmp(en_chord_name(pcs, 3, name), "Em"), "E minor's chord is %s", name);
    n = en_chord_tones(EN_MODE_POOL[MODE_AEOLIAN], 4, 5, pcs);
    CHECK(!strcmp(en_chord_name(pcs, 3, name), "C"), "its sixth is %s", name);
    (void)n;
    {                                            /* the bells on E minor, then on C: chord notes, never one twice */
        static const int EM[4] = {52, 55, 59, 64}, C[4] = {52, 55, 60, 64};
        int last = 0, up = 1, seen = 0;
        for (i = 0; i < 64; i++) {
            const int *ch = i < 32 ? EM : C;
            const int note = en_bell_next(ch, last, &up, 1 + i % 3 / 2);
            CHECK(note != last && note >= 57 && note <= 72, "bell %d: %d after %d", i, note, last);
            CHECK((note - ch[0]) % 12 == 0 || (note - ch[1]) % 12 == 0 || (note - ch[2]) % 12 == 0,
                  "bell %d: %d is not in the chord", i, note);
            seen |= 1 << (note - 57);
            last = note;
        }
        CHECK(seen == (1 << 2 | 1 << 3 | 1 << 7 | 1 << 10 | 1 << 14 | 1 << 15), "the bells' notes: %x", (unsigned)seen);
    }
    {                                            /* borrowed notes, in E: only where they fit the chord */
        static const int EM[4] = {52, 55, 59, 64}, C[4] = {48, 52, 55, 60}, G[4] = {55, 59, 62, 67};
        static const int BM[4] = {59, 62, 66, 71}, D[4] = {57, 62, 66, 69};
        const uint32_t minor = EN_MODE_POOL[MODE_AEOLIAN], dorian = EN_MODE_POOL[MODE_DORIAN];
        CHECK(en_borrow(minor, 4, EM, 74, 1) == 73, "D over Em gives way to C#, the Dorian sixth");
        CHECK(en_borrow(minor, 4, C, 74, 1) == 74, "D over C stays: C# is a semitone from C");
        CHECK(en_borrow(minor, 4, EM, 66, 0) == 66, "F# over Em stays: F is a semitone from E");
        CHECK(en_borrow(minor, 4, G, 66, 0) == 65, "F# over G gives way to F, the Phrygian second");
        CHECK(en_borrow(dorian, 4, BM, 69, 0) == 69, "A in E Dorian stays: G# is the key's other third");
        CHECK(en_borrow(dorian, 4, D, 73, 0) == 72, "C# over D in E Dorian gives way to C, the minor sixth");
        CHECK(en_borrow(minor, 4, EM, 64, 1) == 64, "E over Em stays: no borrowed note is beside it");
    }
}

static void test_moods(void)
{
    int16_t par[P_NPARAMS];
    int m, i;
    for (m = 0; m < EN_NPIECES; m++) {
        for (i = 0; i < P_NPARAMS; i++)
            par[i] = -999;
        en_piece(m, par);
        for (i = 0; i < P_NPARAMS; i++) {
            const en_param_t *p = en_param_info(i);
            if (en_param_global(i))
                CHECK(par[i] == -999, "mood %d changes the player's parameter %d", m, i);
            else
                CHECK(par[i] >= p->lo && par[i] <= p->hi, "mood %d: %s = %d out of range", m, p->name, par[i]);
        }
    }
    for (m = 0; m < EN_NPIECES; m++) {           /* a mood is told from every other by its band and by its chords */
        int16_t other[P_NPARAMS];
        int o;
        en_piece(m, par);
        for (o = 0; o < m; o++) {
            en_piece(o, other);
            CHECK(memcmp(&par[P_VBASS], &other[P_VBASS], 4 * sizeof par[0]) != 0, "moods %d and %d have one band", o, m);
            CHECK(par[P_MODE] != other[P_MODE] || par[P_LOOP] != other[P_LOOP],
                  "moods %d and %d have one scale and one loop", o, m);
        }
    }
}

/* the sub's notes (channel 2), in order */
static int bass_notes(int *note, long *at, int max)
{
    int i, n = 0;
    for (i = 0; i < ev_n && n < max; i++)
        if (ev[i].st == 0x91u) {
            note[n] = ev[i].d1;
            at[n++] = ev[i].at;
        }
    return n;
}

static void test_loop(void)                     /* E minor, Em C G D, a bar a chord at 120: a chord every 2 s exactly */
{
    static const int WANT[4] = {4, 0, 7, 2};
    int note[32], n, i;
    long at[32];
    fresh();
    en_set(P_TEMPO, 120);
    en_set(P_BARS, 0);
    en_set(P_LOOP, 4);
    en_play(1);
    run(24.5f);
    n = bass_notes(note, at, 32);
    CHECK(n == 13, "%d chords in 24.5 s", n);
    for (i = 0; i < n; i++) {
        CHECK(note[i] % 12 == WANT[i % 4], "chord %d: the sub plays %d", i, note[i] % 12);
        CHECK(labs(at[i] - (long)i * 88200) <= BLK, "chord %d at sample %ld", i, at[i]);
    }
    CHECK(!bad && peak < 1.0f && db(sum2) > -40.0f, "sound: peak %.2f, %.1f dB", (double)peak, (double)db(sum2));

    en_set(P_LOOP, 0);                           /* one chord: the next bar is the key's chord, and it stays */
    run(8.0f);
    n = bass_notes(note, at, 32);
    CHECK(note[n - 1] % 12 == 4, "one chord: the sub ends on %d", note[n - 1] % 12);

    en_set(P_ROOT, 9);                           /* the key to A: the sub follows at once */
    run(0.1f);
    n = bass_notes(note, at, 32);
    CHECK(note[n - 1] % 12 == 9, "key A: the sub plays %d", note[n - 1] % 12);
}

/* A short lead note at rest, no reverb: the note is in the centre, the echo's first repeat on the left only, so
 * left and right first differ one echo time after the note. */
static long echo_after(int tempo, int etime)
{
    long t0;
    fresh();
    en_set(P_TEMPO, tempo);
    en_set(P_ETIME, etime);
    en_set(P_ECHO, 100);
    en_set(P_REVERB, 0);
    en_set(P_CHLEAD, 0);                         /* the echo alone makes left differ from right */
    en_set(P_LEAD, 100);
    en_set(P_GLIDE, 0);
    run(0.2f);
    measure_reset();
    t0 = now;
    en_key_on(76, 127);
    run(0.02f);
    en_key_off(76);
    run(3.0f);
    return side_on - t0;
}
static void test_echo(void)
{
    long d = echo_after(120, 2);                 /* a quarter at 120: 0.5 s */
    CHECK(labs(d - 22050) < 150, "echo 1/4 at 120: %ld samples", d);
    d = echo_after(60, 2);
    CHECK(labs(d - 44100) < 150, "echo 1/4 at 60: %ld samples", d);
    d = echo_after(90, 1);                       /* a dotted eighth at 90: 0.5 s */
    CHECK(labs(d - 22050) < 150, "echo 1/8. at 90: %ld samples", d);
}

/* The echo's lines run at 11 kHz, where a tone at 1175 Hz has a mirror at 9850 Hz. A whistled D6 held at rest with
 * the echo full: its repeats bring nothing over 7 kHz. */
static void test_echo_dark(void)
{
    f2_t h[4];
    double all = 0.0, high = 0.0;
    long b;
    int j, k;
    fresh();
    memset(h, 0, sizeof h);
    en_set(P_VLEAD, VL_WHISTLE);
    en_set(P_ECHO, 100);
    en_set(P_REPEATS, 100);
    en_set(P_REVERB, 0);
    en_set(P_LEAD, 100);
    run(0.2f);
    en_key_on(86, 127);
    for (b = 0; b < 3 * 44100 / BLK; b++) {
        en_render(buf, BLK, 2048);
        for (j = 0; j < BLK; j++) {
            const float m = (float)(buf[2 * j] + buf[2 * j + 1]) / 16777216.0f;
            float x = m;
            for (k = 0; k < 4; k++)
                x = f2(&h[k], 7000.0f, 1.414f, x, 1);
            all += (double)(m * m);
            high += (double)(x * x);
        }
    }
    en_keys_off();
    CHECK(all > 1e-3 && 10.0 * log10(high / all + 1e-20) < -70.0, "the echo of a whistled D6: %.0f dB of it is over 7 kHz",
          10.0 * log10(high / all + 1e-20));
}

/* Build 0, Arc off: calm until asked; a climb peaks and falls. The peak is brighter and hardly louder. */
static void test_climb(void)
{
    float calm, calm_mid, top = 0.0f, loud = -99.0f, bright = -99.0f;
    int i;
    fresh();
    en_set(P_TEMPO, 140);
    en_set(P_BUILD, 0);
    en_set(P_ARC, 0);
    en_play(1);
    run(40.0f);
    CHECK(en_build < 0.02f && en_phase == EN_CALM, "calm: build %.2f", (double)en_build);
    measure_reset();
    run(10.0f);
    calm = db(sum2);
    calm_mid = db(mid2);
    en_climb();
    run(0.1f);
    for (i = 0; i < 30 && en_phase != EN_CALM; i++) {   /* 10 s at a time, to the calm again */
        measure_reset();
        run(10.0f);
        if (en_build > top)
            top = en_build;
        if (db(sum2) > loud)
            loud = db(sum2);
        if (db(mid2) > bright)
            bright = db(mid2);
    }
    CHECK(top > 0.95f, "the climb reaches %.2f", (double)top);
    CHECK(fabsf(loud - calm) < 3.0f, "the loudest 10 s of the climb are %.1f dB over the calm", (double)(loud - calm));
    CHECK(bright - calm_mid > 12.0f, "the peak's middle is %.1f dB over the calm's", (double)(bright - calm_mid));
    CHECK(en_phase == EN_CALM, "it comes back to calm");
    run(8.0f);
    CHECK(en_build < 0.05f, "calm again: build %.2f", (double)en_build);
    CHECK(!bad && peak < 1.0f, "bounded");

    en_set(P_ARC, 1);                            /* Arc on: it climbs by itself */
    top = 0.0f;
    for (i = 0; i < 20; i++) {
        run(10.0f);
        if (en_build > top)
            top = en_build;
    }
    CHECK(top > 0.95f, "Arc: it reaches %.2f by itself", (double)top);
}

/* The pad's and the sub's notes of pass k of an 8 s loop, each with its sixteenth: a number, and the sub's note as
 * the pass begins. An event carries the time of its block, which begins up to BLK samples before the event. */
static uint32_t pass_notes(int k, int *sub)
{
    const long t0 = (long)k * 8 * 44100 - BLK, t1 = t0 + 8 * 44100;
    uint32_t h = 2166136261u;
    int i;
    for (i = 0; i < ev_n && ev[i].at < t1; i++) {
        if (ev[i].st != 0x90u && ev[i].st != 0x91u)
            continue;
        if (ev[i].st == 0x91u && ev[i].at <= t0 + 2 * BLK)
            *sub = ev[i].d1;
        if (ev[i].at >= t0)
            h = (h ^ (uint32_t)(ev[i].st << 8 | ev[i].d1) ^ (uint32_t)((ev[i].at - t0) * 2 / 11025) << 16) * 16777619u;
    }
    return h;
}
/* E minor, Em C G D, a bar a chord at 120: a pass is 8 s. Vary 0: every pass has the same notes at the same times
 * and begins on the key's root. Vary 100: the passes differ, every note is in the scale, and some passes begin on
 * another chord (the loop moved), never two in a row. */
static void test_vary(void)
{
    uint32_t h[24];
    int vary, i, j, sub = 0, same = 0, out = 0, away = 0, twice = 0, was;
    for (vary = 0; vary <= 100; vary += 100) {
        fresh();
        en_set(P_VARY, vary);
        en_set(P_TEMPO, 120);
        en_set(P_BARS, 0);
        en_set(P_LOOP, 4);
        en_set(P_BUILD, 60);
        en_play(1);
        run(24.0f * 8.0f + 0.5f);
        CHECK(ev_n < EV_MAX && !bad && peak < 1.0f, "Vary %d: %d events, peak %.2f", vary, ev_n, (double)peak);
        for (i = 1, was = 0; i < 24; i++) {
            h[i] = pass_notes(i, &sub);
            if (!vary)
                CHECK(h[i] == h[1] && sub % 12 == 4, "Vary 0: pass %d differs from pass 1, or begins on %d", i, sub % 12);
            away += sub % 12 != 4;
            twice += was && sub % 12 != 4;
            was = sub % 12 != 4;
        }
    }
    for (i = 1; i < 24; i++)
        for (j = i + 1; j < 24; j++)
            same += h[i] == h[j];
    for (i = 0; i < ev_n; i++)
        if (ev[i].st == 0x90u || ev[i].st == 0x91u)
            out += !in_scale(ev[i].d1, 4, MODE_AEOLIAN);
    CHECK(same < 5, "Vary 100: %d pairs of passes are the same", same);
    CHECK(!out, "Vary 100: %d notes outside the scale", out);
    CHECK(away > 0 && !twice, "Vary 100: %d of 23 passes begin on another chord, %d of them after such a pass", away, twice);
}

static float middle(int alone)                  /* the level around 1300 Hz against the whole, at calm */
{
    fresh();
    en_set(P_BUILD, 30);
    en_set(P_TOP, 0);
    en_set(P_LEAD, 0);
    en_set(P_ALONE, alone);
    en_play(1);
    run(12.0f);
    measure_reset();
    run(16.0f);
    return db(mid2) - db(sum2);
}
static void test_middle(void)
{
    float g = middle(0), a = middle(1);
    CHECK(a - g > 4.0f, "the middle: %.1f dB with you, %.1f alone", (double)g, (double)a);
}

static void test_no_high_tone(void)             /* each top instrument at its fullest: nothing steady over 3 kHz */
{
    int vt;
    for (vt = 0; vt < EN_NVTOP; vt++) {
        fresh();
        en_set(P_VTOP, vt);
        en_set(P_BUILD, 60);
        en_set(P_TOP, 100);
        en_set(P_LEAD, 0);
        en_play(1);
        run(10.0f);
        measure_reset();
        run(20.0f);
        CHECK(db(high2) - db(sum2) < -40.0f, "top %d, over 3 kHz: %.1f dB against the whole", vt,
              (double)(db(high2) - db(sum2)));
    }
}

static int lead_notes(long from, int *note, int max)
{
    int i, n = 0;
    for (i = 0; i < ev_n && n < max; i++)
        if (ev[i].st == 0x92u && ev[i].at >= from)
            note[n++] = ev[i].d1;
    return n;
}
static void play_phrase(void)                   /* four notes, an eighth each at 120 */
{
    static const int LI[4] = {7, 9, 11, 10};
    int i;
    for (i = 0; i < 4; i++) {
        int note = en_step_note(EN_MODE_POOL[MODE_AEOLIAN], 4, 0, LI[i]);
        en_key_on(note, 100);
        run(0.2f);
        en_key_off(note);
        run(0.05f);
    }
}
static void test_lead(void)
{
    int note[64], n, i, last;
    long t;
    fresh();                                     /* with you: the lead plays only what is played */
    en_set(P_TEMPO, 120);
    en_set(P_LOOP, 0);
    en_play(1);
    run(60.0f);
    CHECK(lead_notes(0, note, 64) == 0, "with you the lead plays by itself");
    play_phrase();
    CHECK(en_lead_note == 0, "a key let go still sounds");
    t = now;
    run(20.0f);
    CHECK(lead_notes(t, note, 64) == 0, "with you the lead answers");

    fresh();                                     /* alone: it answers a phrase, in the scale, ending on root or fifth */
    en_set(P_TEMPO, 120);
    en_set(P_LOOP, 0);
    en_set(P_ALONE, 1);
    en_play(1);
    run(1.0f);
    play_phrase();
    t = now;
    run(6.0f);
    n = lead_notes(t, note, 64);
    CHECK(n >= 4, "alone: %d notes in answer", n);
    for (i = 0; i < n; i++)
        CHECK(in_scale(note[i], 4, MODE_AEOLIAN), "the answer's note %d is not in the scale", note[i]);
    last = n >= 4 ? note[3] % 12 : -1;
    CHECK(last == 4 || last == 11, "the answer ends on %d", last);

    fresh();                                     /* alone, nothing played: phrases of its own */
    en_set(P_ALONE, 1);
    en_play(1);
    run(90.0f);
    n = lead_notes(0, note, 64);
    CHECK(n >= 6, "alone: %d notes of its own in 90 s", n);
    for (i = 0; i < n; i++)
        CHECK(in_scale(note[i], 4, MODE_AEOLIAN), "its note %d is not in the scale", note[i]);
    en_set(P_ALONE, 0);
    run(0.1f);
    CHECK(en_lead_note == 0, "Alone off: its note goes on");
}

static void test_pulse_keeps_time(void)         /* the pulse bass in eighths at 120: the level repeats every 0.25 s */
{
    enum { HOP = 441, N = 800 };                 /* 10 ms a point, 8 s */
    static float env[N];
    double same = 0.0, off = 0.0, mean = 0.0;
    int k, j;
    fresh();
    en_set(P_TEMPO, 120);
    en_set(P_VBASS, VB_PULSE);
    en_set(P_PULSE, 100);
    en_set(P_PRATE, 1);
    en_set(P_TOP, 0);
    en_set(P_LEAD, 0);
    en_set(P_ECHO, 0);
    en_set(P_REVERB, 0);
    en_play(1);
    run(4.0f);
    for (k = 0; k < N; k++) {
        double e = 0.0;
        int left = HOP;
        while (left) {
            int n = left > BLK ? BLK : left;
            en_render(buf, (uint32_t)n, 2048);
            for (j = 0; j < n; j++) {
                float m = (float)(buf[2 * j] + buf[2 * j + 1]) / 16777216.0f;
                e += (double)(m * m);
            }
            left -= n;
            now += n;
        }
        env[k] = (float)sqrt(e / HOP);
        mean += (double)env[k] / N;
    }
    for (k = 0; k + 25 < N; k++) {               /* 25 points: an eighth; 12: half of one */
        same += ((double)env[k] - mean) * ((double)env[k + 25] - mean);
        off += ((double)env[k] - mean) * ((double)env[k + 12] - mean);
    }
    CHECK(same > 0.0 && same > 3.0 * off, "the pulse at an eighth: %.3g against %.3g between", same, off);
}

/* alone: more notes of its own at the peak than at calm. One run's count depends on its seed, so four are added. */
static void test_lead_climbs(void)
{
    int note[256], n[2] = {0, 0}, seed, at_peak;
    for (seed = 1; seed <= 4; seed++)
        for (at_peak = 0; at_peak < 2; at_peak++) {
            fresh();
            en_seed((uint32_t)seed);
            en_set(P_ALONE, 1);
            en_set(P_BUILD, at_peak ? 100 : 0);
            en_play(1);
            run(240.0f);
            n[at_peak] += lead_notes(0, note, 256);
        }
    CHECK(n[1] > n[0] + n[0] / 4, "the lead alone: %d notes at calm, %d at the peak", n[0], n[1]);
}

/* the pad's chorus widens the pad and keeps its level; the lead's chorus leaves the pad as it is; the bass passes none */
static void test_chorus(void)
{
    float lvl[2], side[2];
    int c;
    for (c = 0; c < 2; c++) {
        fresh();
        en_set(P_CHPAD, c ? 100 : 0);
        en_set(P_TOP, 0);
        en_set(P_REVERB, 0);
        en_set(P_ECHO, 0);
        en_set(P_BASS, 0);
        en_set(P_GROWL, 0);
        en_play(1);
        run(4.0f);
        measure_reset();
        run(16.0f);
        lvl[c] = db(sum2);
        side[c] = db(side2);
    }
    CHECK(fabsf(lvl[1] - lvl[0]) < 1.5f, "the pad without and with the chorus: %.1f and %.1f dB", (double)lvl[0],
          (double)lvl[1]);
    CHECK(side[1] > side[0] + 1.0f, "left against right without and with the chorus: %.1f and %.1f dB", (double)side[0],
          (double)side[1]);
    for (c = 0; c < 2; c++) {                    /* a held lead note alone: only the lead's chorus widens it */
        fresh();
        en_set(P_CHPAD, c ? 0 : 100);
        en_set(P_CHTOP, c ? 0 : 100);
        en_set(P_CHLEAD, c ? 100 : 0);
        en_set(P_REVERB, 0);
        en_set(P_ECHO, 0);
        en_key_on(64, 100);
        run(1.0f);
        measure_reset();
        run(3.0f);
        lvl[c] = db(sum2);
        side[c] = db(side2);
        en_keys_off();
    }
    CHECK(lvl[0] > -40.0f && side[0] < -80.0f, "the lead with the pad's and the top's chorus: %.1f dB, left against right %.1f dB",
          (double)lvl[0], (double)side[0]);
    CHECK(side[1] > -60.0f, "the lead with its own chorus: left against right %.1f dB", (double)side[1]);
    for (c = 0; c < 2; c++) {                    /* the pulse bass alone: only its own chorus widens it */
        fresh();
        en_set(P_VBASS, VB_PULSE);
        en_set(P_CHPAD, c ? 0 : 100);
        en_set(P_CHTOP, c ? 0 : 100);
        en_set(P_CHLEAD, c ? 0 : 100);
        en_set(P_CHBASS, c ? 100 : 0);
        en_set(P_REVERB, 0);
        en_set(P_ECHO, 0);
        en_set(P_PAD, 0);
        en_set(P_TOP, 0);
        en_set(P_LEAD, 0);
        en_set(P_GROWL, 0);
        en_play(1);
        run(8.0f);
        lvl[c] = db(sum2);
        side[c] = db(side2);
    }
    CHECK(lvl[0] > -40.0f && side[0] < -80.0f, "the bass with the other layers' chorus: %.1f dB, left against right %.1f dB",
          (double)lvl[0], (double)side[0]);
    CHECK(side[1] > -60.0f && fabsf(lvl[1] - lvl[0]) < 1.5f, "the bass with its own chorus: %.1f dB, left against right %.1f dB",
          (double)lvl[1], (double)side[1]);
}

static void test_output_clean(void)            /* every layer at 100 and MASTER at its top: the mix stays under the clip's bend */
{
    long b, over = 0, all = 0;
    int j;
    fresh();
    en_set(P_BUILD, 100);
    en_set(P_BASS, 100);
    en_set(P_PAD, 100);
    en_set(P_TOP, 100);
    en_set(P_LEAD, 100);
    en_play(1);
    for (b = 0; b < 20L * 44100 / BLK; b++) {
        en_render(buf, BLK, 4096);
        for (j = 0; j < 2 * BLK; j++) {
            if (abs(buf[j]) > (int32_t)(0.7f * 8300000.0f))
                over++;
            all++;
        }
    }
    CHECK(over * 20 < all, "every layer at 100, MASTER at its top: %.3f %% of the samples over the clip's bend",
          100.0 * (double)over / (double)all);
}

static void test_layers(void)                   /* the top's tone, and the growl that follows the bass's level */
{
    float hi[2];
    int c, vt;
    for (vt = 0; vt < EN_NVTOP; vt++) {
        for (c = 0; c < 2; c++) {
            fresh();
            en_set(P_VTOP, vt);
            en_set(P_TTONE, c ? 100 : 0);
            en_set(P_TOP, 80);
            en_set(P_BASS, 0);
            en_set(P_PAD, 0);
            en_set(P_LEAD, 0);
            en_play(1);
            run(4.0f);
            measure_reset();
            run(12.0f);
            hi[c] = db(high2) - db(sum2);
        }
        CHECK(hi[1] > hi[0] + 2.0f, "top %d with its tone at 0 and 100, over 3 kHz: %.1f and %.1f dB against the whole", vt,
              (double)hi[0], (double)hi[1]);
    }
    fresh();
    en_set(P_GROWL, 100);
    en_set(P_BUILD, 100);
    en_set(P_BASS, 0);
    en_set(P_PAD, 0);
    en_set(P_TOP, 0);
    en_set(P_LEAD, 0);
    en_play(1);
    run(12.0f);
    CHECK(db(sum2) < -80.0f, "the growl with the bass at 0: %.1f dB", (double)db(sum2));
}

static void test_bands(void)                    /* every band of instruments at the peak: bounded, silent after resting */
{
    int vb, vp, vt, vl;
    for (vb = 0; vb < EN_NVBASS; vb++)
        for (vp = 0; vp < EN_NVPAD; vp++)
            for (vt = 0; vt < EN_NVTOP; vt++)
                for (vl = 0; vl < EN_NVLEAD; vl++) {
                    fresh();
                    en_set(P_VBASS, vb);
                    en_set(P_VPAD, vp);
                    en_set(P_VTOP, vt);
                    en_set(P_VLEAD, vl);
                    en_set(P_BUILD, 100);
                    en_set(P_PULSE, 100);
                    en_set(P_TOP, 100);
                    en_set(P_GROWL, 100);
                    en_set(P_TREM, 100);
                    en_play(1);
                    en_key_on(76, 127);
                    run(6.0f);
                    CHECK(!bad && peak < 1.0f && db(sum2) > -30.0f, "band %d %d %d %d: peak %.3f, %.1f dB", vb, vp, vt, vl,
                          (double)peak, (double)db(sum2));
                    en_set(P_VBASS, (vb + 1) % EN_NVBASS);      /* swapped while it plays */
                    en_set(P_VPAD, (vp + 1) % EN_NVPAD);
                    run(1.0f);
                    en_play(0);
                    en_keys_off();
                    run(60.0f);
                    measure_reset();
                    run(1.0f);
                    CHECK(!bad && db(sum2) < -60.0f, "band %d %d %d %d: %.1f dB a minute after resting", vb, vp, vt, vl,
                          (double)db(sum2));
                }
}

static void test_bounded(void)                  /* every mood at its peak, alone, keys held: finite and under full scale */
{
    int16_t par[P_NPARAMS];
    int m, i;
    for (m = 0; m < EN_NPIECES; m++) {
        fresh();
        for (i = 0; i < P_NPARAMS; i++)
            par[i] = en_param_info(i)->def;
        en_piece(m, par);
        par[P_BUILD] = 100;
        par[P_ALONE] = 1;
        par[P_ECHO] = par[P_REPEATS] = par[P_REVERB] = 100;
        for (i = 0; i < P_NPARAMS; i++)
            en_set(i, par[i]);
        en_play(1);
        en_key_on(127, 127);
        run(20.0f);
        CHECK(!bad && peak < 1.0f, "mood %d: peak %.3f", m, (double)peak);
        en_play(0);
        en_keys_off();
        run(60.0f);
        measure_reset();
        run(1.0f);
        CHECK(db(sum2) < -60.0f, "mood %d: %.1f dB a minute after resting", m, (double)db(sum2));
    }
}

int main(void)
{
    test_pure();
    test_moods();
    test_loop();
    test_echo();
    test_echo_dark();
    test_climb();
    test_vary();
    test_middle();
    test_no_high_tone();
    test_lead();
    test_lead_climbs();
    test_pulse_keeps_time();
    test_chorus();
    test_output_clean();
    test_layers();
    test_bands();
    test_bounded();
    printf(fails ? "dimma: %d FAILED\n" : "dimma: ok\n", fails);
    return fails != 0;
}
