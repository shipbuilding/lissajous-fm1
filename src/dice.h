/* SPDX-License-Identifier: GPL-3.0-only */
/* RANDOMIZE and ROLL: the sound as it was, and throw number n of it. A throw is worked out from its number, so one can go
 * back to every one of them, and at throw 0 to where it all began. Every WHAT and every face counts its own throws.
 * Pitch and level stay: not the two FREQs, not the gate, its RING and what opens it, not the effect; no pin of a throw
 * moves a pitch or a level but A and B on each other. A hand on another knob: from there */
enum { D_ALL, D_CROSS, D_WAVE, D_FUNC, D_RND, D_DEPTH, D_COUNT };
static const char *const DICE_S[D_COUNT] = {"ALL", "CROSS", "WAVE", "FUNC", "RND", "DEPTH"};
static patch_t dice_from, dice_out, dice_mid; /* mid: before the throw of the WHAT one sees */
static uint32_t dice_seed;
static int ear_lag; /* 0: it has not been listened to */
static uint8_t dice_what, dice_much[D_COUNT] = {40, 40, 40, 40, 40, 40}, dice_n[D_COUNT]; /* RANDOMIZE: WHAT, AMOUNT, ROLL */
static uint8_t dice_face, dice_pins[FACES + 1] = {6, 4, 3, 3, 3, 2}, dice_pn[FACES + 1], dice_clear[FACES + 1]; /* PINS: FACE (0 all), how many, ROLL, CLEAR (1: all but the gate's) */

static int same_patch(const patch_t *a, const patch_t *b) {
  const uint8_t *p = (const uint8_t *)a, *q = (const uint8_t *)b;
  for (unsigned i = 0; i < sizeof *a; i++) {
    if (p[i] != q[i]) {
      return 0;
    }
  }
  return 1;
}
static void dice_rest(void) { /* what is there now is where it starts */
  dice_from = dice_out = dice_mid = patch;
  for (int i = 0; i < D_COUNT; i++) {
    dice_n[i] = 0;
  }
  for (int i = 0; i <= FACES; i++) {
    dice_pn[i] = dice_clear[i] = 0;
  }
  dice_seed = random32(), ear_lag = 0;
}
static void dice_sync(void) { /* somebody else turned something */
  if (!same_patch(&patch, &dice_out)) {
    dice_rest();
  }
}

static uint32_t dice_x;
static int die(int lo, int hi) { /* its own numbers: always the same ones for a throw */
  dice_x ^= dice_x << 13, dice_x ^= dice_x >> 17, dice_x ^= dice_x << 5;
  return lo + (int)((dice_x >> 8) % (uint32_t)(hi - lo + 1));
}
static void die_begin(uint32_t n) {
  dice_x = (dice_seed ^ n * 0x9E3779B9u) | 1u;
  for (int i = 0; i < 6; i++) {
    die(0, 1);
  }
}
static int die_much; /* the AMOUNT of this throw */
static void die_num(uint8_t *p, int in, int lo, int hi) { /* AMOUNT of the way to anywhere */
  int to = die(lo, hi), d = (to - *p) * die_much;
  *p = in ? (uint8_t)(*p + (d + (d < 0 ? -50 : 50)) / 100) : *p;
}
static int die_pick(int in, int lo, int hi, int was) { /* AMOUNT often another one */
  int go = die(1, 100) <= die_much, to = die(lo, hi);
  return in && go ? to : was;
}
static int opens(const patch_t *p, int r) { /* it is on the gate: the shape of the note */
  return p->pin[r][C_GT] != 0;
}
static int shapes(const patch_t *p, int fn) { /* function 0, 1; 2: RANDOM */
  return fn > 1 ? opens(p, R_FLUX) || opens(p, R_STEP) || opens(p, R_BELL) : opens(p, R_FN1 + fn) || opens(p, R_SUM) || opens(p, R_OR);
}
static int multiple(const patch_t *p) { /* A is 1, 2, 3 .. 8 times B, near enough: whatever they do to each other, it repeats with B */
  static const uint16_t AT[8] = {0, 3072, 4869, 6144, 7133, 7941, 8624, 9216};
  int d = p->freq[0] - p->freq[1];
  for (int i = 0; i < 8; i++) {
    if (iabs(d - AT[i]) < 40) {
      return 1;
    }
  }
  return 0;
}
static int in_tune(const patch_t *p, int r, int c) { /* a throw may move this pin: neither pitch nor level, nor the shape of the note, nor the steps */
  if (r < R_FN1) {
    return c < C_GT && c != C_BAM && multiple(p);
  }
  switch (c) {
    case C_ATI: case C_BTI: case C_AB: case C_BA: case C_SA: case C_SB: return 1;
    case C_R1: case C_F1: case C_V1: return !shapes(p, 0);
    case C_R2: case C_F2: case C_V2: return !shapes(p, 1);
    case C_RT: case C_ST: case C_SP: return !shapes(p, 2);
    default: return 0;
  }
}
#define IN(w) (what == D_ALL || what == (w))
static void throw_knobs(patch_t *p, int what) {
  int in = IN(D_CROSS);
  for (int i = 0; i < 2; i++) { /* (not a multiple: only a little, or the pitch goes) */
    int a = p->amt[i], free = multiple(p);
    die_num(&p->amt[i], in, free ? 5 : a * 3 / 4, free ? 90 : clamp(a + 8, 0, 100));
  }
  in = IN(D_WAVE);
  int w[4];
  for (int i = 0; i < 4; i++) {
    w[i] = die_pick(in, 0, 3, p->waves >> (2 * i) & 3);
  }
  p->waves = (uint8_t)WAVES(w[0], w[1], w[2], w[3]);
  for (int i = 0; i < 2; i++) {
    die_num(&p->timb[i], in, 0, 90), die_num(&p->symm[i], in, 0, 60);
  }
  static const uint8_t MODES[4] = {M_ONCE, M_HOLD, M_CYCLE, M_CYCLE};
  for (int i = 0; i < 2; i++) {
    in = IN(D_FUNC) && !shapes(p, i);
    die_num(&p->fn[i][0], in, 0, 100), die_num(&p->fn[i][1], in, 45, 105), die_num(&p->fn[i][2], in, 0, 100);
    int m = die_pick(in, 0, 3, 9);
    p->fn[i][3] = m < 4 ? MODES[m] : p->fn[i][3];
  }
  in = IN(D_RND) && !shapes(p, 2);
  die_num(&p->rnd[0], in, 20, 110), die_num(&p->rnd[1], in, 2, 12), die_num(&p->rnd[2], in, 10, 100);
  p->rnd[3] = (uint8_t)die_pick(in, 0, K_COUNT - 1, p->rnd[3]);
  in = IN(D_DEPTH);
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      int d = p->pin[r][c], to = die(15, 95);
      if (d && in && in_tune(p, r, c)) {
        to = (d < 0) ^ (die(0, 3) == 0) ? -to : to;
        d += (to - d) * die_much / 100;
        p->pin[r][c] = (int8_t)(d ? d : 1);
      }
    }
  }
}
#undef IN

