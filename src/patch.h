/* SPDX-License-Identifier: GPL-3.0-only */
/* a sound: what the knobs and the pins say */

/* the pin board: rows (what moves) by columns (what is moved) */
enum { R_A, R_B, R_FN1, R_FN2, R_SUM, R_FLUX, R_STEP, R_BELL, R_OR, R_VELO, R_WHEEL, R_AFTER, ROWS };
enum { C_AFM, C_AAM, C_ATI, C_BFM, C_BAM, C_BTI, C_GT, /* into the sound */
       C_R1, C_F1, C_R2, C_F2, C_RT, C_ST, C_SP,       /* into what moves it: RISE FALL of FUNC 1, 2; RATE STEPS SPREAD */
       C_AB, C_BA, C_SA, C_SB, C_RG, C_V1, C_V2,       /* its shape: A>B, B>A, SKEW of A, of B, RING, CURVE 1, 2 */
       C_LE, C_RO, C_RA, C_CH, C_RC, C_OC, C_SG,       /* SEQ: LENGTH ROTATE RAND CHANCE RATCHET OCTAVE GATE */
       C_X1, C_X2, C_X3, COLS };                       /* the effect's three knobs */
#define FACE 7 /* columns on a face of the board */
#define FACES 5
static const char *const FACE_S[FACES] = {"SOUND", "MOD", "SHAPE", "SEQ", "FX"};
static const char *const ROW_S[ROWS] = {"A", "B", "FN1", "FN2", "SUM", "FLUX", "STEP", "BELL", "MAX", "VELO", "WHEEL", "AFTER"};
static const char *const COL_S[COLS] = {"FM", "AM", "TI", "FM", "AM", "TI", "GT", "RI", "FA", "RI", "FA", "RT", "ST", "SP",
                                        "AB", "BA", "SA", "SB", "RG", "C1", "C2", "LE", "RO", "RA", "CH", "RC", "OC", "GA", "K2", "K3", "K4"};
static const char *const COL_L[COLS] = {"FM", "AM", "TIMBRE", "FM", "AM", "TIMBRE", "GATE", "RISE", "FALL", "RISE", "FALL", "RATE", "STEPS", "SPREAD",
                                        "A>B", "B>A", "SKEW", "SKEW", "RING", "CURVE", "CURVE", "LENGTH", "ROTATE", "RAND", "CHANCE", "RATCHET", "OCTAVE", "GATE", "K2", "K3", "K4"};
static const char *const COL_TO[COLS] = {"TO A", "TO A", "TO A", "TO B", "TO B", "TO B", "TO", "TO FN1", "TO FN1", "TO FN2", "TO FN2", "TO RND", "TO RND", "TO RND",
                                         "TO", "TO", "TO A", "TO B", "TO", "TO FN1", "TO FN2", "TO SEQ", "TO SEQ", "TO SEQ", "TO SEQ", "TO SEQ", "TO SEQ", "TO SEQ", "TO FX", "TO FX", "TO FX"};
static const char *const DEST_S[COLS] = {"A FREQ", "A AM", "A TIMBRE", "B FREQ", "B AM", "B TIMBRE", "GATE", "RISE 1", "FALL 1", "RISE 2", "FALL 2", "RATE", "STEPS", "SPREAD",
                                         "A>B", "B>A", "A SKEW", "B SKEW", "RING", "CURVE 1", "CURVE 2", "LENGTH", "ROTATE", "RAND", "CHANCE", "RATCHET", "OCTAVE", "SEQ GATE", "", "", ""};
#define PINS_MAX 32
/* what they are, in a line under the board */
static const char *const ROW_SAY[ROWS] = {"THE WAVE OF A ITSELF", "THE WAVE OF B ITSELF", "FUNC 1: UP, THEN DOWN", "FUNC 2: UP, THEN DOWN", "FN1 AND FN2 ADDED UP",
                                          "RANDOM THAT DRIFTS", "RANDOM: ONE OF SOME STEPS", "RANDOM: MOSTLY NEAR THE MIDDLE", "THE HIGHER OF FN1 AND FN2",
                                          "VELOCITY, OVER MIDI", "MOD WHEEL, OVER MIDI", "AFTERTOUCH, OVER MIDI"};
