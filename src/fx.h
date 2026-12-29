/* SPDX-License-Identifier: GPL-3.0-only */
/* ================================================================ the effect
 * One at a time, after DRIVE and before the output's limiter and soft clip. DELAY: mono, a note's length at the tempo,
 * its repeats a little darker each time. REVERB: at 22.05 kHz, eight combs and four all-passes a side, after a
 * pre-delay. SHIMMER: the same, and its tail comes back in an octave up. These add to the sound; the light ones take
 * its place as far as MIX says (CRUSH all of it, the others up to half, where they are deepest), left and right
 * apart. CRUSH: fewer bits, a lower rate. PHASER: four all-passes a side. CHORUS: two moving copies a side. FLANGER:
 * one, close by, fed back. PAN: from side to side in time with the tempo, from a swing to a switch (SHAPE). TAPE adds,
 * as DELAY does: its length wavers, each repeat is darker and rounder, and a new TIME winds there, pitch and all.
 * They share one buffer: TYPE turned, the effect fades out, the buffer is emptied a piece at
 * a time, and the new one fades in. */
#define FXM 48000 /* 1.09 s for DELAY; the reverb needs 26 k of it */
static int16_t fxm[FXM] POOL;
static const uint16_t COMB[8] = {558, 594, 639, 678, 711, 746, 779, 809}, ALLP[4] = {278, 221, 171, 113};
#define RV_WIDE 23     /* the right side's lines are this much longer */
#define PRE_AT 16384  /* the pre-delay's ring, 8192 long (0.37 s at 22.05 kHz) */
#define OCT_AT 24576  /* SHIMMER's octave: 2048 */
static uint16_t cb_at[2][8], cb_n[2][8], ap_at[2][4], ap_n[2][4]; /* where each line starts, how long */
static uint16_t cb_i[2][8], ap_i[2][4];
static int32_t cb_lp[2][8];
static int fx_cur;            /* audio(): the effect running */
static int32_t fx_gain;       /* 0..32768: fading in or out */
static uint32_t fx_wipe = FXM; /* the next sample to empty; FXM: done */
static uint32_t fx_w;         /* DELAY: where it writes */
static uint32_t dl_now, dl_next, dl_x; /* DELAY's length, the one it goes to, and how far across (1024: there) */
static int32_t dl_lp, fx_k1, fx_k2, fx_mix; /* the knobs, worked out once a call; the mix glides */
static uint32_t rv_w, oct_i;
static int32_t rv_in, rv_l, rv_r, rv_pl, rv_pr, oct_dc, oct_in;
static uint8_t rv_odd;
static uint32_t fx_still;        /* frames since the effect was last heard */
static volatile uint8_t fx_idle = 1; /* audio(): nothing of it sounds (saving stalls the sound) */

static inline int32_t sat16(int32_t v) { return v < -32767 ? -32767 : v > 32767 ? 32767 : v; }

/* the light ones: an LFO, the right side a quarter behind; what it moves goes in a straight line across a block */
#define MDL 2048 /* CHORUS, FLANGER: a line a side (46 ms) */
static uint32_t md_ph, cr_ph;
static int32_t md_v[2][2], md_step[2][2]; /* CHORUS, FLANGER: the delays, Q16 samples; PHASER: the coefficient, Q15 << 12 */
static int32_t md_fb[2], ph_z[2][5], cr_y[2];
static uint8_t md_new;
static uint32_t tp_d, tp_wow, tp_flut; /* TAPE: its length now, Q16; the waver */
static int32_t tp_dv, tp_hp;
static int32_t rv_d = -1;     /* REVERB: the pre-delay now */
static int fx_knob(const patch_t *P, int k) { return with_pins(C_X1 + k - 1, P->fx[k], 127, 0, 127); }

static uint32_t fx_rate(int v) { return pitch_inc(7 * 256 + 195 + v * 39 * 256 / 64, 65536) >> 8; } /* 0.05 .. 4.3 Hz */
static uint32_t cr_rate(int v) { /* CRUSH's RATE over 44.1 kHz, Q16: all of it down to 1 kHz */
  uint32_t o = (uint32_t)v * 11; /* octaves down, Q8 */
  return (65536u * (512 - (o & 255)) / 512) >> (o >> 8);
}

