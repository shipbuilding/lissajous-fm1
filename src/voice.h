/* SPDX-License-Identifier: GPL-3.0-only */
/* two oscillators that modulate each other, each with a wavefolder; two functions of time, a source of chance, and a
 * low-pass gate. Levels are Q15, phases 32 bits, frequencies notes in Q8 */

#define SUB 16 /* audio() works in blocks of this many frames */
#define VOICES 4
#define FN_ONE (1 << 24)

/* ---- frequencies */
static uint32_t pitch_inc(int32_t note_q8, int32_t factor) { /* the phase step of a note; a Q16 factor on top */
  note_q8 = clamp(note_q8, 0, 127 << 8);
  int n = note_q8 >> 8;
  uint32_t a = note_inc(n);
  if (n < 127) {
    a += (uint32_t)(((uint64_t)(note_inc(n + 1) - a) * (uint32_t)(note_q8 & 255)) >> 8);
  }
  return (uint32_t)(((uint64_t)a * (uint32_t)factor) >> 16);
}
#define FREQ_LO (-48 * 256) /* 0.5 Hz */
#define FREQ_HI (120 * 256) /* 8.4 kHz */
static uint32_t freq_inc(int32_t q8) { /* the same, five octaves further down */
  return q8 < 0 ? pitch_inc(q8 + 60 * 256, 65536) >> 5 : pitch_inc(q8, 65536);
}

/* the simple ratios A:B, and how far apart they are, a note's Q8. Exactly there, both run off one step */
#define RATIOS 35
static const struct {
  uint8_t p, q;
  int16_t d;
} RATIO[RATIOS] = {{1, 8, -9216}, {1, 7, -8624}, {1, 6, -7941}, {1, 5, -7133}, {1, 4, -6144}, {2, 7, -5552}, {1, 3, -4869}, {2, 5, -4061},
                   {1, 2, -3072}, {4, 7, -2480}, {3, 5, -2264}, {2, 3, -1797}, {5, 7, -1491}, {3, 4, -1275}, {4, 5, -989}, {5, 6, -808}, {7, 8, -592}, {1, 1, 0},
                   {8, 7, 592}, {6, 5, 808}, {5, 4, 989}, {4, 3, 1275}, {7, 5, 1491}, {3, 2, 1797}, {5, 3, 2264}, {7, 4, 2480}, {2, 1, 3072}, {5, 2, 4061},
                   {3, 1, 4869}, {7, 2, 5552}, {4, 1, 6144}, {5, 1, 7133}, {6, 1, 7941}, {7, 1, 8624}, {8, 1, 9216}};
static int ratio_find(int32_t d) {
  for (int i = 0; i < RATIOS; i++) {
    int32_t e = d - RATIO[i].d;
    if (e >= -2 && e <= 2) {
      return i;
    }
  }
  return -1;
}

static int ratio_at(int32_t d) { /* the one within a cent, -1 none. (Asked every block: it keeps the last answer) */
  static int32_t was = 1 << 30;
  static int at = -1;
  if (d != was) {
    at = ratio_find(d), was = d;
  }
  return at;
}

/* envelope, function and glide times: 1 ms * 2^(p/10), p 0..127 -> 1 ms .. ~6.6 s */
static const uint16_t POW10[10] = {1024, 1097, 1176, 1261, 1351, 1448, 1552, 1663, 1783, 1911};
static uint32_t time_q10(int p) { return (uint32_t)POW10[p % 10] << (p / 10); } /* ms */
static uint32_t time_samples(int p) { return time_q10(p) * 441u / 10240u + 1u; }

/* ---- an oscillator */
static struct {
  int16_t v, d; /* the value, and how far to the next one */
} SINE[512];
static void sine_setup(void) {
  for (uint32_t i = 0; i < 512; i++) {
    SINE[i].v = (int16_t)sine(i << 23), SINE[i].d = (int16_t)(sine((i + 1) << 23) - SINE[i].v);
  }
}
static inline int32_t sine_in(uint32_t phase) { /* as sine(), for the inner loops: a straight line between two of 512 */
  uint32_t i = phase >> 23;
  return SINE[i].v + ((SINE[i].d * (int32_t)(phase >> 11 & 4095)) >> 12);
}