static int face_in(int f, int c) { return !f || c / FACE == f - 1; }
static int pins_in(const patch_t *p) {
  int n = 0;
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      n += p->pin[r][c] != 0;
    }
  }
  return n;
}
static void clear_pins(patch_t *p, int f, int gate_too) {
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      if (face_in(f, c) && (gate_too || c != C_GT)) {
        p->pin[r][c] = 0;
      }
    }
  }
}
static int may_roll(const patch_t *p, int f, int r, int c) { /* SEQ and FX only if one asks for that face, and never the OCTAVE */
  return f > 3 ? r >= R_FN1 && c != C_OC && (f < 5 || fx_type(p->fx[0]) != F_OFF) : in_tune(p, r, c);
}
static void throw_pins(patch_t *p, int face) { /* new ones for the old ones; the gate's stay, and so do those on a pitch or a level */
  static const uint8_t FROM[8] = {R_FN1, R_FN2, R_FN2, R_SUM, R_FLUX, R_STEP, R_BELL, R_OR}, WHERE[8] = {0, 0, 0, 0, 1, 1, 2, 2};
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      if (face_in(face, c) && may_roll(p, face, r, c)) {
        p->pin[r][c] = 0;
      }
    }
  }
  for (int i = 0, tries = 0; i < dice_pins[face] && tries < 200 && pins_in(p) < PINS_MAX; tries++) {
    int any = WHERE[die(0, 7)], f = face ? face - 1 : any, r = FROM[die(0, 7)], d = die(20, 80), minus = die(0, 2), own = die(0, 4), who = die(0, 1), way = die(0, 2), c = f * FACE;
    if (f == 0 && own < 3) { /* A into B, B into A, now and then into itself */
      r = who, c = (own ? !who : who) * 3 + way, d = 50 + d * 5 / 8;
    } else if (f == 0) {
      c = who ? C_BTI : C_ATI;
    } else {
      c += die(0, f == 4 ? 2 : FACE - 1);
    }
    if (!p->pin[r][c] && may_roll(p, face, r, c)) {
      p->pin[r][c] = (int8_t)(minus ? d : -d), i++;
    }
  }
}
/* how a sound sounds, worked out off the air: C4 through the gate, with what moves it down, then up. How loud it is and
 * how truly it repeats after so many frames: a throw that comes out much louder or softer, or loses the pitch, is not taken */
