/* SPDX-License-Identifier: GPL-3.0-only */
/* the player, from PRISM 2.0: keys, arpeggiator, sequencer, and the tempo that wanders */
static int pat_note(int p, int i) { return store.pat[p][i] & 127; }
static void pat_set(int p, int i, int note) { store.pat[p][i] = (uint8_t)((store.pat[p][i] & 128) | note); }
static int pat_bits(int p, int at, int n) { /* a number in the top bits of n steps from at */
  int v = 0;
  for (int i = 0; i < n; i++) {
    v |= store.pat[p][at + i] >> 7 << i;
  }
  return v;
}
static void pat_set_bits(int p, int at, int n, int v) {
  for (int i = 0; i < n; i++) {
    store.pat[p][at + i] = (uint8_t)(pat_note(p, at + i) | (v >> i & 1) << 7);
  }
}
static int pat_dir(int p) {
  int d = pat_bits(p, 0, 3);
  return d < W_COUNT ? d : W_FWD;
}
static void pat_set_dir(int p, int d) { pat_set_bits(p, 0, 3, d); }
static int pat_chance(int p) { /* 0..100 */
  int c = 100 - pat_bits(p, 3, 7);
  return c < 0 ? 100 : c;
}
static void pat_set_chance(int p, int c) { pat_set_bits(p, 3, 7, 100 - c); }
static int pat_rot(int p) { return pat_bits(p, 10, 4) % seq_len(store.patlen[p]); }
static void pat_set_rot(int p, int r) { pat_set_bits(p, 10, 4, r); }
static uint8_t rec_on; /* step recording */

static volatile uint8_t root = 60, vel = 100, gate;
static volatile uint32_t trig;    /* loop(): +1 on every new note */

/* audio() plays the notes: the keys straight, or through the arpeggiator or the sequencer. What sounds: */
static volatile uint8_t snd_note[4], snd_on[4]; /* audio(): each voice's note and gate */
static volatile int8_t seq_pos = -1;   /* audio(): the step playing, -1 stopped */
static volatile uint8_t seq_skip;      /* audio(): CHANCE left it out */
static volatile uint16_t seq_miss;     /* audio(): the steps CHANCE left out when they last came, a bit each */
static volatile uint8_t seq_rat = 1;   /* audio(): RATCHET, this step struck so often */
static volatile int8_t seq_oct;        /* audio(): OCTAVE, -1, 0, 1 */
static volatile uint8_t seq_play;      /* audio(): the sequencer runs */
static volatile uint8_t pat_now;       /* audio(): the pattern playing (and shown) */
static volatile uint8_t pat_next;      /* loop(): the pattern asked for: now when stopped, at the end of the
                                        * pattern playing when it runs */
static volatile uint8_t seq_len_now = STEPS, seq_rot_now; /* audio(): LENGTH and ROTATE of this round, their pins on them */
static int pat_len(int p) { return seq_play && p == pat_now ? seq_len_now : seq_len(store.patlen[p]); }
static int pat_at(int p, int i) { /* the step at place i, ROTATE in it (recording shows them as they are) */
  int len = pat_len(p);
  return rec_on || i >= len ? i : (i + (seq_play && p == pat_now ? seq_rot_now : pat_rot(p))) % len;
}
static volatile uint8_t beat_led;      /* audio(): the first 6 ticks of each beat */
/* ================================================================ the player: keys, arpeggiator, sequencer
 * It runs in audio(), at the start of each 16-frame block: the clock's ticks fall on the block they belong to.
 * From loop(): the stack of held notes (stack, nstack), root / gate / trig (MONO) and a queue of note events
 * (POLY). */

static volatile uint8_t stack[16]; /* loop(): the notes held, in the order they were pressed */
static volatile int nstack;
/* loop(): what the arpeggiator plays: the notes held, or with LATCH the notes latched (they play on after the
 * keys are let go; a new chord after letting go of all replaces them, a key added while others are held joins) */
static volatile uint8_t arp_set[16];
static volatile int arp_n_set;
#define ARP_ON 1    /* store.arp_on: bit 0 the arpeggiator, */
#define ARP_LATCH 2 /*               bit 1 its LATCH */
#define EVQ 32
static volatile uint32_t evq[EVQ]; /* loop() -> audio(): note | velocity << 8 | on << 16 */
static volatile uint32_t evq_w, evq_r;
static uint8_t arp_list[16 * 4];
static int arp_n, arp_i, arp_running;
static int tick_cnt, beat_cnt, seq_i; /* seq_i: the steps played since the pattern began */
/* ---- TEMPO RANGE: with BY at WALK the tempo goes from place to place between LOW and HIGH, TEMPO in the middle, each a
 * little way from the last and EVERY long on the way */