typedef struct { /* what a block of frames needs, worked out once */
  uint32_t ia, ib;
  int32_t d[2][6];    /* A's and B's depth into each of A FM AM TI, B FM AM TI: Q15 */
  int32_t timb[2];    /* TIMBRE: Q12, 0 none; the knob at 100: 15500 */
  int32_t am[2];      /* what the slow sources leave of each level, Q15 */
  int32_t symm[2];
  int32_t soft[2], slope[2], hard[2]; /* how steep a jump may be at this pitch: a ramp's last bit, its slope; how far over the top */
  int32_t ti0[2], am0[2], ws[2]; /* what osc() would work out again and again: see ready() */
  uint8_t wave[2], to[2];
  uint8_t on[4];      /* A: AM TI; B: AM TI: some pin of A or B is there */
} osc_t;
typedef struct {
  uint32_t pa, pb;
  int32_t a, b;    /* the last outputs, a little smoothed: what goes back in */
} duo_t;

/* a knob, 0..100, as osc() takes it */
#define P_TIMB(v) ((v) * 155)
#define P_SYMM(v) ((v) * 166)

/* the depth of an amount, 0..100: gentle at first */
static int32_t depth_of(int v) { return v * 200 + v * v * 6 / 5; }

static inline __attribute__((always_inline)) int32_t clip_soft(int32_t x) { /* round shoulders; the top at 3/4, about as loud as a sine */
  x = x > 32767 ? 32767 : x < -32767 ? -32767 : x;
  return sine_in((uint32_t)x << 15) * 3 >> 2;
}

static void ready(osc_t *k) { /* the pins on TIMBRE go one way from the knob: half of their depth is there all the time; AM leaves the rest */
  for (int i = 0; i < 2; i++) {
    const int32_t *a = &k->d[0][i * 3], *b = &k->d[1][i * 3];
    int32_t d = a[1] + b[1];
    k->on[i * 2] = a[1] || b[1], k->on[i * 2 + 1] = a[2] || b[2];
    k->ti0[i] = k->timb[i] + (a[2] >> 1) + (b[2] >> 1);
    k->am0[i] = 32768 - (d > 32767 ? 32767 : d);
    k->ws[i] = k->symm[i] > 8192 ? 16384 : k->symm[i] * 2;
  }
}

/* what is known of a block before it runs, for the sounds with two sines that fold: each kind has its own loop */
enum { H_AM = 1, H_ATI = 2, H_AFOLD = 4, H_BTI = 8, H_ALL = 15, H_ANY = 16 };

/* c 0: A, 3: B. has: H_...; H_ANY: look. wave, to: its WAVE, and what TIMBRE makes of it */
static inline __attribute__((always_inline)) int32_t osc(uint32_t ph, int32_t a, int32_t b, const osc_t *k, int c, int has, int wave, int to) {
  const int32_t *da = &k->d[0][c], *db = &k->d[1][c];
  const int i = c != 0;
  ph += ((uint32_t)a * (uint32_t)da[0] + (uint32_t)b * (uint32_t)db[0]) * 2u; /* (round and round: no harm) */
  int32_t s, x = (int32_t)ph >> 16, u = 32768 - (x < 0 ? -x : x);
  int32_t saw = 0;
  if (wave == WV_SAW || to == Y_SAW) { /* a ramp; its jump takes a few samples: that keeps the mirror images down */
    saw = u < k->soft[i] ? (u * k->slope[i]) >> 8 : 32768 - u;
    saw = x < 0 ? (u < k->soft[i] ? -saw : x) : saw;
  }
  if (wave == WV_SIN) {
    s = sine_in(ph);
  } else if (wave == WV_TRI) {
    int32_t t = (int32_t)(ph + 0x40000000u) >> 15;
    s = (t < 0 ? -t : t) - 32768;
    s = s > 32767 ? 32767 : s;
  } else if (wave == WV_SAW) {
    s = saw;
  } else { /* a sine, far over the top */
    s = clip_soft((sine_in(ph) * k->hard[i]) >> 8);
  }
  int32_t t = k->ti0[i];
  if (has == H_ANY ? k->on[i * 2 + 1] : has & (i ? H_BTI : H_ATI)) { /* TIMBRE: the other one sways it */
    t += ((a >> 2) * da[2] >> 14) + ((b >> 2) * db[2] >> 14);
    t = t < 0 ? 0 : t;
  }
  if (to == Y_SAW) { /* from one to the other in a straight line */
    if (t > 0) {
      int32_t p = t + (t >> 4);
      p = p > 16384 ? 16384 : p;
      s += ((saw - s) * p) >> 14;
    }
  } else if (to == Y_SQU) { /* higher and higher against a ceiling; SYMM: more of it on one side */
    if (t > 0) {
      int32_t p = t > 16384 ? 16384 : t, w = p > 8192 ? 16384 : p * 2;
      int32_t f = clip_soft(((s + k->symm[i]) * (256 + (((p >> 2) * (k->hard[i] - 256)) >> 12))) >> 8);
      s += ((f - s) * w) >> 14;
    }
  } else if (has == H_ANY ? t > 0 || k->symm[i] : i || has & H_AFOLD) { /* what goes over the edge comes back in: a sine of the level */
    int32_t f = sine_in((((uint32_t)s * (uint32_t)(4096 + t) >> 12) + (uint32_t)k->symm[i]) << 15); /* (round and round) */
    int32_t w = t > 2048 ? 16384 : t << 3;
    w = k->ws[i] > w ? k->ws[i] : w;
    s += ((f - s) * w) >> 14;
    if (to == Y_FOLD2) {
      s += ((sine_in((uint32_t)f * (uint32_t)(3 << 14)) - s) * 7000) >> 14;
    }
  }
  if (has == H_ANY ? k->on[i * 2] : has & H_AM) { /* all the way: ring modulation */
    int32_t g = k->am0[i] + ((a * da[1]) >> 15) + ((b * db[1]) >> 15);
    s = (s * clamp(g, -32767, 32767)) >> 15;
  }
  return s;
}