static void md_block(const patch_t *P, uint32_t n) {
  int a = fx_knob(P, 1), b = fx_knob(P, 2);
  if (fx_cur == F_CRUSH) {
    fx_k1 = 16 - fx_bits(a), fx_k2 = (int32_t)cr_rate(b);
    return;
  }
  if (fx_cur == F_PAN) {
    uint32_t bpm = clock_bpm();
    if (pan_sync) {
      md_ph = 0;
    }
    pan_sync = 0;
    md_ph += 0xFFFFFFFFu / (PR_TICKS[pan_rate(a)] * 11025000u / (bpm ? bpm : 12000u)) * n;
    int32_t at = (clamp(sine(md_ph) * (16 + b) / 16, -32767, 32767) + 32767) / 2; /* 0 left .. 32767 right */
    for (int c = 0; c < 2; c++) { /* as loud all the way, a little up to make up for the side that is missing */
      int32_t g = (int32_t)(((int64_t)sine((uint32_t)(c ? at : 32767 - at) << 15) * 39000) >> 15);
      md_v[c][0] = md_new ? g << 12 : md_v[c][0];
      md_step[c][0] = ((g << 12) - md_v[c][0]) / (int32_t)n;
    }
    md_new = 0;
    return;
  }
  uint32_t inc = fx_rate(a);
  md_ph += inc * n;
  int32_t slow = (int32_t)(((uint64_t)inc * 44100) >> 24); /* Hz, Q8 */
  int32_t deep = (fx_cur == F_CHORUS ? 220 * 128 * b / (128 + slow) : 220 * 256 / (256 + slow)) * 32; /* the faster, the less */
  int32_t fb = fx_cur == F_FLANGER ? b * 232 : b * 193; /* the feedback, up to 90 %, 75 % */
  fx_k1 = md_new ? fb : fx_k1 + (fb - fx_k1) / 32; /* (a knob turned: there in some 12 ms) */
  fx_k2 = md_new ? deep : fx_k2 + (deep - fx_k2) / 32;
  deep = fx_k2 / 32;
  for (int c = 0; c < 2; c++) {
    uint32_t ph = md_ph - (c ? 0x40000000u : 0);
    int32_t to[2] = {0, 0}, u = sine(ph);
    if (fx_cur == F_PHASER) { /* its middle 200 Hz .. 3.2 kHz: the all-passes' coefficient, (1 - tan) / (1 + tan) */
      int32_t w = (int32_t)(((uint64_t)pitch_inc(79 * 256 + ((u * 24) >> 7), 65536) * 205887u) >> 33);
      w += (int32_t)(((int64_t)w * w >> 15) * w >> 15) / 3;
      to[0] = (int32_t)(((int64_t)(32768 - w) << 15) / (32768 + w)) << 12;
    } else if (fx_cur == F_CHORUS) { /* round 14 and 20 ms, against each other */
      int32_t d = (int32_t)(((int64_t)u * deep) >> 6); /* (deep: samples x 127) */
      to[0] = (617 << 16) + d, to[1] = (882 << 16) - d;
    } else { /* 0.3 ms and up to 5 ms more */
      to[0] = (13 << 16) + (u + 32768) * deep;
    }
    for (int t = 0; t < 2; t++) {
      if (md_new) {
        md_v[c][t] = to[t];
      }
      md_step[c][t] = (to[t] - md_v[c][t]) / (int32_t)n;
    }
  }
  md_new = 0;
}

static inline int32_t md_tap(int c, int t) { /* a moving copy */
  const int16_t *ln = &fxm[c * MDL];
  uint32_t at = fx_w - ((uint32_t)md_v[c][t] >> 16);
  int32_t a = ln[at & (MDL - 1)], z = ln[(at - 1) & (MDL - 1)];
  md_v[c][t] += md_step[c][t];
  return 2 * (a + (((z - a) * ((md_v[c][t] & 0xFFFF) >> 2)) >> 14));
}