#define EAR 480
#define EAR_LAG 520
static int16_t ear[EAR + EAR_LAG];
static __attribute__((noinline)) void ear_run(duo_t *d, int32_t *z, const osc_t *k, int32_t *s) { duo_run(d, z, k, H_ANY, k->to[0], k->to[1], s); }
static int ear_same(int lag, int step) { /* 0..256 */
  uint32_t e = 1, d = 0;
  for (int i = 0; i < EAR; i += step) {
    int a = ear[i] >> 5, b = ear[i + lag] >> 5;
    e += (uint32_t)(a * a + b * b), d += (uint32_t)((a - b) * (a - b));
  }
  e = (e >> 8) + 1;
  return d / e > 256 ? 0 : 256 - (int)(d / e);
}
static uint32_t listen(const patch_t *P, int *lag, int *same) { /* *lag 0: find it */
  uint32_t loud = 0;
  *same = 0;
  for (int up = 0; up < 2; up++) {
    static osc_t k;
    duo_t d = {0};
    int32_t z[2] = {0}, s[SUB], md[VC] = {0}, am[2] = {32768, 32768}, src = up ? 28000 : 7000, dc = 0, l1 = 0, l2 = 0, f = gate_f(P->gmode, 24000);
    k = (osc_t){0};
    k.ib = freq_inc(P->freq[1]), k.ia = freq_inc(P->freq[0]);
    int rt = ratio_find(P->freq[0] - P->freq[1]);
    k.ia = rt < 0 ? k.ia : k.ib / RATIO[rt].q * RATIO[rt].p;
    for (int r = R_FN1; r < ROWS; r++) {
      for (int c = C_ATI; c < VC; c++) {
        int v = P->pin[r][c];
        if (v && c == C_BAM) {
          am[1] = (int32_t)(((int64_t)am[1] * (v > 0 ? 32768 - (32768 - src) / 100 * v : 32768 + src / 100 * v)) >> 15);
        } else if (v) {
          md[c] += c == C_BFM ? 0 : src * v / 100;
        }
      }
    }
    osc_pins(P, &k, md, am, 1);
    for (int i = -SUB * 8; i < EAR + EAR_LAG; i += SUB) {
      ear_run(&d, z, &k, s);
      for (int j = 0; j < SUB; j++) {
        dc += s[j] - (dc >> 8);
        l1 += ((s[j] - (dc >> 8) - l1) * (f >> 2)) >> 13;
        l2 += ((l1 - l2) * (f >> 2)) >> 13;
        if (i + j >= 0 && i + j < EAR + EAR_LAG) {
          ear[i + j] = (int16_t)clamp(l2, -32768, 32767);
        }
      }
    }
    for (int i = 0; i < EAR + EAR_LAG; i++) {
      loud += (uint32_t)((ear[i] >> 5) * (ear[i] >> 5));
    }
    if (!*lag) {
      int best = 0;
      for (int l = 24; l < EAR_LAG; l++) {
        int v = ear_same(l, 3) - l / 32;
        best = v > best ? *lag = l, v : best;
      }
      *lag = *lag ? *lag : 100;
    }
    *same += ear_same(*lag, 1);
  }
  return loud + 1;
}
static int ear_was;
static uint32_t ear_loud;
static int dice_off(const patch_t *p) { /* how far a throw is off: 0 is good */
  int same;
  uint32_t e = listen(p, &ear_lag, &same), up = e / (ear_loud / 64 + 1), down = ear_loud / (e / 64 + 1);
  int far = (int)((up > down ? up : down) > 6400 ? 6400 : up > down ? up : down) - 96; /* within 1.8 dB */
  return (far > 0 ? far : 0) + (ear_was - same > 60 ? (ear_was - same - 60) * 2 : 0);
}
static void dice_try(patch_t *p, int w, int n) { /* w: a WHAT, or 100 + a face. It throws until one is good; else the nearest one */
  patch_t best = *p;
  int off = 1 << 30;
  for (int i = 0; i < 10 && off; i++) {
    patch_t q = *p;
    die_begin((uint32_t)(n * 16 + i) + ((uint32_t)w << 12));
    if (w < 100) {
      die_much = dice_much[w], throw_knobs(&q, w);
    } else {
      throw_pins(&q, w - 100);
    }
    int o = dice_off(&q);
    if (o < off) {
      off = o, best = q;
    }
  }
  *p = best;
}
static void dice_go(void) { /* the sound as the throws and CLEAR say: ALL first, then the parts */
  if (!ear_lag) {
    ear_loud = listen(&dice_from, &ear_lag, &ear_was);
  }
  patch_t p = dice_from;
  for (int f = 0; f <= FACES; f++) {
    if (dice_pn[f]) {
      dice_try(&p, 100 + f, dice_pn[f]);
    }
  }
  for (int w = 0; w < D_COUNT; w++) {
    if (w == dice_what) {
      dice_mid = p;
    }
    if (dice_n[w]) {
      dice_try(&p, w, dice_n[w]);
    }
  }
  for (int f = 0; f <= FACES; f++) { /* CLEAR is over all of it, till the next ROLL */
    if (dice_clear[f]) {
      clear_pins(&p, f, dice_clear[f] > 1);
    }
  }
  patch = dice_out = p;
}