/* has: H_ANY takes any waves; with anything else both are sines that fold */
static inline __attribute__((always_inline)) void duo_step(duo_t *v, const osc_t *k, uint32_t ia, uint32_t ib, int has, int to_a, int to_b, int32_t *a, int32_t *b) {
  int any = has == H_ANY;
  v->pa += ia, v->pb += ib;
  *a = (osc(v->pa, v->a, v->b, k, 0, has, any ? k->wave[0] : WV_SIN, to_a) * k->am[0]) >> 15;
  v->a = (v->a + *a) >> 1;
  *b = (osc(v->pb, *a, v->b, k, 3, has, any ? k->wave[1] : WV_SIN, to_b) * k->am[1]) >> 15;
  v->b = (v->b + *b) >> 1;
}

/* ---- the voice */
typedef struct {
  duo_t duo;
  int32_t z[2];          /* the way down from twice the rate */
  int32_t dc;            /* Q8 */
  int32_t lamp, l1, l2;  /* the gate's lamp, Q23; its two poles */
  int32_t g_now, f_now;  /* where the last block left the gate */
  int32_t at[2];         /* the notes the steps are for, */
  uint32_t inc[2];       /* and those steps */
  int32_t cur[2];        /* the glided notes of A and B, Q8 (with 4 bits more) */
  int32_t fn[2];         /* FUNC 1 and 2: the place on the hill, 0..FN_ONE */
  uint8_t fs[2];         /* 0 at rest, 1 up, 2 there, 3 down */
  int32_t step, bell;    /* RANDOM's held values, Q15 */
  int32_t src[ROWS];     /* the slow sources now */
  int32_t open;
  uint8_t stage;         /* 0 at rest, 1 sounding, 4 let go (the player's) */
  uint8_t root, gate, vel, fresh;
  uint8_t tm[2][2];      /* RISE and FALL of FUNC 1 and 2 with their pins on them */
  int8_t cv[2];          /* and CURVE, -50..50 */
  uint8_t draw, stairs;  /* STEP and BELL are to be drawn; among how many steps the last time */
  uint32_t age;
} voice_t;
static voice_t vo[VOICES];
static osc_t vk[VOICES];
static uint32_t age_now;
static int lead; /* the voice started last: the screen follows it */
/* a fifth voice nobody hears: what there is only one of (RATE, SEQ, the effect) follows its functions and its STEP and
 * BELL. Struck with every note, and by the steps CHANCE leaves out; it goes on while the sequencer runs, so that a
 * pattern that silenced itself comes back */
static voice_t ghost;
static uint8_t ghost_hit;   /* a step left out */
static int32_t gmd[COLS];   /* what its pins add, Q15 */
static uint8_t gin[COLS];   /* a pin is in there */