static const char *const COL_SAY[COLS] = {"THE PITCH OF A", "THE LEVEL OF A", "THE TIMBRE OF A", "THE PITCH OF B", "THE LEVEL OF B", "THE TIMBRE OF B", "HOW FAR THE GATE OPENS",
                                          "HOW LONG FN1 GOES UP", "HOW LONG FN1 GOES DOWN", "HOW LONG FN2 GOES UP", "HOW LONG FN2 GOES DOWN", "HOW FAST RANDOM GOES", "HOW MANY STEPS STEP HAS", "HOW WIDE BELL SPREADS",
                                          "HOW MUCH A BENDS B", "HOW MUCH B BENDS A", "HOW LOPSIDED WAVE A IS", "HOW LOPSIDED WAVE B IS", "HOW LONG THE GATE RINGS", "HOW FN1 BENDS ON ITS WAY", "HOW FN2 BENDS ON ITS WAY",
                                          "HOW MANY STEPS A ROUND HAS", "WHICH STEP COMES FIRST", "HOW OFTEN ANY STEP COMES", "HOW OFTEN A STEP SOUNDS", "HOW OFTEN A STEP ROLLS", "HOW OFTEN AN OCTAVE AWAY", "HOW LONG A NOTE LASTS",
                                          "THE KNOB 2 OF THE EFFECT", "THE KNOB 3 OF THE EFFECT", "THE KNOB 4 OF THE EFFECT"};

enum { M_ONCE, M_HOLD, M_CYCLE, M_COUNT };       /* a function's MODE */
enum { T_KEY, T_EOR, T_EOC, T_COUNT };           /* TRIG 2: what starts FUNC 2 */
enum { G_LPG, G_VCA, G_LPF, G_COUNT };           /* the gate's MODE */
enum { K_KEY, K_BEAT, K_16TH, K_EOC, K_RATE, K_COUNT }; /* RANDOM's CLOCK */
enum { WV_SIN, WV_TRI, WV_SAW, WV_SQU, WV_COUNT };
static const char *const MODE_S[M_COUNT] = {"ONCE", "HOLD", "CYCLE"};
static const char *const TRIG_S[T_COUNT] = {"KEY", "EOR", "EOC"};
static const char *const GMODE_S[G_COUNT] = {"LPG", "VCA", "LPF"};
static const char *const CLOCK_S[K_COUNT] = {"KEY", "BEAT", "16TH", "EOC", "FREE"};
static const char *const WAVE_S[WV_COUNT] = {"SIN", "TRI", "SAW", "SQU"};
enum { Y_FOLD, Y_FOLD2, Y_SAW, Y_SQU, Y_COUNT }; /* TO: what TIMBRE makes of the wave; FOLD2: folded, and folded again */
static const char *const WAY_S[Y_COUNT] = {"FOLD", "FLD2", "SAW", "SQU"};
#define WAVES(a, b, to_a, to_b) ((a) | (b) << 2 | (to_a) << 4 | (to_b) << 6)

typedef struct {
  int16_t freq[2];     /* A and B at C4: a MIDI note, Q8 (below 0: slower than 8 Hz) */
  uint8_t amt[2];      /* A>B, B>A: 0..100, over the pins of A into B and of B into A */
  uint8_t timb[2];     /* TIMBRE of A and of B: how far from its WAVE to where it goes, 0..100 */
  uint8_t symm[2];     /* 0..100 */
  uint8_t gmode, ring; /* GATE: MODE, RING */
  uint8_t waves;       /* two bits each: WAVE of A, of B, TO of A, of B: see wave_of(), way_of() */
  uint8_t open;        /* GATE: how far it stands open by itself */
  uint8_t fn[2][4];    /* FUNC 1, 2: RISE FALL (0..127, a time) CURVE (0..100, 50 straight) MODE */
  int8_t amount[2];    /* LOGIC: AMT 1, AMT 2, -100..100 */
  uint8_t trig2;
  uint8_t rnd[4];      /* RANDOM: RATE (0..127) STEPS (2..16) SPREAD (0..100) CLOCK */
  uint8_t poly, glide, drive, hold; /* GLO: 0..1, 0..127, 0..127, 0..1 */
  int8_t pin[ROWS][COLS]; /* each pin's DEPTH, -100..100; 0: none */
  uint8_t fx[4];       /* TYPE and its three knobs, as PRISM has them */
} patch_t;