enum { TB_OFF, TB_WALK, TB_COUNT };
static const char *const TBNAME[TB_COUNT] = {"OFF", "WALK"};
#define AEVERYS 6
static const uint8_t AEVERY[AEVERYS] = {1, 2, 4, 8, 16, 32}; /* beats */
static const char *const AENAME[AEVERYS] = {"1BEAT", "2BEAT", "1BAR", "2BAR", "4BAR", "8BAR"};
#define THIST 29
static int32_t tp_pos, tp_from, tp_to; /* audio(): the place, -63 LOW .. 0 TEMPO .. 63 HIGH, Q8; where it set out, where to */
static int32_t tp_done, tp_len;        /* ticks on the way, of */
static uint32_t tp_ticks;
static volatile uint16_t tp_hist[THIST]; /* BPM * 100 at the last beats */
static volatile uint32_t tp_w;
static int range_by(void) { return store.rng[2] & 15; }
static int range_every(void) { return store.rng[2] >> 4 ^ 2; }
static int range_goes(void) { return range_by() && store.seq[3] < 64; }
static int range_lo(void) { return clamp(seq_bpm(store.seq[0]) - (store.rng[0] ^ 10), 40, 240); }
static int range_hi(void) { return clamp(seq_bpm(store.seq[0]) + (store.rng[1] ^ 10), 40, 240); }
static uint32_t range_bpm(void) { /* BPM * 100 */
  int t = seq_bpm(store.seq[0]);
  return (uint32_t)(t * 100 + tp_pos * ((tp_pos < 0 ? t - range_lo() : range_hi() - t) * 100) / (63 << 8));
}
static int bpm_now(void) { return range_goes() ? (int)(clock_bpm() + 50) / 100 : seq_bpm(store.seq[0]); }
static void tempo_home(void) { tp_pos = tp_from = tp_to = tp_done = tp_len = 0, tp_ticks = 0, tp_w = 0; } /* from TEMPO */
static void tempo_tick(void) { /* audio(), 24 a beat; the clock has it from the next block */
  if (!range_goes()) {
    tempo_home();
    return;
  }
  if (tp_done >= tp_len) {
    int to = tp_to / 256 + (int)(random32() % 65u) - 32;
    tp_from = tp_pos, tp_to = (to > 63 ? 126 - to : to < -63 ? -126 - to : to) * 256;
    tp_done = 0, tp_len = 24 * AEVERY[range_every()];
  }
  if (tp_ticks++ % 24 == 0) {
    tp_hist[tp_w % THIST] = (uint16_t)clock_bpm();
    tp_w = tp_w + 1;
  }
  tp_done++;
  tp_pos = tp_from + (tp_to - tp_from) * tp_done / tp_len;
  clock_tempo(range_bpm());
}

static int seq_at = -1; /* the step played last, -1 none yet: WALK goes on from it */
static int transpose; /* the sequencer's, from the key held (C4 = none) */
static uint32_t step_frames, gate_frames, last_step_len;
static uint8_t pan_sync; /* PLAY: PAN starts again too */
static int step_v = -1; /* the voice the arpeggiator's or sequencer's step plays on */

static int is_poly(void) { return patch.poly; }
/* POLY: the voice for a new note: the one with this note, else one at rest, else the oldest released, else the
 * oldest */
static int alloc_voice(int note) {
  int best = -1;
  for (int v = 0; v < VOICES; v++) {
    if (vo[v].stage && vo[v].root == note) {
      return v;
    }
  }
  for (int v = 0; v < VOICES; v++) {
    if (!vo[v].stage) {
      return v;
    }
  }
  for (int v = 0; v < VOICES; v++) {
    if (!vo[v].gate && (best < 0 || vo[v].age < vo[best].age)) {
      best = v;
    }
  }
  if (best >= 0) {
    return best;
  }
  best = 0;
  for (int v = 1; v < VOICES; v++) {
    if (vo[v].age < vo[best].age) {
      best = v;
    }
  }
  return best;
}

static void release_note(int note) {
  for (int v = 0; v < VOICES; v++) {
    if (vo[v].gate && vo[v].root == note) {
      vo[v].gate = 0;
    }
  }
}

static void all_off(void) {
  for (int v = 0; v < VOICES; v++) {
    vo[v].gate = 0;
  }
  step_v = -1;
}

/* a step of the arpeggiator or the sequencer: its gate length from the last step's, or the tempo */
static void step_start(int ticks) {
  uint32_t len = step_frames; /* the frames since the last step (none before the first: last_step_len 0) */
  if (!last_step_len || !len || len > 4u * 44100u) {
    uint32_t bpm = clock_bpm();
    len = bpm ? (uint32_t)ticks * 11025000u / bpm : 5512u; /* 44100 * 60 * 100 / 24 */
  }
  last_step_len = len;
  step_frames = 0;
  int g = gate_q8(seq_play ? with_pins(C_SG, store.seq[2], 127, 0, 127) : store.arp[3]);
  gate_frames = g >= 256 ? 0xFFFFFFFFu : (len * (uint32_t)g) >> 8;
}