/* ---- RANDOM */
static uint32_t rnd_tick;          /* the player: clock ticks */
static uint32_t rnd_ph;
static int32_t rnd_from, rnd_to, rnd_flux;
static uint8_t rnd_new;            /* STEP and BELL: draw again, for every voice */
#define BINS 7
static volatile uint8_t bell_bin[BINS]; /* the last draws, as they pile up */
static int32_t rnd_q15(void) { return (int32_t)(random32() >> 16) - 32768; }
static int32_t draw_step(int n) {
  return (int32_t)(random32() % (uint32_t)n) * 65534 / (n - 1) - 32767;
}
static int32_t draw_bell(int32_t s) { /* SPREAD: from all in the middle, over a bell, to anywhere */
  int32_t w = (rnd_q15() + rnd_q15() + rnd_q15() + rnd_q15()) / 4, u = rnd_q15();
  w = s < 50 ? w * s / 50 : w + (u - w) / 50 * (s - 50);
  int b = clamp((w + 32768) * BINS >> 16, 0, BINS - 1);
  if (bell_bin[b] >= 5) { /* a pile is full: all of them sink */
    for (int i = 0; i < BINS; i++) {
      bell_bin[i] = bell_bin[i] ? bell_bin[i] - 1 : 0;
    }
  }
  bell_bin[b]++;
  return w;
}
static uint32_t rnd_rate(int v) { return pitch_inc(v * 256 * 119 / 127, 65536) >> 8; } /* 0.03 .. 31 Hz */

static void set_times(voice_t *x) {
  for (int i = 0; i < 2; i++) {
    x->tm[i][0] = patch.fn[i][0], x->tm[i][1] = patch.fn[i][1], x->cv[i] = (int8_t)(patch.fn[i][2] - 50);
  }
}
static void start_voice(int v, int note, int velocity) { /* from where everything is: no clicks */
  voice_t *x = &vo[v];
  x->fresh = x->stage == 0;
  x->root = (uint8_t)clamp(note, 0, 127);
  x->vel = (uint8_t)clamp(velocity, 1, 127);
  x->gate = 1, x->stage = 1;
  x->fs[0] = 1;
  if (patch.trig2 == T_KEY) {
    x->fs[1] = 1, ghost.fs[1] = 1;
  }
  ghost.fs[0] = 1;
  if (x->fresh) {
    set_times(x);
    x->duo.pa = x->duo.pb = 0, x->duo.a = x->duo.b = 0;
  }
  if (patch.rnd[3] == K_KEY || !x->age) {
    x->draw = 1;
  }
  x->age = ++age_now;
  lead = v;
}

/* a place on the hill to its height, CURVE -50..50: hanging, straight, bulging */
static int32_t fn_shape(int32_t x, int curve) { /* Q15 in, out */
  int32_t u = curve < 0 ? x : 32768 - x, e = (u * u) >> 15;
  e = (int32_t)(((int64_t)e * e) >> 15);
  e = curve < 0 ? e : 32768 - e;
  int c = curve < 0 ? -curve : curve;
  return x + (e - x) * c / 50;
}

static void fn_run(const patch_t *P, voice_t *x, int i, int again, int *top, int *end) {
  const uint8_t *f = P->fn[i];
  int32_t *v = &x->fn[i];
  if (!x->fs[i] && f[3] == M_CYCLE && again) {
    x->fs[i] = 1;
  }
  if (x->fs[i] == 1) {
    *v += (int32_t)(FN_ONE / time_samples(x->tm[i][0])) * SUB;
    if (*v >= FN_ONE) {
      *v = FN_ONE, *top = 1;
      x->fs[i] = f[3] == M_HOLD ? 2 : 3;
    }
  } else if (x->fs[i] == 3) {
    *v -= (int32_t)(FN_ONE / time_samples(x->tm[i][1])) * SUB;
    if (*v <= 0) {
      *v = 0, *end = 1;
      x->fs[i] = f[3] == M_CYCLE && again ? 1 : 0;
    }
  }
  if (f[3] == M_HOLD && !x->gate && x->fs[i] && x->fs[i] < 3) {
    x->fs[i] = 3;
  }
}

static void edges(osc_t *k, int i, uint32_t step) { /* step: of the phase, 16 bits */
  int32_t w = clamp((int32_t)step * 3, 1000, 16000);
  k->soft[i] = w, k->slope[i] = ((32768 - w) << 8) / w;
  k->hard[i] = clamp((int32_t)(17u * 65536u / (step + 1u)), 400, 10 * 256);
}