/* one frame of a light one: the sound in (+-49151 a side), what changes in it out */
static inline void md_run(const int32_t *in, int32_t *w) {
  int hold = 1;
  if (fx_cur == F_CRUSH) {
    cr_ph += (uint32_t)fx_k2;
    hold = cr_ph < 65536;
    cr_ph &= 65535;
  }
  for (int c = 0; c < 2; c++) {
    int32_t x = in[c], y;
    if (fx_cur == F_CRUSH) {
      if (!hold) {
        cr_y[c] = ((x + (1 << fx_k1 >> 1)) >> fx_k1) << fx_k1;
      }
      w[c] = cr_y[c] - x;
      continue;
    }
    if (fx_cur == F_PAN) {
      w[c] = (int32_t)(((int64_t)x * (md_v[c][0] >> 12)) >> 15) - x;
      md_v[c][0] += md_step[c][0];
      continue;
    }
    int32_t v = x - (int32_t)(((int64_t)x * fx_k1) >> 16) + (int32_t)(((int64_t)md_fb[c] * fx_k1) >> 15);
    if (fx_cur == F_PHASER) {
      int32_t a = md_v[c][0] >> 12, *z = ph_z[c];
      md_v[c][0] += md_step[c][0];
      y = clamp(v, -(1 << 18), 1 << 18);
      for (int k = 0; k < 4; k++) {
        int32_t o = z[k] + (int32_t)(((int64_t)a * (z[k + 1] - y) + 16384) >> 15);
        z[k] = y, y = o;
      }
      z[4] = y;
      md_fb[c] = y > 2 ? y - 2 : y < -2 ? y + 2 : 0; /* (or a few units of DC could stay in it for ever) */
    } else if (fx_cur == F_FLANGER) {
      y = md_tap(c, 0);
      md_fb[c] = y;
      fxm[c * MDL + (fx_w & (MDL - 1))] = (int16_t)sat16(v * (fx_gain >> 3) / 4096 / 2);
    } else {
      y = (md_tap(c, 0) + md_tap(c, 1)) * 3 / 4;
      fxm[c * MDL + (fx_w & (MDL - 1))] = (int16_t)sat16(x * (fx_gain >> 3) / 4096 / 2);
    }
    w[c] = (y * 11 - x * 5) / 16; /* half and half, both at 0.7: about as loud as before */
  }
  fx_w++;
}

static void fx_layout(void) { /* setup(): the reverb's lines, one after the other */
  uint32_t at = 0;
  for (int c = 0; c < 2; c++) {
    for (int k = 0; k < 8; k++) {
      cb_at[c][k] = (uint16_t)at, cb_n[c][k] = (uint16_t)(COMB[k] + c * RV_WIDE), at += cb_n[c][k];
    }
    for (int k = 0; k < 4; k++) {
      ap_at[c][k] = (uint16_t)at, ap_n[c][k] = (uint16_t)(ALLP[k] + c * RV_WIDE), at += ap_n[c][k];
    }
  } /* 13,632 in all: below PRE_AT */
}