#define N(note, cents) ((note)*256 + (cents)*256 / 100)
#define NOFX {16, 96, 64, 50}
#define PRESETS_N 16
static const struct {
  const char *name;
  patch_t p;
} FACTORY[PRESETS_N] = {
    {"THREE TWO", {.freq = {N(64, 2), N(57, 0)}, .amt = {30, 20}, .timb = {0, 18}, .gmode = G_LPG, .ring = 45,
      .fn = {{8, 82, 30, M_ONCE}, {20, 78, 25, M_ONCE}}, .amount = {100, 100}, .rnd = {60, 5, 50, K_KEY}, .drive = 20,
      .pin = {[R_A] = {[C_BFM] = 100}, [R_B] = {[C_ATI] = 100}, [R_FN1] = {[C_GT] = 100}, [R_FN2] = {[C_BTI] = 45}}, .fx = {80, 20, 60, 34}}},
    {"BONGO", {.freq = {N(67, 2), N(48, 0)}, .amt = {34, 0}, .timb = {0, 6}, .gmode = G_LPG, .ring = 38,
      .fn = {{0, 50, 15, M_ONCE}, {0, 44, 10, M_ONCE}}, .amount = {100, 100}, .rnd = {60, 5, 50, K_KEY}, .drive = 24,
      .pin = {[R_A] = {[C_BFM] = 100}, [R_FN1] = {[C_GT] = 100}, [R_FN2] = {[C_BFM] = 24, [C_BTI] = 30}, [R_BELL] = {[C_AFM] = 20}}, .fx = {80, 14, 40, 22}}},
    {"GLASS", {.freq = {N(98, 51), N(72, 0)}, .amt = {26, 0}, .timb = {0, 0}, .gmode = G_LPG, .ring = 82,
      .fn = {{0, 98, 20, M_ONCE}, {0, 80, 10, M_ONCE}}, .amount = {100, 100}, .rnd = {40, 5, 50, K_KEY}, .poly = 1,
      .pin = {[R_A] = {[C_BFM] = 100}, [R_FN1] = {[C_GT] = 100}, [R_FN2] = {[C_BTI] = 14}}, .fx = {112, 60, 84, 46}}},
    {"KRELL", {.freq = {N(50, 0), N(57, 2)}, .amt = {44, 28}, .timb = {10, 22}, .gmode = G_LPG, .ring = 70,
      .fn = {{44, 104, 25, M_CYCLE}, {60, 100, 40, M_CYCLE}}, .amount = {60, 60}, .rnd = {52, 7, 60, K_EOC}, .hold = 1, .glide = 20,
      .pin = {[R_A] = {[C_BFM] = 80}, [R_B] = {[C_AFM] = 60}, [R_FN1] = {[C_GT] = 100}, [R_FN2] = {[C_BTI] = 60},
              [R_STEP] = {[C_BFM] = 50, [C_AFM] = 50}, [R_FLUX] = {[C_ATI] = 40}}, .fx = {112, 50, 100, 60}}},
    {"FOLD BASS", {.freq = {N(36, 0), N(36, 0)}, .amt = {22, 0}, .timb = {0, 24}, .symm = {0, 18}, .gmode = G_LPG, .ring = 20,
      .fn = {{4, 74, 30, M_HOLD}, {0, 66, 15, M_ONCE}}, .amount = {100, 100}, .rnd = {40, 4, 50, K_KEY}, .drive = 10, .glide = 24,
      .pin = {[R_A] = {[C_BTI] = 100}, [R_FN1] = {[C_GT] = 100}, [R_FN2] = {[C_BTI] = 70}}, .fx = NOFX}},
    {"CROSS FM", {.freq = {N(67, 2), N(48, 0)}, .amt = {62, 48}, .timb = {0, 0}, .gmode = G_LPG, .ring = 30,
      .fn = {{30, 90, 50, M_HOLD}, {84, 92, 50, M_CYCLE}}, .amount = {100, 100}, .rnd = {50, 5, 50, K_KEY},
      .pin = {[R_A] = {[C_BFM] = 100}, [R_B] = {[C_AFM] = 100}, [R_FN1] = {[C_GT] = 100}, [R_FN2] = {[C_BTI] = 34}}, .fx = {129, 40, 60, 60}}},
    {"SLOW FIGURE", {.freq = {N(48, 6), N(48, 0)}, .amt = {30, 24}, .timb = {12, 14}, .gmode = G_LPG, .ring = 60, .waves = WAVES(WV_TRI, WV_SIN, Y_FOLD, Y_FOLD),
      .fn = {{94, 104, 50, M_HOLD}, {100, 104, 50, M_CYCLE}}, .amount = {60, 40}, .rnd = {24, 5, 40, K_BEAT}, .poly = 1,
      .pin = {[R_A] = {[C_BTI] = 100}, [R_B] = {[C_AFM] = 70}, [R_FN1] = {[C_GT] = 90}, [R_FN2] = {[C_BTI] = 30}, [R_FLUX] = {[C_ATI] = 30}}, .fx = {80, 40, 100, 60}}},
    {"RING CLOCK", {.freq = {N(78, 86), N(60, 0)}, .amt = {90, 0}, .timb = {0, 8}, .gmode = G_LPG, .ring = 66,
      .fn = {{0, 80, 10, M_ONCE}, {0, 60, 10, M_ONCE}}, .amount = {100, 100}, .rnd = {60, 6, 50, K_KEY},
      .pin = {[R_A] = {[C_BAM] = 100}, [R_FN1] = {[C_GT] = 100}, [R_STEP] = {[C_AFM] = 22}}, .fx = {48, 88, 74, 44}}},
    {"SQUARE MIND", {.freq = {N(60, 0), N(53, -2)}, .amt = {40, 30}, .timb = {0, 30}, .gmode = G_LPG, .ring = 25, .waves = WAVES(WV_SQU, WV_SIN, Y_FOLD, Y_SQU),
      .fn = {{6, 70, 30, M_HOLD}, {50, 70, 50, M_CYCLE}}, .amount = {80, -60}, .rnd = {70, 5, 50, K_16TH}, .drive = 0,
      .pin = {[R_A] = {[C_BTI] = 100}, [R_B] = {[C_AAM] = 100}, [R_FN1] = {[C_GT] = 100}, [R_SUM] = {[C_BTI] = 40}}, .fx = {48, 70, 60, 34}}},
    {"BIRDS", {.freq = {N(20, 0), N(84, 0)}, .amt = {70, 14}, .timb = {0, 0}, .gmode = G_LPG, .ring = 50, .waves = WAVES(WV_TRI, WV_SIN, Y_FOLD, Y_FOLD),
      .fn = {{30, 72, 40, M_CYCLE}, {54, 60, 50, M_CYCLE}}, .amount = {100, 100}, .rnd = {76, 9, 70, K_EOC}, .hold = 0,
      .pin = {[R_A] = {[C_BFM] = 100}, [R_B] = {[C_AFM] = 40}, [R_FN1] = {[C_GT] = 100}, [R_BELL] = {[C_BFM] = 40}, [R_STEP] = {[C_AFM] = 60}, [R_FN2] = {[C_BFM] = 26}}, .fx = {112, 70, 80, 52}}},
    {"WOOD", {.freq = {N(79, 86), N(60, 0)}, .amt = {24, 10}, .timb = {0, 4}, .gmode = G_LPG, .ring = 28,
      .fn = {{0, 46, 15, M_ONCE}, {0, 34, 10, M_ONCE}}, .amount = {100, 100}, .rnd = {60, 5, 40, K_KEY}, .poly = 1, .drive = 16,
      .pin = {[R_A] = {[C_BFM] = 100}, [R_B] = {[C_AFM] = 60}, [R_FN1] = {[C_GT] = 100}, [R_FN2] = {[C_BTI] = 26}, [R_VELO] = {[C_BTI] = 8}}, .fx = {80, 10, 44, 28}}},
    {"SAW BRASS", {.freq = {N(48, 0), N(48, 4)}, .amt = {30, 0}, .timb = {0, 10}, .gmode = G_LPG, .ring = 24, .waves = WAVES(WV_SAW, WV_SIN, Y_FOLD, Y_SAW),
      .fn = {{54, 78, 55, M_HOLD}, {62, 90, 50, M_HOLD}}, .amount = {100, 100}, .rnd = {44, 5, 30, K_KEY}, .poly = 1, .drive = 16,
      .pin = {[R_A] = {[C_BFM] = 60, [C_BTI] = 50}, [R_B] = {[C_BFM] = 50}, [R_FN1] = {[C_GT] = 95}, [R_FN2] = {[C_BTI] = 34}}, .fx = {130, 40, 60, 60}}},
    {"SUB HARMONY", {.freq = {N(41, 2), N(60, 0)}, .amt = {50, 20}, .timb = {20, 0}, .gmode = G_LPG, .ring = 50,
      .fn = {{20, 88, 35, M_ONCE}, {76, 84, 50, M_ONCE}}, .amount = {100, 100}, .trig2 = T_EOR, .rnd = {50, 5, 50, K_KEY},
      .pin = {[R_A] = {[C_BAM] = 80, [C_BTI] = 60}, [R_B] = {[C_ATI] = 100}, [R_FN1] = {[C_GT] = 80}, [R_FN2] = {[C_GT] = 60, [C_BTI] = 50}}, .fx = {128, 70, 78, 40}}},
    {"NOISE FIELD", {.freq = {N(69, 40), N(50, 0)}, .amt = {92, 88}, .timb = {30, 30}, .gmode = G_LPG, .ring = 40, .waves = WAVES(WV_SIN, WV_SIN, Y_FOLD, Y_FOLD2),
      .fn = {{10, 86, 30, M_ONCE}, {0, 96, 30, M_ONCE}}, .amount = {100, 100}, .rnd = {80, 5, 80, K_KEY},
      .pin = {[R_A] = {[C_BFM] = 100, [C_BTI] = 100}, [R_B] = {[C_AFM] = 100, [C_ATI] = 60}, [R_FN1] = {[C_GT] = 100}, [R_FN2] = {[C_BTI] = -40}, [R_FLUX] = {[C_AFM] = 30}}, .fx = {80, 40, 90, 50}}},
    {"DRONE", {.freq = {N(43, 2), N(36, 0)}, .amt = {28, 22}, .timb = {10, 16}, .symm = {0, 10}, .gmode = G_LPG, .ring = 80, .open = 46,
      .fn = {{104, 110, 50, M_CYCLE}, {112, 108, 50, M_CYCLE}}, .amount = {50, 50}, .rnd = {18, 5, 50, K_BEAT}, .hold = 0, .glide = 60,
      .pin = {[R_A] = {[C_BFM] = 60, [C_BTI] = 60}, [R_B] = {[C_ATI] = 100}, [R_FN1] = {[C_BTI] = 34}, [R_FN2] = {[C_ATI] = 40}, [R_FLUX] = {[C_GT] = 20}}, .fx = {112, 40, 110, 60}}},
    {"TWO SINES", {.freq = {N(60, 0), N(48, 0)}, .amt = {0, 0}, .timb = {0, 0}, .gmode = G_LPG, .ring = 40,
      .fn = {{6, 80, 35, M_HOLD}, {40, 70, 50, M_ONCE}}, .amount = {100, 100}, .rnd = {50, 5, 50, K_KEY},
      .pin = {[R_A] = {[C_BFM] = 100}, [R_B] = {[C_AFM] = 100}, [R_FN1] = {[C_GT] = 100}}, .fx = NOFX}},
};
#undef NOFX