/* A's and B's own pins, A>B and B>A over the ones that cross; md, am: what the slow sources add (0: nothing); by: how
 * softly it goes there, 1 at once */
static void osc_pins(const patch_t *P, osc_t *k, const int32_t *md, const int32_t *am, int by) {
  uint32_t most = k->ia > k->ib ? k->ia : k->ib;
  int32_t keep = most < 68000000u ? 32768 : (int32_t)(68000000u / (most >> 15)); /* from 700 Hz on */
  keep = keep < 9000 ? 9000 : keep;
  int32_t cross[2] = {depth_of(P->amt[0]), depth_of(P->amt[1])};
  for (int i = 0; i < 2 && md; i++) { /* A>B, B>A with their pins: the same curve, finer */
    if (md[C_AB + i]) {
      int32_t a = clamp(P->amt[i] * 256 + ((md[C_AB + i] * 100) >> 7), 0, 25600);
      cross[i] = ((a * 200) >> 8) + (((a * a) >> 8) * 6 / 5 >> 8);
    }
  }
  for (int r = 0; r < 2; r++) {
    const int8_t *in = P->pin[r];
    for (int c = 0; c < 6; c++) {
      if (!in[c] && !k->d[r][c]) {
        continue;
      }
      int32_t d = in[c], full = (c < 3) == (r == 1) ? cross[r] : depth_of(50); /* into itself: half as far */
      d = d ? full * d / 100 : 0;
      d = c % 3 != 1 ? (int32_t)(((int64_t)d * keep) >> 15) : d * 2; /* (AM adds no more than the sum) */
      d = c % 3 == 1 && d > 32767 ? 32767 : c % 3 == 1 && d < -32767 ? -32767 : d;
      k->d[r][c] += (d - k->d[r][c]) / by;
      k->d[r][c] = d - k->d[r][c] < 4 && k->d[r][c] - d < 4 ? d : k->d[r][c];
    }
  }
  for (int i = 0; i < 2; i++) {
    int32_t f = P_TIMB(P->timb[i]) + (md ? (md[i ? C_BTI : C_ATI] * 5) >> 3 : 0);
    k->timb[i] += (clamp(f, 0, 40000) - k->timb[i]) / by;
    k->am[i] += ((am ? am[i] : 32768) - k->am[i]) / by;
  }
  for (int i = 0; i < 2; i++) {
    int32_t sy = md && md[C_SA + i] ? clamp(P_SYMM(P->symm[i]) + ((md[C_SA + i] >> 4) * 16600 >> 11), 0, 16600) : P_SYMM(P->symm[i]);
    k->symm[i] = iabs(sy - k->symm[i]) < 4 ? sy : k->symm[i] + (sy - k->symm[i]) / by;
    k->wave[i] = (uint8_t)wave_of(P, i), k->to[i] = (uint8_t)way_of(P, i);
    if (k->wave[i] == WV_SQU && k->to[i] == Y_SQU) { /* there already: one ceiling is enough */
      k->wave[i] = WV_SIN, k->timb[i] = 16384;
    }
    if (k->wave[i] >= WV_SAW || k->to[i] >= Y_SAW) { /* the steps are half as long: twice the rate; the other one's FM makes them longer */
      uint32_t me = (i ? k->ib : k->ia) >> 17, you = (i ? k->ia : k->ib) >> 17;
      int32_t d = k->d[!i][i ? C_BFM : C_AFM];
      edges(k, i, me + (you * (uint32_t)(d < 0 ? -d : d) >> 15) * 3u);
    }
  }
  ready(k);
}

/* the slow sources' pins, gathered now and then: those into a voice, into what moves it, into what there is one of */
typedef struct {
  uint8_t r, c;
  int8_t d;
} plug_t;
static plug_t plug[PINS_MAX], tplug[PINS_MAX], gplug[PINS_MAX];
static int plugs, tplugs, gplugs;
#define VC (C_RG + 1) /* the columns voice_control() adds up */
static int is_once(int c) { return c == C_RT || c >= C_LE; }
static int is_time(int c) { return (c >= C_R1 && c <= C_F2) || c == C_ST || c == C_SP || c == C_V1 || c == C_V2; }
static void gather(const patch_t *P) {
  int n = 0, t = 0, g = 0;
  uint8_t in[COLS] = {0};
  for (int r = R_FN1; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      if (P->pin[r][c] && n + t + g < PINS_MAX) {
        *(is_once(c) ? &gplug[g++] : is_time(c) ? &tplug[t++] : &plug[n++]) = (plug_t){(uint8_t)r, (uint8_t)c, P->pin[r][c]};
        in[c] = 1;
      }
    }
  }
  plugs = n, tplugs = t, gplugs = g;
  for (int c = C_RT; c < COLS; c++) {
    gin[c] = in[c], gmd[c] = in[c] ? gmd[c] : 0;
  }
}