static void fx_block(const patch_t *P, uint32_t n) { /* the knobs, the changes of TYPE; n frames (up to 16) */
  int want = fx_type(P->fx[0]);
  if (want != fx_cur) {
    if (fx_gain > 0 && fx_cur != F_OFF) {
      md_step[0][0] = md_step[0][1] = md_step[1][0] = md_step[1][1] = tp_dv = 0;
      return; /* fading out (fx_run) */
    }
    if (fx_wipe >= FXM && want != F_OFF) {
      fx_wipe = 0;
    }
    fx_cur = want, fx_gain = 0;
    fx_w = rv_w = oct_i = 0, dl_now = 0, dl_x = 1024;
    dl_lp = rv_in = rv_l = rv_r = rv_pl = rv_pr = oct_dc = oct_in = 0;
    rv_d = -1, tp_d = 0, tp_dv = tp_hp = 0;
    md_new = 1, md_ph = 0, cr_ph = 65535, fx_k1 = fx_k2 = 0;
    for (int c = 0; c < 2; c++) {
      md_fb[c] = cr_y[c] = 0;
      for (int k = 0; k < 5; k++) {
        ph_z[c][k] = 0;
      }
      for (int k = 0; k < 2; k++) {
        md_v[c][k] = 64 << 16, md_step[c][k] = 0;
      }
      for (int k = 0; k < 8; k++) {
        cb_i[c][k] = 0, cb_lp[c][k] = 0;
      }
      for (int k = 0; k < 4; k++) {
        ap_i[c][k] = 0;
      }
    }
  }
  if (fx_cur == F_OFF) {
    return;
  }
  if (fx_wipe < FXM) { /* 64 a frame: all of it in 17 ms */
    uint32_t e = fx_wipe + n * 64u;
    e = e > FXM ? FXM : e;
    for (; fx_wipe < e; fx_wipe++) {
      fxm[fx_wipe] = 0;
    }
    if (fx_wipe < FXM) {
      return;
    }
  }
  if (fx_light(fx_cur)) {
    md_block(P, n);
    return;
  }
  int a = fx_knob(P, 1), b = fx_knob(P, 2);
  if (fx_cur == F_DELAY || fx_cur == F_TAPE) {
    uint32_t bpm = clock_bpm();
    uint32_t len = (uint32_t)DT_TICKS[fx_dtime(a)] * 11025000u / (bpm ? bpm : 12000u); /* 44100 * 60 * 100 / 24 */
    uint32_t most = range_goes() ? (uint32_t)DT_TICKS[fx_dtime(a)] * 110250u / (uint32_t)range_lo() : len;
    while (most > FXM - 100) { /* longer than the buffer (at LOW, so that a tempo that wanders doesn't change it) */
      most >>= 1, len >>= 1;   /* half of it is still in time */
    }
    len = len < 64 ? 64 : len;
    if (fx_cur == F_TAPE) {
      if (!tp_d) {
        tp_d = len << 16;
      }
      /* what is left in some 0.2 s, at half or one and a half times the speed at most */
      tp_dv = (int32_t)(((int64_t)len * 65536 - (int64_t)tp_d) / 8192);
      tp_dv = tp_dv > 32768 ? 32768 : tp_dv < -32768 ? -32768 : tp_dv;
      tp_wow += 58434u * n, tp_flut += 604000u * n; /* 0.6 Hz, 6.2 Hz */
      int32_t to = sine(tp_wow) * 94 + sine(tp_flut) * 4; /* 47 and 2 samples: 7 and 3 cents */
      md_v[0][0] = md_new ? to : md_v[0][0], md_new = 0;
      md_step[0][0] = (to - md_v[0][0]) / (int32_t)n;
      fx_k1 = b * 245; /* up to 95 % */
      return;
    }
    if (!dl_now) {
      dl_now = dl_next = len, dl_x = 1024;
    } else if (dl_x >= 1024) {
      uint32_t d = len > dl_now ? len - dl_now : dl_now - len;
      if (d > dl_now >> 8) { /* (a clock coming in wavers a little: that is not a new length) */
        dl_next = len, dl_x = 0;
      }
    }
    fx_k1 = b * 240; /* up to 93 % */
  } else {
    fx_k1 = 24000 + b * 62; /* the combs' feedback: ~0.7 s .. ~6 s */
    fx_k2 = fx_cur == F_SHIMMER ? ((18800 - b * b * 9 / 16) * a) >> 7 : /* 2/3 of where it would run away, at any DECAY */
                                  a * 64;
    fx_k2 = fx_k2 > 32000 ? 32000 : fx_k2;
  }
}

static void rv_step(int32_t in, int32_t *out) { /* 22.05 kHz */
  for (int c = 0; c < 2; c++) {
    int32_t sum = 0;
    for (int k = 0; k < 8; k++) {
      uint32_t i = cb_i[c][k];
      int16_t *p = &fxm[cb_at[c][k] + i];
      int32_t y = *p, lp = cb_lp[c][k];
      sum += y;
      lp += ((y - lp) * 24000) / 32768;
      cb_lp[c][k] = lp;
      *p = (int16_t)sat16(in + lp * fx_k1 / 32768);
      cb_i[c][k] = (uint16_t)(i + 1 >= cb_n[c][k] ? 0 : i + 1);
    }
    sum /= 4;
    for (int k = 0; k < 4; k++) {
      uint32_t i = ap_i[c][k];
      int16_t *p = &fxm[ap_at[c][k] + i];
      int32_t y = *p;
      *p = (int16_t)sat16(sum + y / 2);
      sum = y - sum;
      ap_i[c][k] = (uint16_t)(i + 1 >= ap_n[c][k] ? 0 : i + 1);
    }
    out[c] = sum;
  }
}

static inline int32_t octave_up(int32_t in) { /* two heads at twice the speed, half the ring apart, faded across */
  int16_t *b = &fxm[OCT_AT];
  uint32_t w = rv_w & 2047;
  b[w] = (int16_t)sat16(in);
  oct_i = (oct_i + 1) & 2047;
  int32_t g = oct_i < 1024 ? (int32_t)oct_i : 2048 - (int32_t)oct_i;
  int32_t a0 = b[(w + 1 + oct_i) & 2047], a1 = b[(w + 1 + oct_i + 1024) & 2047];
  return (a0 * g + a1 * (1024 - g)) / 1024;
}