#define STORE_MAGIC 0x4C495333u    /* "LIS3": see pack() */
#define STORE_MAGIC_V2 0x4C495332u /* "LIS2", 0.1-beta4 */
#define STORE_MAGIC_V1 0x4C495331u /* "LIS1", up to 0.1-beta3 */
static struct {
  uint32_t magic;
  int8_t octave;
  uint8_t slot;
  uint8_t outmode; /* 0 LINE, 1 MOD (+12 dB, limited): for a modular rig */
  uint8_t arp_on;
  patch_t patches[PRESETS_N];
  uint8_t arp[4], seq[4];
  uint8_t pat[PATS][STEPS]; /* steps: MIDI notes, 0 a rest; the top bits: DIR (3), 100 - CHANCE (7), ROTATE (4) */
  uint8_t patlen[PATS];
  uint8_t cur_pat;
  uint8_t rng[3];       /* TEMPO RANGE */
  uint8_t orn[PATS][2]; /* RATCHET, OCTAVE */
  uint8_t dis[PATS];    /* RAND: how often any step but the next one, 0..100 */
} store;

static int wave_of(const patch_t *p, int i) { return p->waves >> (i * 2) & 3; }
static int way_of(const patch_t *p, int i) { return p->waves >> (4 + i * 2) & 3; }

static patch_t patch;          /* the sound playing: loop() writes it, audio() reads it */
static uint8_t page, modified; /* the screen */

static inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int iabs(int v) { return v < 0 ? -v : v; }