/* one block of what moves: the functions, RANDOM's draws, the pins on them. draws: STEP and BELL come with RANDOM's CLOCK */
static void movers(const patch_t *P, voice_t *x, int again, int draws) {
  int32_t *s = x->src;
  int top = 0, end = 0, none = 0;
  fn_run(P, x, 0, again, &top, &end);
  if ((P->trig2 == T_EOR && top) || (P->trig2 == T_EOC && end)) {
    x->fs[1] = 1;
  }
  fn_run(P, x, 1, again, &none, &none);
  if (draws && (rnd_new || (P->rnd[3] == K_EOC && end))) {
    x->draw = 1;
  }
  s[R_FN1] = fn_shape(x->fn[0] >> 9, x->cv[0]);
  s[R_FN2] = fn_shape(x->fn[1] >> 9, x->cv[1]);
  int32_t a1 = s[R_FN1] * P->amount[0] / 100, a2 = s[R_FN2] * P->amount[1] / 100;
  s[R_SUM] = clamp(a1 + a2, -32767, 32767);
  s[R_OR] = a1 > a2 ? a1 : a2;
  s[R_FLUX] = rnd_flux, s[R_STEP] = x->step, s[R_BELL] = x->bell;
  s[R_VELO] = x->vel * 258, s[R_WHEEL] = modwh * 258, s[R_AFTER] = after * 258;

  int32_t md[6] = {0}, st = 0, sp = 0; /* RISE FALL RISE FALL CURVE CURVE */
  for (int i = 0; i < tplugs; i++) {
    int c = tplug[i].c;
    int32_t v = s[tplug[i].r] * tplug[i].d / 100;
    *(c == C_ST ? &st : c == C_SP ? &sp : c >= C_V1 ? &md[4 + c - C_V1] : &md[c - C_R1]) += v;
  }
  /* STEPS and SPREAD count when a value is drawn, never between: nothing jumps by itself. Their pins see STEP and BELL
   * as they were until then: RANDOM on its own STEPS goes from one draw to the next */
  if (x->draw) {
    x->draw = 0;
    x->stairs = (uint8_t)clamp(P->rnd[1] + ((st * 14 + 16384) >> 15), 2, 16);
    x->step = draw_step(x->stairs), x->bell = draw_bell(clamp(P->rnd[2] + ((sp * 100) >> 15), 0, 100));
    s[R_STEP] = x->step, s[R_BELL] = x->bell;
    if (x == &vo[lead]) {
      ghost.step = x->step, ghost.bell = x->bell;
    }
  }
  /* RISE and FALL, for the next block: times, so 64 up is 84 times as long. They stay within what the knobs reach (1 ms ..
   * 6.6 s): a function that moves itself bends, and goes on */
  if (!tplugs) {
    set_times(x);
    return;
  }
  for (int i = 0; i < 4; i++) {
    x->tm[i >> 1][i & 1] = (uint8_t)clamp(P->fn[i >> 1][i & 1] + ((md[i] * 64 + 16384) >> 15), 0, 127);
  }
  x->cv[0] = (int8_t)clamp(P->fn[0][2] - 50 + ((md[4] * 100) >> 15), -50, 50);
  x->cv[1] = (int8_t)clamp(P->fn[1][2] - 50 + ((md[5] * 100) >> 15), -50, 50);
}

