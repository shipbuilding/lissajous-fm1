/* SPDX-License-Identifier: GPL-3.0-only */
/* what LISSAJOUS keeps of PRISM 2.0: the tables of the arpeggiator, the sequencer and the effects, the patterns */

/* ---- the arpeggiator and the sequencer */
enum { A_UP, A_DOWN, A_UPDN, A_RAND, A_ORDER, A_COUNT };
static const char *const ANAME[A_COUNT] = {"UP", "DOWN", "UPDN", "RAND", "ORDER"};
#define RATES 6
static const uint8_t RATE_TICKS[RATES] = {24, 12, 8, 6, 4, 3}; /* MIDI clock ticks a step: 24 a beat */
static const char *const RATE_S[RATES] = {"1/4", "1/8", "1/8T", "1/16", "16T", "1/32"};
#define STEPS 16
#define PATS 16
static const char *const NOTE_S[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const AL[4] = {"MODE", "RATE", "OCTAVE", "GATE"};
static const char *const SL[4] = {"TEMPO", "LENGTH", "GATE", "DIR"};
static int arp_mode(int v) { return v * A_COUNT >> 7; }
static int arp_rate(int v) { return v * RATES >> 7; }
static int arp_oct(int v) { return (v >> 5) + 1; }
static int seq_bpm(int v) { return 40 + v * 200 / 127; }
static int seq_len(int v) { return 1 + v * (STEPS - 1) / 127; }
static int len_val(int n) { return ((n - 1) * 127 + STEPS - 2) / (STEPS - 1); } /* the knob value for n steps */
/* DIR, the way a pattern plays: PING there and back (the ends once), WALK mostly one on, at times the same again or one
 * back. Saved by number: new ones go last; RAND is an amount now (SEQ's third page): FWD with all of it */
enum { W_FWD, W_REV, W_PING, W_RAND, W_WALK, W_COUNT };
static const char *const WNAME[W_COUNT] = {"FWD", "REV", "PING", "RAND", "WALK"};
static int gate_q8(int v) { return 13 + v * 243 / 127; } /* 5 % .. 100 % (100 %: legato) */

/* the effect: TYPE TIME FEEDBACK MIX, 0..127 each, in the patch */
enum { F_OFF, F_DELAY, F_REVERB, F_SHIMMER, F_CRUSH, F_PHASER, F_CHORUS, F_FLANGER, F_TAPE, F_PAN, F_COUNT }; /* new ones go last */
static const char *const FNAME[F_COUNT] = {"OFF", "DELAY", "REVERB", "SHIMMER", "CRUSH", "PHASER", "CHORUS", "FLANGER", "TAPE", "PAN"};
/* as the knob goes through them, and as they stand on the page */
static const uint8_t FORDER[F_COUNT] = {F_OFF, F_DELAY, F_TAPE, F_REVERB, F_SHIMMER, F_CRUSH, F_PHASER, F_CHORUS, F_FLANGER, F_PAN};
static int fx_light(int t) { return t >= F_CRUSH && t != F_TAPE; } /* it takes the sound's place, the others add to it */
static const char *const FLABEL[F_COUNT][4] = {{"TYPE", "TIME", "FEEDBK", "MIX"},
                                               {"TYPE", "TIME", "FEEDBK", "MIX"},
                                               {"TYPE", "PREDLY", "DECAY", "MIX"},
                                               {"TYPE", "OCTAVE", "DECAY", "MIX"},
                                               {"TYPE", "BITS", "RATE", "MIX"},
                                               {"TYPE", "RATE", "FEEDBK", "MIX"},
                                               {"TYPE", "RATE", "DEPTH", "MIX"},
                                               {"TYPE", "RATE", "FEEDBK", "MIX"},
                                               {"TYPE", "TIME", "FEEDBK", "MIX"},
                                               {"TYPE", "RATE", "SHAPE", "MIX"}};
#define PRATES 9 /* PAN's RATE: there and back in a note's length */
static const uint8_t PR_TICKS[PRATES] = {192, 96, 48, 36, 24, 18, 12, 8, 6};
static const char *const PR_S[PRATES] = {"2BAR", "1BAR", "1/2", "1/4.", "1/4", "1/8.", "1/8", "1/8T", "1/16"};
static int pan_rate(int v) { return v * PRATES >> 7; }
#define CBITS 9 /* CRUSH's BITS */
static const uint8_t CB_N[CBITS] = {12, 10, 8, 7, 6, 5, 4, 3, 2};
static int fx_bits(int v) { return CB_N[v * CBITS >> 7]; }
#define DTIMES 10 /* DELAY's TIME: a note's length at the tempo */
static const uint8_t DT_TICKS[DTIMES] = {3, 4, 6, 8, 9, 12, 16, 18, 24, 36};
static const char *const DT_S[DTIMES] = {"1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/4."};
/* TYPE in a patch: the first four (1.2, 1.3) a quarter of 0..127 each, the later ones 128 and up */
static int fx_type(int v) { return v < 128 ? v >> 5 : v - 124 < F_COUNT ? v - 124 : F_OFF; }
static int fx_type_val(int t) { return t < 4 ? t * 32 + 16 : t + 124; }
static int fx_dtime(int v) { return v * DTIMES >> 7; }
static const uint8_t ARP_INIT[4] = {0, 70, 16, 80};    /* UP, 1/16, 1 octave, 80 % */
static const uint8_t SEQ_INIT[4] = {51, 127, 80, 16};  /* 120 BPM, 16 steps, 80 %, INT */
/* the patterns of a new FM-1: the eight parts of a progressive rock suite, most in an odd meter (steps are 16ths) */
static const uint8_t PAT_INIT[PATS][STEPS] = {
    {60, 67, 63, 70, 62, 67, 65, 74, 72, 70, 67, 63, 65, 62},         /* 1 overture: a weaving Dorian line, 7/8 (4+4+6) */
    {48, 0, 48, 55, 49, 0, 48, 58, 54, 51},                           /* 2 the riff: low Phrygian, a tritone in its way, 5/8 */
    {60, 67, 72, 74, 66, 71, 78, 62, 69, 74, 76, 64, 71, 79, 67},     /* 3 flight: Lydian arpeggios, 15/16 (4+3+4+4) */
    {48, 0, 60, 46, 0, 58, 51, 0, 63, 53, 55, 58, 59},                /* 4 the machine: octave jumps, 13/16 (3+3+3+4) */
    {72, 0, 71, 67, 68, 0, 63, 62, 67, 65, 59},                       /* 5 fanfare: harmonic minor, 11/16 (4+4+3) */
    {48, 67, 72, 48, 68, 74, 48, 70, 75, 48, 72, 79},                 /* 6 the climb: voices rising over a pedal, 12/16 */
    {60, 63, 66, 69, 68, 65, 62, 59, 56},                             /* 7 the storm: diminished runs, 9/16 */
    {48, 60, 67, 56, 63, 72, 58, 65, 74, 51, 67, 75, 53, 69, 77, 79}, /* 8 finale: C Ab Bb Eb F, 4/4 as 3+3+3+3+4 */
    /* 9..16: for the ways a pattern plays, no two rounds the same */
    {72, 76, 79, 81, 84, 74, 79, 86},                                 /* 9 rain: C pentatonic, any drop, not every one falls */
    {60, 62, 63, 65, 67, 69, 70, 72, 74, 70, 67, 63},                 /* 10 the walk: Dorian, a step on, a step back, waiting */
    {48, 0, 0, 55, 0, 60, 0, 0, 58, 0, 63, 0, 0},                     /* 11 the wheel: 5 in 13; ROTATE turns it */
    {48, 48, 0, 48, 0, 51, 48, 0, 48, 0, 55, 53},                     /* 12 the drums: one low note, rolls in it */
    {60, 64, 66, 71, 74, 76, 78, 83, 86},                             /* 13 the mirror: up the Lydian stairs and down again */
    {55, 0, 58, 60, 0, 65, 63, 0, 60, 58, 0, 53, 48, 0, 51, 0},       /* 14 the tape: a blues line, from its end */
    {60, 0, 67, 74, 0, 81, 0, 78, 71, 0, 64, 0, 76, 0, 83, 69},       /* 15 the stars: few at a time, near and far */
    {57, 64, 60, 69, 67, 0, 62, 64, 72, 0, 69, 67, 60, 76, 74},       /* 16 the garden: all of it at once */
};
static const uint8_t PATLEN_INIT[PATS] = {14, 10, 15, 13, 11, 12, 9, 16, 8, 12, 13, 12, 9, 16, 16, 15};
static const uint8_t PATWAY_INIT[PATS][5] = { /* DIR CHANCE ROTATE RATCHET OCTAVE; RAND: DIR is FWD and RAND 100 */
    {W_FWD, 100, 0, 0, 0},   {W_FWD, 100, 0, 0, 0},  {W_FWD, 100, 0, 0, 0},  {W_FWD, 100, 0, 0, 0},
    {W_FWD, 100, 0, 0, 0},   {W_FWD, 100, 0, 0, 0},  {W_FWD, 100, 0, 0, 0},  {W_FWD, 100, 0, 0, 0},
    {W_RAND, 60, 0, 0, 25},  {W_WALK, 90, 0, 10, 0}, {W_FWD, 100, 3, 25, 0}, {W_FWD, 90, 0, 45, 0},
    {W_PING, 100, 0, 15, 0}, {W_REV, 95, 0, 0, 30},  {W_FWD, 40, 0, 0, 50},  {W_WALK, 75, 5, 30, 30},
};
