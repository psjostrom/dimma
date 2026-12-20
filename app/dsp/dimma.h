/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 psjostrom */
/* The instrument: a bed to play guitar over. A loop of chords in one key repeats in time, and the sound climbs from
 * a bare drone to a wide peak and falls away. The climb changes the sound and hardly its level.
 *
 *   BASS     on the chord's root, under a guitar's low E: a sine (Sub), a sine with a filtered saw that opens in
 *            time (Pulse), or a sine with two detuned saws an octave up (Reese). PULSE makes it throb in time.
 *   PAD      four voices on the chord, each chord swelling in: saws through a dark low-pass (Saw), a pulse wave
 *            whose width moves (Hollow), or an ensemble of saws (Strings).
 *   GROWL    saws on the root and its fifth through a drive and a low-pass. It comes in as the build rises.
 *   TOP      over the pad: sines an octave over its notes that tremble in sixteenths at the peak (Shimmer), or the
 *            chord's notes one at a time, in time (Arp).
 *   LEAD     one gliding voice the player plays on the white keys, in the scale: Saw, Bowed or Whistle.
 *
 * A mood picks an instrument for each layer, and the player can swap any of them (the BAND page).
 *
 * BUILD is how far up the climb the sound is. ARC climbs and falls by itself, on the loop's boundaries. VARY is how
 * much a pass through the loop differs from the pass before it: at 0 the loop repeats exactly. With ALONE
 * off, the pad and the growl stay under about 500 Hz and the lead plays only what the player plays: the middle is
 * left for a guitar. With ALONE on, the filters open into the middle and the lead plays phrases of its own, and
 * answers the player's.
 *
 * Then an echo on the tempo (two lines, left and right in turn) and Dattorro's plate.
 *
 * Threads: en_render() runs in the audio interrupt. Everything else posts commands, which the render drains at
 * the start of a block; the state below marked (UI) is written by the render and only read elsewhere. Float only,
 * no libm: fastmath.h. */
#pragma once
#include <stdint.h>

#define EN_SR 44100.0f
#define EN_NPAD 4                      /* pad voices */
#define EN_NSLOT 4                     /* chords in a loop, at most */
#define EN_NLOOPS 12                   /* ready-made loops; Chords = EN_NLOOPS is the player's own */
#define EN_NWHITE 16                   /* white keys: the lead's notes */

/* modes: pools relative to the root (bit i: root + i semitones) */
enum { MODE_IONIAN, MODE_DORIAN, MODE_PHRYGIAN, MODE_LYDIAN, MODE_MIXOLYDIAN, MODE_AEOLIAN, MODE_PENT_MAJ,
       MODE_PENT_MIN, EN_NMODES };
extern const char *const EN_MODE_NAME[EN_NMODES];
extern const uint16_t EN_MODE_POOL[EN_NMODES];
extern const char *const EN_NOTE_NAME[12];

/* parameters, in the screen's pages: value ranges in en_param_info() */
enum {
    P_BUILD, P_ARC, P_TEMPO, P_VARY,                  /* PLAY */
    P_ROOT, P_MODE, P_LOOP, P_BARS,                   /* CHORDS: the player's */
    P_VBASS, P_VPAD, P_VTOP, P_VLEAD,                 /* BAND: the instrument of each layer */
    P_BASS, P_PAD, P_TOP, P_LEAD,                     /* MIX: the level of each layer */
    P_WARMTH, P_GROWL, P_PULSE,                       /* SOUND */
    P_GLIDE, P_LTONE, P_LOCT,                         /* LEAD (the octave is the player's) */
    P_ECHO, P_ETIME, P_REPEATS, P_REVERB,             /* SPACE */
    P_TUNE, P_ALONE, P_C1, P_C2, P_C3, P_C4,          /* the player's: tuning, alone, the own loop's chords */
    P_SIZE, P_SWELL, P_COLOUR, P_PRATE, P_TREM,       /* set by the mood only */
    P_NPARAMS
};
typedef struct {
    const char *name;
    int16_t lo, hi, def;
} en_param_t;
const en_param_t *en_param_info(int i);
void en_param_text(int i, int v, char *buf);   /* the value as the screen shows it (10 bytes) */
int en_param_global(int i);                    /* 1: the player's (key, loop, tuning), kept across moods */