static void ghost_run(const patch_t *P, int running) { /* once a block, after the voices */
  if (!gplugs) {
    ghost_hit = 0;
    return;
  }
  const voice_t *l = &vo[lead];
  if (ghost_hit) {
    ghost.fs[0] = 1, ghost.fs[1] = P->trig2 == T_KEY ? 1 : ghost.fs[1];
    ghost.draw = P->rnd[3] == K_KEY;
    ghost_hit = 0;
  }
  ghost.gate = l->gate, ghost.vel = l->vel ? l->vel : 100;
  movers(P, &ghost, l->gate || running || (P->open && !P->poly), !l->stage);
  int32_t md[COLS] = {0};
  for (int i = 0; i < gplugs; i++) {
    md[gplug[i].c] += ghost.src[gplug[i].r] * gplug[i].d / 100;
  }
  for (int c = C_RT; c < COLS; c++) {
    gmd[c] = md[c];
  }
}
/* v with its pins on it; 100 of DEPTH: span */
static int with_pins(int c, int v, int span, int lo, int hi) { return clamp(v + ((gmd[c] * span + 16384) >> 15), lo, hi); }

/* one block of a voice: the functions, the pins, what the oscillators and the gate do in it. 0: it went to rest */
static int voice_control(const patch_t *P, int w) {
  voice_t *x = &vo[w];
  osc_t *k = &vk[w];
  const int32_t *s = x->src;
  int32_t md[VC] = {0}, am[2] = {32768, 32768};
  movers(P, x, x->gate || (P->open && !P->poly), 1);
  for (int i = 0; i < plugs; i++) {
    int c = plug[i].c, r = plug[i].r, d = plug[i].d;
    if (c == C_AFM || c == C_BFM) { /* +-4 octaves; the first half of the depth is the fine one */
      md[c] += (int32_t)(((int64_t)s[r] * (d * (d < 0 ? -d : d))) >> 15) * 12288 / 10000;
    } else if (c == C_AAM || c == C_BAM) {
      int32_t u = r >= R_FLUX && r <= R_BELL ? (s[r] + 32768) / 2 : s[r], g;
      g = d > 0 ? 32768 - (32768 - u) / 100 * d : 32768 + u / 100 * d;
      am[c == C_BAM] = (int32_t)(((int64_t)am[c == C_BAM] * clamp(g, 0, 32768)) >> 15);
    } else {
      md[c] += s[r] * d / 100;
    }
  }

  /* the notes: the key moves both, their relation stays */
  int32_t key = (x->root - 60) * 256 + (bend >> 4), inc[2];
  int32_t gl = P->glide ? (int32_t)(65536u * SUB / time_samples(P->glide * 7 / 8)) : 65536;
  gl = gl > 65536 ? 65536 : gl;
  for (int i = 0; i < 2; i++) {
    int32_t to = (P->freq[i] + key) * 16;
    x->cur[i] = x->fresh || gl == 65536 ? to : x->cur[i] + (int32_t)(((int64_t)(to - x->cur[i]) * gl) >> 16);
    if (x->cur[i] != to && to - x->cur[i] < 16 && x->cur[i] - to < 16) {
      x->cur[i] = to;
    }
  }
  x->fresh = 0;
  for (int i = 0; i < 2; i++) { /* (worked out when it moves) */
    int32_t at = (x->cur[i] >> 4) + md[i ? C_BFM : C_AFM];
    if (at != x->at[i] || !x->inc[i]) {
      x->at[i] = at, x->inc[i] = freq_inc(at);
    }
    inc[i] = (int32_t)x->inc[i];
  }
  int rt = ratio_at(P->freq[0] - P->freq[1]);
  if (rt >= 0 && md[C_AFM] == md[C_BFM]) { /* exactly: the figure stands still */
    uint32_t ib = (uint32_t)inc[1], q = RATIO[rt].q, p = RATIO[rt].p;
    inc[0] = (int32_t)(ib / q * p + ib % q * p / q);
  }
  k->ia = (uint32_t)inc[0], k->ib = (uint32_t)inc[1];

  osc_pins(P, k, md, am, 4);

  /* the gate: a lamp that lights at once and goes out slowly, the slower the darker it is */
  int32_t base = P->poly && !x->gate ? 0 : P->open * 32767 / 100;
  x->open = clamp(base + md[C_GT], 0, 32767);
  int32_t to = x->open << 8;
  if (to > x->lamp) {
    x->lamp += (int32_t)(((int64_t)(to - x->lamp) * 9000) >> 15);
  } else {
    int32_t rg = clamp(P->ring + ((md[C_RG] * 100) >> 15), 0, 100), fall = 16000 / (4 + rg * rg / 24), v = x->lamp >> 8;
    fall -= (int32_t)(((int64_t)fall * (32768 - v)) >> 16);
    x->lamp -= (int32_t)(((int64_t)(x->lamp - to) * fall) >> 15) + 16;
    x->lamp = x->lamp < to ? to : x->lamp;
  }
  if (!x->gate && !x->fs[0] && !x->fs[1] && !x->open && x->lamp < 4000 && !(P->open && !P->poly)) {
    x->stage = 0, x->lamp = 0, x->l1 = x->l2 = x->dc = x->z[0] = x->z[1] = x->g_now = 0;
    x->fn[0] = x->fn[1] = 0;
    return 0;
  }
  return 1;
}