/* one frame: the sound in (+-32767 a side; the light ones +-49151), what the effect adds to it out */
static inline void fx_run(int32_t l, int32_t r, int want, int mix, int32_t *add) {
  int32_t w[2];
  add[0] = add[1] = 0;
  if (fx_cur == F_OFF || fx_wipe < FXM) {
    return;
  }
  if (want != fx_cur) { /* TYPE turned: out in 12 ms */
    fx_gain = fx_gain < 64 ? 0 : fx_gain - 64;
  } else if (fx_gain < 32768) {
    fx_gain += 64;
  }
  int32_t to = mix - fx_mix, go = 16; /* (mix: Q8) */
  fx_mix += to > go ? go : to < -go ? -go : to;
  int32_t m = (l + r) / 2 * (fx_gain >> 3) / 4096; /* a sound already on comes in softly too */
  if (fx_light(fx_cur)) {
    int32_t in[2] = {l, r};
    md_run(in, w);
  } else if (fx_cur == F_TAPE) {
    uint32_t d = tp_d + (uint32_t)md_v[0][0], at = d >> 16;
    at = fx_w >= at ? fx_w - at : fx_w + FXM - at;
    int32_t y = fxm[at], z = fxm[at ? at - 1 : FXM - 1];
    y += ((z - y) * (int32_t)((d & 0xFFFF) >> 2)) >> 14;
    tp_d += (uint32_t)tp_dv, md_v[0][0] += md_step[0][0];
    dl_lp += ((y - dl_lp) * 13000) / 32768; /* the highs go, 3.5 kHz, and the lowest lows, 110 Hz */
    tp_hp += (dl_lp * 256 - tp_hp) / 64;
    y = dl_lp - tp_hp / 256;
    int32_t v = clamp(m + (int32_t)(((int64_t)y * fx_k1) / 32768), -49151, 49151);
    fxm[fx_w] = (int16_t)sat16(v - (int32_t)(((((int64_t)v * v >> 15) * v) >> 15) * 4855 / 32768)); /* rounded off */
    fx_w = fx_w + 1 >= FXM ? 0 : fx_w + 1;
    w[0] = w[1] = y;
  } else if (fx_cur == F_DELAY) {
    uint32_t at = fx_w >= dl_now ? fx_w - dl_now : fx_w + FXM - dl_now;
    int32_t y = fxm[at];
    if (dl_x < 1024) { /* to a new length: across, no jump in pitch */
      at = fx_w >= dl_next ? fx_w - dl_next : fx_w + FXM - dl_next;
      y += (fxm[at] - y) * (int32_t)dl_x / 1024;
      if (++dl_x >= 1024) {
        dl_now = dl_next;
      }
    }
    dl_lp += ((y - dl_lp) * 20000) / 32768;
    fxm[fx_w] = (int16_t)sat16(m + dl_lp * fx_k1 / 32768);
    fx_w = fx_w + 1 >= FXM ? 0 : fx_w + 1;
    w[0] = w[1] = y;
  } else {
    if (rv_odd) {
      int32_t in = (rv_in + m) * 3 / 16, o[2];
      if (fx_cur == F_SHIMMER) {
        in = in / 2 + octave_up(oct_in) * (fx_k2 >> 1) / 16384;
      } else {
        fxm[PRE_AT + (rv_w & 8191)] = (int16_t)in;
        rv_d = rv_d < 0 ? fx_k2 : rv_d + (fx_k2 > rv_d) - (fx_k2 < rv_d); /* (it winds to a new one: no click) */
        in = fxm[PRE_AT + ((rv_w - (uint32_t)rv_d) & 8191)];
      }
      rv_w++;
      rv_step(in, o);
      rv_pl = rv_l, rv_pr = rv_r, rv_l = o[0], rv_r = o[1];
      int32_t t = sat16((o[0] + o[1]) / 4); /* what goes back up: no DC, or it would pile up */
      oct_dc += (t * 256 - oct_dc) / 64;
      oct_in = t - oct_dc / 256;
      w[0] = (rv_pl + rv_l) / 2, w[1] = (rv_pr + rv_r) / 2;
    } else {
      rv_in = m;
      w[0] = rv_l, w[1] = rv_r;
    }
    rv_odd ^= 1;
  }
  for (int c = 0; c < 2; c++) {
    int32_t v = (fx_light(fx_cur) ? clamp(w[c], -(1 << 18), 1 << 18) : sat16(w[c])) * (fx_gain >> 3) / 4096;
    if (v > 12 || v < -12) {
      fx_still = 0;
    }
    add[c] = v * (fx_mix >> 3) / 4096;
  }
}