static void step_note(int note) { /* MONO: voice 0 again. POLY: a voice each step, the last one let go */
  if (is_poly()) {
    if (step_v >= 0) {
      vo[step_v].gate = 0;
    }
    step_v = alloc_voice(note);
  } else {
    step_v = 0;
  }
  start_voice(step_v, note, vel);
}

static void step_rest(void) {
  if (step_v >= 0) {
    vo[step_v].gate = 0;
  }
}

static void arp_step(void) {
  int n = arp_n_set, mode = arp_mode(store.arp[0]), oct = arp_oct(store.arp[2]);
  uint8_t held[16];
  n = n > 16 ? 16 : n;
  for (int i = 0; i < n; i++) {
    held[i] = arp_set[i];
  }
  if (mode != A_ORDER) { /* lowest first */
    for (int i = 1; i < n; i++) {
      uint8_t v = held[i];
      int j = i - 1;
      for (; j >= 0 && held[j] > v; j--) {
        held[j + 1] = held[j];
      }
      held[j + 1] = v;
    }
  }
  arp_n = 0;
  for (int o = 0; o < oct; o++) {
    for (int i = 0; i < n; i++) {
      int v = held[i] + 12 * o;
      if (v <= 127) {
        arp_list[arp_n++] = (uint8_t)v;
      }
    }
  }
  if (!arp_n) {
    return;
  }
  int idx;
  if (mode == A_RAND) {
    idx = (int)(random32() % (uint32_t)arp_n);
  } else if (mode == A_UPDN && arp_n > 1) {
    int period = 2 * arp_n - 2, p = arp_i % period;
    idx = p < arp_n ? p : period - p;
  } else {
    idx = arp_i % arp_n;
    if (mode == A_DOWN) {
      idx = arp_n - 1 - idx;
    }
  }
  arp_i++;
  step_start(RATE_TICKS[arp_rate(store.arp[1])]);
  step_note(arp_list[idx]);
}

static int seq_note;
static void seq_step(void) {
  int len = gin[C_LE] && seq_i ? seq_len_now : seq_len(store.patlen[pat_now]), dir = pat_dir(pat_now);
  if (seq_i >= (dir == W_PING && len > 1 ? 2 * len - 2 : len)) { /* the end of the pattern (PING: there and back; RAND,
                                                                  * WALK: as many steps): the next one, if asked for */
    seq_i = 0;
    if (pat_now != pat_next) {
      pat_now = pat_next;
      seq_at = -1, seq_miss = 0;
      dir = pat_dir(pat_now);
    }
  }
  if (!seq_i) { /* a round begins: LENGTH and ROTATE take their pins' word now, and keep it to the end */
    len = with_pins(C_LE, seq_len(store.patlen[pat_now]), STEPS, 1, STEPS);
  }
  seq_len_now = (uint8_t)len;
  if (!seq_i || !gin[C_RO]) {
    int r = pat_rot(pat_now) + ((gmd[C_RO] * 8 + 16384) >> 15);
    seq_rot_now = (uint8_t)((r % len + len) % len);
  }
  int at = seq_i % len;
  if (dir == W_REV) {
    at = len - 1 - at;
  } else if (dir == W_PING) {
    at = seq_i < len ? seq_i : 2 * len - 2 - seq_i;
  } else if (dir == W_WALK) { /* on 1/2, the same 1/4, back 1/4 */
    uint32_t r = random32() >> 30;
    at = seq_at < 0 ? 0 : (seq_at + (r > 1 ? 1 : r ? 0 : len - 1)) % len;
  }
  int dis = with_pins(C_RA, store.dis[pat_now], 100, 0, 100);
  if (dis && (int)(random32() % 100u) < dis) { /* RAND: any step */
    at = (int)(random32() % (uint32_t)len);
  }
  seq_at = at;
  int step = pat_at(pat_now, at), note = pat_note(pat_now, step), chance = with_pins(C_CH, pat_chance(pat_now), 100, 0, 100);
  seq_skip = note && chance < 100 && (int)(random32() % 100u) >= chance; /* not this time */
  seq_miss = (uint16_t)((seq_miss & ~(1u << step)) | (uint32_t)seq_skip << step);
  ghost_hit |= seq_skip;
  int o[2] = {with_pins(C_RC, store.orn[pat_now][0], 100, 0, 100), with_pins(C_OC, store.orn[pat_now][1], 100, 0, 100)};
  note = seq_skip ? 0 : note;
  seq_rat = note && o[0] && (int)(random32() % 100u) < o[0] ? (uint8_t)(2 + (random32() >> 31)) : 1; /* twice, or three times */
  seq_oct = note && o[1] && (int)(random32() % 100u) < o[1] ? (random32() >> 31 ? 1 : -1) : 0;
  seq_note = note ? note + transpose + 12 * seq_oct : 0;
  seq_pos = (int8_t)at;
  step_start(6 / seq_rat);
  if (note) {
    step_note(seq_note);
  } else {
    step_rest(); /* a rest */
  }
  seq_i++;
}