/* commands (main loop -> render) */
void en_init(void);
void en_set(int param, int value);
void en_play(int on);                          /* plays / rests (the tails ring on) */
void en_climb(void);                           /* calm: a climb starts now; climbing or at the peak: it falls */
void en_seed(uint32_t s);                      /* stir some entropy into the generators */
void en_panic(void);                           /* everything quiet, now */
void en_regrow(void);                          /* a new mood: calm again, the lead's theme forgotten */
void en_key_on(int note, int vel);             /* the lead: MIDI note, velocity 1..127 */
void en_key_off(int note);
void en_keys_off(void);                        /* every key let go */
/* MIDI clock in: ticks drive the 1/16 grid (6 a step) while they keep coming */
enum { EN_CLK_TICK, EN_CLK_START, EN_CLK_CONTINUE, EN_CLK_STOP };
void en_clock(int msg);

/* the render (audio ISR): n stereo frames, 24-bit in int32; gain Q12 (the MASTER pot) */
void en_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);

/* MIDI out, from the render: the app sends it (USB); status, data 1, data 2. The pad's notes go out on channel 1,
 * the sub's on 2, the lead's on 3, and the clock. */
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2);

/* state for the screen (UI) */
enum { EN_CALM, EN_CLIMB, EN_PEAK, EN_FALL };
extern volatile uint8_t en_playing, en_ext;
extern volatile uint8_t en_chord_root;         /* the chord's root, MIDI pitch class 0..11 */
extern volatile uint8_t en_chord_n;            /* its tones: 3 */
extern volatile uint8_t en_chord_pcs[4];       /* its tones, pitch classes, the root first */
extern volatile uint8_t en_slot;               /* which chord of the loop plays */
extern volatile float en_slot_pos;             /* 0..1 through this chord */
extern volatile float en_build;                /* 0..1: how far up the climb the sound is */
extern volatile uint8_t en_phase;              /* EN_CALM .. EN_FALL */
extern volatile uint8_t en_arcing;             /* 1: a climb is under way, or ARC is on */
extern volatile uint8_t en_pad_note[EN_NPAD];  /* the pad's notes (MIDI) */
extern volatile uint8_t en_bass_note;          /* the sub's note (MIDI) */
extern volatile uint8_t en_lead_note;          /* the lead's note (MIDI), 0 while silent */
extern volatile uint8_t en_lead_auto;          /* 1: that note is the machine's */
extern volatile float en_level;                /* the layers' gate, 0 at rest .. 1 playing */
extern volatile uint32_t en_bars;              /* sixteenths played since start */

/* the pure parts, for the tests and the screen */
int en_scale(uint32_t pool, int *steps);       /* the pool's pitch classes (relative), ascending; count */
/* the chord on scale degree deg: its tones (MIDI pitch classes, absolute), 3 or 4 of them; count */
int en_chord_tones(uint32_t pool, int root, int deg, int *pcs);
/* voice leading: new pad notes for the tones, each voice moving as little as possible, all in lo..hi */
void en_voice_lead(const int *from, const int *pcs, int ntones, int *to, int lo, int hi);
const char *en_chord_name(const int *pcs, int n, char *buf);   /* "Em", "Dsus4", "C" ... */
/* the loop the parameters describe: its chords as scale degrees (0 the key's own chord); count 1..EN_NSLOT */
int en_loop_slots(const int16_t *par, uint8_t *deg);
/* the lead's note for scale step li (0 the root, in the octave around middle C; white key k plays step k) */
int en_step_note(uint32_t pool, int root, int oct, int li);

/* the moods: recipes for every parameter but the player's (en_param_global) */
#define EN_NPIECES 8

/* the instruments of each layer */
enum { VB_SUB, VB_PULSE, VB_REESE, EN_NVBASS };
enum { VP_SAW, VP_HOLLOW, VP_STRINGS, EN_NVPAD };
enum { VT_SHIMMER, VT_ARP, EN_NVTOP };
enum { VL_SAW, VL_BOWED, VL_WHISTLE, EN_NVLEAD };
const char *en_piece_name(int i);
void en_piece(int i, int16_t *par);            /* the recipe; the player's parameters are left as they are */