/* how far the lamp opens the filter: a one-pole coefficient, Q15 */
static int32_t gate_f(int mode, int32_t v) { return mode == G_VCA ? 32000 : 200 + (int32_t)(((int64_t)((v * v) >> 15) * 29000) >> 15); }

static inline __attribute__((always_inline)) void duo_run(duo_t *d, int32_t *z, const osc_t *from, int has, int to_a, int to_b, int32_t *restrict out) {
  const osc_t here = *from, *k = &here; /* (nobody else writes to this one: it can stay in registers) */
  uint32_t ia = k->ia / 2, ib = k->ib / 2; /* twice the rate, then a [1 3 3 1] on the way down */
  int32_t a, b, c, z0 = z[0], z1 = z[1];
  duo_t v = *d;
  for (int i = 0; i < SUB; i++) {
    duo_step(&v, k, ia, ib, has, to_a, to_b, &a, &b);
    duo_step(&v, k, ia, ib, has, to_a, to_b, &a, &c);
    out[i] = (z0 + 3 * (z1 + b) + c) >> 3;
    z0 = b, z1 = c;
  }
  z[0] = z0, z[1] = z1;
  *d = v;
}

static void voice_run(const patch_t *P, int w, uint32_t n, int32_t gl, int32_t gr, int32_t *restrict l, int32_t *restrict r) {
  voice_t *x = &vo[w];
  osc_t *k = &vk[w];
  int32_t s[SUB];
  int has = k->wave[0] | k->wave[1] | k->to[0] | k->to[1] ? H_ANY + k->to[0] + k->to[1] * 4 : (k->on[0] || k->on[2] ? H_AM : 0) | (k->on[1] ? H_ATI | H_AFOLD : k->timb[0] || k->symm[0] ? H_AFOLD : 0) | (k->on[3] ? H_BTI : 0);
#define RUN(h) case h: duo_run(&x->duo, x->z, k, h, Y_FOLD, Y_FOLD, s); break
#define GO(a, b) case H_ANY + (a) + (b) * 4: duo_run(&x->duo, x->z, k, H_ANY, a, b, s); break
  switch (has) {
    RUN(0); RUN(H_AM); RUN(H_AFOLD); RUN(H_AFOLD | H_AM); RUN(H_AFOLD | H_ATI); RUN(H_AFOLD | H_ATI | H_AM);
    RUN(H_BTI); RUN(H_BTI | H_AM); RUN(H_BTI | H_AFOLD); RUN(H_BTI | H_AFOLD | H_AM); RUN(H_BTI | H_AFOLD | H_ATI); RUN(H_ALL);
    GO(0, 0); GO(0, 1); GO(0, 2); GO(0, 3); GO(1, 0); GO(1, 1); GO(1, 2); GO(1, 3);
    GO(2, 0); GO(2, 1); GO(2, 2); GO(2, 3); GO(3, 0); GO(3, 1); GO(3, 2); GO(3, 3);
  }
#undef RUN
#undef GO
  int32_t v = x->lamp >> 8, f1 = gate_f(P->gmode, v), g1 = P->gmode == G_LPF ? (v > 1000 ? 32767 : v * 32) : v;
  int32_t f = x->f_now, g = x->g_now, df = (f1 - f) / SUB, dg = (g1 - g) / SUB, dc = x->dc, l1 = x->l1, l2 = x->l2;
  for (uint32_t i = 0; i < n; i++) {
    dc += s[i] - (dc >> 10);
    int32_t y = s[i] - (dc >> 10); /* 7 Hz */
    f += df, g += dg;
    l1 += ((y - l1) * (f >> 2)) >> 13;
    l2 += ((l1 - l2) * (f >> 2)) >> 13;
    y = (l2 * g) >> 15;
    l[i] += (y * gl) >> 15, r[i] += (y * gr) >> 15;
  }
  x->dc = dc, x->l1 = l1, x->l2 = l2;
  x->f_now = f1, x->g_now = g1;
}