/* the start of a 16-frame block: the keys, then the clock's events that fall in it, then the gates */
static void player(uint32_t base, uint32_t n, const clock_event_t *ev, int nev) {
  static uint32_t last_trig;
  static int last_mode = -1;
  int held = nstack, new_key = trig != last_trig, poly = is_poly();
  last_trig = trig;
  int arp_act = (store.arp_on & ARP_ON) && !seq_play;
  int mode = seq_play ? 3 : arp_act ? 2 : poly; /* 0 MONO keys, 1 POLY keys, 2 arpeggiator, 3 sequencer */
  int sig = mode | poly << 2;
  if (sig != last_mode) { /* a change of how notes are played (or of MONO / POLY): let go of everything */
    all_off();
    arp_running = 0;
  }
  last_mode = sig;

  /* the POLY queue: drained in every mode, played only by the POLY keys */
  while (evq_r != evq_w) {
    uint32_t e = evq[evq_r % EVQ];
    evq_r = evq_r + 1;
    if (mode != 1) {
      continue;
    }
    int note = (int)(e & 127), velocity = (int)((e >> 8) & 127);
    if (e >> 16) {
      start_voice(alloc_voice(note), note, velocity);
    } else {
      release_note(note);
    }
  }

  if (mode == 0) { /* MONO keys: voice 0, last note wins, legato back to a note still held */
    if (new_key && gate) {
      start_voice(0, root, vel);
    } else {
      vo[0].root = root;
      vo[0].gate = gate;
    }
  } else if (mode == 2) {
    held = arp_n_set; /* the keys held, or with LATCH the notes latched */
    if (held && !arp_running) { /* the first key: a step now, the clock takes it from here */
      arp_running = 1;
      tick_cnt = 0;
      arp_i = 0;
      last_step_len = 0;
      arp_step();
    } else if (!held && arp_running) {
      arp_running = 0;
      step_rest();
    }
  }
  if (seq_play && held) {
    transpose = stack[held - 1] - 60;
  }
  if (!seq_play) {
    pat_now = pat_next;
  }
  for (int e = 0; e < nev; e++) {
    if (ev[e].at < base || ev[e].at >= base + n) {
      continue;
    }
    switch (ev[e].what) {
      case CLOCK_START:
        all_off();
        seq_play = 1, seq_i = 0, seq_at = -1, seq_miss = 0, pan_sync = 1, last_step_len = 0;
        tick_cnt = beat_cnt = -1; /* (a tick comes with the start, or right after it: the first of the step's six) */
        pat_now = pat_next;
        tempo_home();
        transpose = held ? stack[held - 1] - 60 : 0; /* a start: the key held now, else none */
        last_mode = 3 | poly << 2; /* (the sequencer from here: no letting go again next block) */
        seq_step();
        break;
      case CLOCK_CONTINUE:
        seq_play = 1, tick_cnt = -1;
        break;
      case CLOCK_STOP:
        if (seq_play) {
          seq_play = 0;
          all_off();
        }
        seq_pos = -1;
        break;
      case CLOCK_TICK:
        rnd_tick++; /* RANDOM's CLOCK counts them */
        beat_cnt = (beat_cnt + 1) % 24;
        tempo_tick();
        if (seq_play) {
          if (++tick_cnt >= 6) {
            tick_cnt = 0;
            seq_step();
          } else if (seq_rat > 1 && tick_cnt > 0 && tick_cnt % (6 / seq_rat) == 0) { /* RATCHET: again */
            step_start(6 / seq_rat);
            step_note(seq_note);
          }
        } else if (arp_running) {
          if (++tick_cnt >= RATE_TICKS[arp_rate(store.arp[1])]) {
            tick_cnt = 0;
            arp_step();
          }
        }
        break;
      default:
        break;
    }
  }
  beat_led = beat_cnt < 6;
  step_frames += n;
  if ((seq_play || arp_running) && step_v >= 0 && vo[step_v].gate && step_frames >= gate_frames) {
    vo[step_v].gate = 0; /* the step's gate is over */
  }
  for (int v = 0; v < VOICES; v++) {
    if (!vo[v].gate && vo[v].stage && vo[v].stage < 4) {
      vo[v].stage = 4;
    }
    snd_note[v] = vo[v].root;
    snd_on[v] = vo[v].gate;
  }
}

