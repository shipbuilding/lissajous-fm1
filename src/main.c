/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 oasi instruments
 * LISSAJOUS: a complex oscillator for the M-VAVE FM-1, made with foma; its player and its effects are PRISM 2.0's.
 *
 * Two oscillators, A and B, bend each other: FM, AM, TIMBRE (folded, or on to a saw or a square), either way, as many routes at
 * once as you plug in. B sounds, through a low-pass gate. Two functions of time and a source of chance move the rest.
 *
 *   keys / MIDI in   both oscillators, their relation kept. A FREQ and B FREQ are what sounds, in Hz
 *   SELECT           where A goes in B: FM AM TIMBRE and all their sums
 *   ALGORITHM        where B goes in A
 *   PRESETS          the sound (on the SEQ page: the pattern)
 *   HOME             A FREQ  A>B  B>A  B FREQ   (SEL held: fine, and no rest at the simple ratios); again: SCOPE, the
 *                    same knobs; WAVE A, WAVE B: WAVE  TIMBRE  TO (FOLD FLD2 SAW SQU)  SKEW; GATE: MODE  RING  GATE  DEPTH of the pin in the corners
 *                    (SELECT: another one)
 *   ENV              FUNC 1: RISE  FALL  CURVE  MODE; again: FUNC 2; LOGIC: AMT 1  AMT 2  TRIG 2
 *   LFO              RANDOM: RATE  STEPS  SPREAD  CLOCK; again: RANDOMIZE: WHAT  AMOUNT  ROLL (back: the throw before, 0: as it was)
 *                    SEL + LFO: a throw for the page you are on
 *   EDIT             PINS: FROM  TO  PIN  DEPTH; again: the board's next face (SOUND MOD SHAPE SEQ FX), then all of it: FACE  PINS  ROLL  CLEAR
 *                    held + a knob: what moves that knob; PRESETS its DEPTH (0: out)
 *                    held + two keys: a pin in or out (the lower half: from, the upper: to, the last one: the next face)
 *   GLO              VOICES  GLIDE  DRIVE  HOLD; again: OUTPUT  SYNC; the tempo that wanders
 *   ARP SEQ FX PLAY REC SAVE OCT  as on PRISM. FX held + a key: white a sound, black a pattern, POLY, ARP, LATCH
 *   MIDI             CC 74 B's TIMBRE, CC 71 A>B; CC 1, channel pressure and velocity: rows on the pin board; bend +-2
 *
 * The chip has no FPU: everything is integers. */
#include "fm1.h"

#ifndef LOAD_METER
#define LOAD_METER 0
#endif

#include "tables.h"
#include "patch.h"

static volatile uint8_t modwh, after; /* loop(): MIDI CC 1 and channel pressure, 0..127 */
static volatile int32_t bend;         /* the wheel, -8192..8191 */
#include "voice.h"
#include "player.h"
#include "fx.h"
#include "draw.h"
#include "dice.h"
#include "screens.h"
#include "pages.h"

/* ================================================================ the sound */

static volatile uint8_t env_idle = 1; /* nothing sounds */
static volatile uint8_t hush, hushed; /* loop(): silence, please, the flash is written; audio(): so many blocks of it */
static void hush_block(int32_t *out, uint32_t frames) { /* down over one block, up over one */
  if (hush && hushed) {
    for (uint32_t i = 0; i < 2 * frames; i++) {
      out[i] = 0;
    }
    hushed += hushed < 255;
  } else if (hush || hushed) {
    for (uint32_t i = 0; i < 2 * frames; i++) {
      out[i] = (out[i] >> 4) * (int32_t)((hush ? frames - i / 2 : i / 2) * 4096u / frames) >> 8;
    }
    hushed = hush;
  }
}

static void random_block(const patch_t *P, uint32_t n) { /* FLUX, and when STEP and BELL are drawn again */
  static uint32_t ticks;
  uint32_t was = rnd_ph, every = P->rnd[3] == K_BEAT ? 24 : 6;
  int rate = clamp(P->rnd[0] + ((gmd[C_RT] * 127) >> 15), 0, 127);
  rnd_ph += rnd_rate(rate) * n;
  int turn = rnd_ph < was;
  if (turn) {
    rnd_from = rnd_to, rnd_to = rnd_q15();
  }
  int32_t e = (32768 - sine((rnd_ph >> 1) + 0x40000000u)) >> 1; /* eased from one value to the next */
  rnd_flux = rnd_from + (int32_t)(((int64_t)(rnd_to - rnd_from) * e) >> 15);
  if (P->rnd[3] == K_BEAT || P->rnd[3] == K_16TH) {
    uint32_t t = rnd_tick / every;
    rnd_new = t != ticks, ticks = t;
  } else {
    rnd_new = P->rnd[3] == K_RATE && turn;
  }
  static uint32_t frames;
  frames += n;
  if (frames >= 2594) {
    frames = 0;
    uint32_t w = rnd_hist_w;
    rnd_hist[0][w % RHIST] = (int8_t)(rnd_flux >> 9), rnd_hist[1][w % RHIST] = (int8_t)(vo[lead].step >> 9);
    rnd_hist[2][w % RHIST] = (int8_t)(vo[lead].bell >> 9);
    rnd_hist_w = (w + 1) % RHIST;
  }
}

static void audio_block(int32_t *out, uint32_t frames) {
  static const int32_t PAN[VOICES] = {-9000, 9000, -20000, 20000};
  const patch_t *P = &patch;
  const clock_event_t *ev;
  int nev = clock_events(&ev), poly = P->poly;
  int32_t drive = 256 + P->drive * 8;
  static int32_t lim = 32768;
  int modular = store.outmode == 1;
  int32_t ceiling = modular ? 32767 : 29000;

  for (uint32_t base = 0; base < frames; base += SUB) {
    uint32_t n = frames - base < SUB ? frames - base : SUB;
    player(base, n, ev, nev);
    random_block(P, n);
    int32_t fx_mixq = clamp(P->fx[3] * 256 + ((gmd[C_X3] * 127) >> 7), 0, 127 * 256);
    fx_block(P, n);
    int fx_want = fx_type(P->fx[0]);
    if (P->open && !poly && !vo[0].stage) { /* the gate stands open: it sounds by itself */
      vo[0].stage = 1, vo[0].fresh = 1, vo[0].root = vo[0].root ? vo[0].root : 60, lead = 0;
    }
    int32_t mixl[SUB] = {0}, mixr[SUB] = {0};
    int any = 0;
    if (!base) {
      gather(P);
    }
    for (int w = 0; w < VOICES; w++) {
      if (!vo[w].stage || !voice_control(P, w)) {
        continue;
      }
      int32_t g = poly ? 13000 : 19000, p = poly ? PAN[w] : 0;
      voice_run(P, w, n, (32768 - (p >> 1)) * (g >> 2) >> 13, (32768 + (p >> 1)) * (g >> 2) >> 13, mixl, mixr);
      any = 1;
    }
    ghost_run(P, seq_play);
    if (!any && !fx_cur) {
      continue;
    }
    for (uint32_t i = 0; i < n; i++) {
      int32_t x2[2] = {clamp((mixl[i] * drive) >> 8, -(1 << 19), 1 << 19), clamp((mixr[i] * drive) >> 8, -(1 << 19), 1 << 19)}, wet[2];
      if (fx_cur) {
        for (int c = 0; c < 2; c++) {
          int32_t v = clamp(x2[c], -49151, 49151), v3 = (int32_t)((((int64_t)v * v >> 15) * v) >> 15);
          wet[c] = fx_light(fx_cur) ? v : v - ((v3 * 4855) >> 15);
        }
        fx_run(wet[0], wet[1], fx_want, fx_mixq, wet);
        x2[0] += wet[0], x2[1] += wet[1];
      }
      if (modular) { /* +12 dB, a limiter over both sides */
        int32_t a0 = x2[0] < 0 ? -x2[0] : x2[0], a1 = x2[1] < 0 ? -x2[1] : x2[1];
        int32_t pk = (int32_t)(((int64_t)(a0 > a1 ? a0 : a1) * 4 * lim) >> 15);
        if (pk > 41000) {
          lim = (int32_t)(((uint32_t)lim * 41000u) / (uint32_t)pk);
        } else {
          lim += (32768 - lim) >> 11;
        }
        for (int c = 0; c < 2; c++) {
          x2[c] = (int32_t)(((int64_t)x2[c] * 4 * lim) >> 15);
        }
      }
      for (int c = 0; c < 2; c++) { /* soft clip */
        int32_t s = clamp(x2[c], -49151, 49151), s3 = (int32_t)((((int64_t)s * s >> 15) * s) >> 15);
        out[2 * (base + i) + (uint32_t)c] += ((s - ((s3 * 4855) >> 15)) * ceiling) >> 15;
      }
    }
  }
  int idle = 1;
  for (int w = 0; w < VOICES; w++) {
    idle &= vo[w].stage == 0;
  }
  env_idle = (uint8_t)idle;
  fx_still = fx_cur ? fx_still + frames : FXM + 1;
  fx_still = fx_still > 1u << 30 ? 1u << 30 : fx_still;
  fx_idle = fx_still > FXM;
  hush_block(out, frames);
}

#if LOAD_METER
void audio(int32_t *out, uint32_t frames) {
  uint32_t t = micros();
  audio_block(out, frames);
  t = micros() - t;
  if (t < 100000u) {
    load_now = t > load_now ? t : load_now - (load_now - t) / 64;
    load_max = t > load_max ? t : load_max;
  }
}
#else
void audio(int32_t *out, uint32_t frames) { audio_block(out, frames); }
#endif

/* ================================================================ notes */

static uint8_t latch_set[16], kept[16]; /* kept: with HOLD, the POLY notes let go that still sound */
static int latch_n, kept_n;

static int latching(void) { return (store.arp_on & (ARP_ON | ARP_LATCH)) == (ARP_ON | ARP_LATCH); }

static void arp_publish(void) {
  int n = latching() ? latch_n : nstack;
  for (int i = 0; i < n; i++) {
    arp_set[i] = latching() ? latch_set[i] : stack[i];
  }
  arp_n_set = n;
}
static void queue_note(int note, int velocity) { /* POLY; velocity 0: off */
  if (evq_w - evq_r < EVQ) {
    evq[evq_w % EVQ] = (uint32_t)note | (uint32_t)velocity << 8 | (velocity ? 1u << 16 : 0);
    evq_w = evq_w + 1;
  }
}
static void let_go(void) { /* HOLD: what it kept */
  for (int i = 0; i < kept_n; i++) {
    queue_note(kept[i], 0);
  }
  kept_n = 0;
  if (!nstack) {
    gate = 0;
  }
}

static void note_on(int note, int velocity) {
  if (latching()) { /* LATCH: after letting go of all, a new chord; else the note joins */
    if (!nstack) {
      latch_n = 0;
    }
    int there = 0;
    for (int i = 0; i < latch_n; i++) {
      there |= latch_set[i] == note;
    }
    if (!there && latch_n < 16) {
      latch_set[latch_n++] = (uint8_t)note;
    }
  }
  if (!nstack) {
    let_go();
  }
  int j = 0;
  for (int i = 0; i < nstack; i++) {
    if (stack[i] != note) {
      stack[j++] = stack[i];
    }
  }
  nstack = j;
  if (nstack == 16) {
    for (int i = 1; i < 16; i++) {
      stack[i - 1] = stack[i];
    }
    nstack--;
  }
  stack[nstack++] = (uint8_t)note;
  root = (uint8_t)note;
  vel = (uint8_t)clamp(velocity, 1, 127);
  gate = 1;
  trig = trig + 1;
  queue_note(note, vel);
  arp_publish();
}

static void note_off(int note) {
  int j = 0;
  for (int i = 0; i < nstack; i++) {
    if (stack[i] != note) {
      stack[j++] = stack[i];
    }
  }
  nstack = j;
  if (nstack) {
    root = stack[nstack - 1];
  } else if (!patch.hold) {
    gate = 0;
  }
  if (patch.hold && kept_n < 16) {
    kept[kept_n++] = (uint8_t)note;
  } else {
    queue_note(note, 0);
  }
  arp_publish();
}

/* ================================================================ setup / loop */

/* a wide knob: one a detent when turned slowly, up to 8 when turned fast; back to one as it turns round */
static int accel(int e, int32_t detents) {
  static uint32_t last[ENC_COUNT];
  static int8_t way[ENC_COUNT];
  uint32_t now = millis();
  int n = detents < 0 ? -detents : detents, w = detents < 0 ? -1 : 1;
  if (!detents) {
    return 0;
  }
  uint32_t dt = (now - last[e]) / (uint32_t)n;
  int by = w != way[e] ? 1 : dt < 35 ? 8 : dt < 90 ? 4 : dt < 220 ? 2 : 1;
  last[e] = now, way[e] = (int8_t)w;
  return detents * by;
}

/* A FREQ, B FREQ: a quarter tone a detent; a slow turn stops at a simple ratio, and two detents more go on. SEL: a cent */
static void turn_freq(int i, int32_t det, int fine) {
  static int8_t stuck;
  int32_t f = patch.freq[i], other = patch.freq[!i];
  if (fine) {
    stuck = 0;
    patch.freq[i] = (int16_t)clamp(f + det * 2, FREQ_LO, FREQ_HI);
    return;
  }
  int by = accel(i ? ENC_KNOB4 : ENC_KNOB1, det);
  int32_t to = f + by * 128;
  int slow = iabs(by) <= 2 * iabs(det);
  if (slow && ratio_at(patch.freq[0] - patch.freq[1]) >= 0) {
    stuck = (int8_t)(stuck + (det > 0 ? 1 : -1));
    if (iabs(stuck) < 3) {
      return;
    }
  }
  stuck = 0;
  if (slow) { /* the first one on the way */
    int32_t best = to;
    for (int r = 0; r < RATIOS; r++) {
      int32_t t = other + (i ? -RATIO[r].d : RATIO[r].d);
      if (det > 0 ? t > f && t <= best : t < f && t >= best) {
        best = t;
      }
    }
    to = best;
  }
  patch.freq[i] = (int16_t)clamp(to, FREQ_LO, FREQ_HI);
}

/* SELECT, ALGORITHM: the seven ways from A into B (B into A); the pins of that corner */
static const uint8_t WAYS[7] = {1, 2, 4, 3, 5, 6, 7}; /* FM AM TIMBRE and their sums */
static int turn_way(int from, int32_t det) {
  int8_t *p = &patch.pin[from][from == R_A ? C_BFM : C_AFM];
  int m = (p[0] != 0) | (p[1] != 0) << 1 | (p[2] != 0) << 2, at = -1;
  for (int i = 0; i < 7; i++) {
    at = WAYS[i] == m ? i : at;
  }
  int to = at < 0 ? 0 : (int)(((at + det) % 7 + 7) % 7), more = 0;
  for (int c = 0; c < 3; c++) {
    more += (WAYS[to] >> c & 1) - (p[c] != 0);
  }
  if (pin_count() + more > PINS_MAX) {
    toast("32 PINS", 0, "ALL OF THEM ARE IN USE");
    return 0;
  }
  for (int c = 0; c < 3; c++) {
    p[c] = WAYS[to] >> c & 1 ? p[c] ? p[c] : 100 : 0;
  }
  return 1;
}

/* a pin in (at the depth it had while the page is open, or half) or out */
static int8_t pin_was[ROWS][COLS];
static int put_pin(int r, int c, int in) {
  int8_t *p = &patch.pin[r][c];
  if ((*p != 0) == in) {
    return 0;
  }
  if (r <= R_B && c >= C_GT) { /* these take the slow ones only */
    toast("A AND B", 0, "GO TO FM AM TI ONLY");
    want_all = 1;
    return 0;
  }
  if (in && pin_count() >= PINS_MAX) {
    toast("32 PINS", 0, "ALL OF THEM ARE IN USE");
    want_all = 1;
    return 0;
  }
  if (in) {
    *p = pin_was[r][c] ? pin_was[r][c] : r < 2 && (c < 3) == (r == R_B) ? 100 : 50;
  } else {
    pin_was[r][c] = *p, *p = 0;
  }
  return 1;
}

static int bump(uint8_t *p, int d, int lo, int hi) {
  int v = clamp(*p + d, lo, hi), moved = v != *p;
  *p = (uint8_t)v;
  return moved;
}

static void clock_setup(void) {
  if (store.seq[3] >= 64) {
    clock_follow(MIDI_ANY);
  } else {
    clock_follow(0);
    clock_tempo(range_goes() ? range_bpm() : (uint32_t)seq_bpm(store.seq[0]) * 100u);
  }
}

static uint8_t store_dirty, save_pending, save_now; /* save_now: YES was pressed: at once, whatever sounds, and then it is said */
static uint32_t store_at;
static void keep_store(void) { store_dirty = 1, store_at = millis(); }

/* knob k of the page turned: 1: the sound changed, 2: something kept for every sound did, 0: nothing */
static int turn_gate(int32_t det, int shift) { /* DEPTH, the pin's own */
  int r = gate_row();
  int8_t *p = &patch.pin[r][C_GT];
  int was = *p, v = was + (shift ? det : accel(ENC_KNOB4, det));
  if (!was && pin_count() >= PINS_MAX) {
    return 0;
  }
  *p = (int8_t)(was > 0 ? clamp(v, 0, 100) : was < 0 ? clamp(v, -100, 0) : clamp(v, -100, 100)); /* it stops at 0: out */
  want_all |= !*p != !was;
  return *p != was;
}
static int turn_dice(int k, int32_t det) {
  int what = dice_what, much = dice_much[what], n = dice_n[what];
  dice_sync();
  if (k == 0) {
    dice_what = (uint8_t)clamp(what + det, 0, D_COUNT - 1), want_all |= dice_what != what;
    dice_go(); /* the same sound; what it was before this WHAT */
    return 0;
  }
  dice_much[what] = (uint8_t)(k == 1 ? clamp(much + accel(ENC_KNOB2, det), 0, 100) : much);
  dice_n[what] = (uint8_t)(k == 2 ? clamp(dice_n[what] + det, 0, 99) : dice_n[what]);
  if (dice_much[what] == much && dice_n[what] == n) {
    return 0;
  }
  dice_go();
  return dice_n[what] != n || n;
}
static int turn_tool(int k, int32_t det) {
  int f = dice_face, many = dice_pins[f], n = dice_pn[f], cl = dice_clear[f];
  dice_sync();
  if (k == 0) {
    dice_face = (uint8_t)clamp(f + det, 0, FACES), want_all |= dice_face != f;
    return 0;
  }
  dice_pins[f] = (uint8_t)(k == 1 ? clamp(many + det, 1, 16) : many);
  dice_pn[f] = (uint8_t)(k == 2 ? clamp(dice_pn[f] + det, 0, 99) : dice_pn[f]);
  dice_clear[f] = (uint8_t)(k == 3 ? clamp(dice_clear[f] + det, 0, 2) : dice_clear[f]);
  for (int i = 0; i <= FACES && dice_pn[f] != n; i++) { /* a throw is to be seen */
    dice_clear[i] = !f || !i || i == f ? 0 : dice_clear[i];
  }
  if (dice_pins[f] == many && dice_pn[f] == n && dice_clear[f] == cl) {
    return 0;
  }
  dice_go();
  return dice_pn[f] != n || dice_clear[f] != cl || n;
}

static int turn(int k, int32_t det, int shift) {
  patch_t *P = &patch;
  int e = ENC_KNOB1 + k;
#define WIDE (shift ? det : accel(e, det))
  switch (page) {
    case PG_HOME:
    case PG_SCOPE:
      if (k == 0 || k == 3) {
        int16_t was = P->freq[k == 3];
        turn_freq(k == 3, det, shift);
        return was != P->freq[k == 3];
      }
      return bump(&P->amt[k - 1], WIDE, 0, 100);
    case PG_WAVA:
    case PG_WAVB: {
      int i = page == PG_WAVB, at = (k ? 4 : 0) + i * 2;
      if (k == 1 || k == 3) {
        return k == 1 ? bump(&P->timb[i], WIDE, 0, 100) : way_of(P, i) == Y_SAW ? 0 : bump(&P->symm[i], WIDE, 0, 100);
      }
      int was = P->waves >> at & 3, to = clamp(was + det, 0, 3);
      P->waves = (uint8_t)((P->waves & ~(3 << at)) | to << at);
      want_all |= to != was;
      return to != was;
    }
    case PG_GATE:
      if (k == 3) {
        return turn_gate(det, shift);
      }
      return k == 0 ? bump(&P->gmode, det, 0, G_COUNT - 1) : k < 3 ? bump(k == 1 ? &P->ring : &P->open, WIDE, 0, 100) : 0;
    case PG_FN1:
    case PG_FN2: return k == 3 ? bump(&P->fn[page - PG_FN1][3], det, 0, M_COUNT - 1) : bump(&P->fn[page - PG_FN1][k], WIDE, 0, k == 2 ? 100 : 127);
    case PG_LOGIC:
      if (k < 2) {
        int v = clamp(P->amount[k] + WIDE, -100, 100), moved = v != P->amount[k];
        P->amount[k] = (int8_t)v;
        return moved;
      }
      return k == 2 ? bump(&P->trig2, det, 0, T_COUNT - 1) : 0;
    case PG_RND:
      return k == 0 ? bump(&P->rnd[0], WIDE, 0, 127) : k == 1 ? bump(&P->rnd[1], det, 2, 16) : k == 2 ? bump(&P->rnd[2], WIDE, 0, 100) : bump(&P->rnd[3], det, 0, K_COUNT - 1);
    case PG_DICE: return turn_dice(k, det);
    case PG_TOOL: return turn_tool(k, det);
    case PG_PINS:
      if (k == 0 || k == 1) {
        told = (uint8_t)k;
        want_all |= bump(k ? &cur_col : &cur_row, det, 0, (k ? (int)COLS : (int)ROWS) - 1);
        return 0;
      }
      if (k == 2) {
        return put_pin(cur_row, cur_col, det > 0);
      }
      {
        int8_t *p = &P->pin[cur_row][cur_col];
        if (!*p) {
          return 0; /* (KNOB3 puts one in first) */
        }
        int v = clamp(*p + WIDE, -100, 100), was = *p;
        *p = (int8_t)(v ? v : was > 0 ? -1 : 1); /* through nothing to the other side: it stays in */
        return *p != was;
      }
    case PG_GLO:
      if (k == 3) {
        int moved = bump(&P->hold, det, 0, 1);
        if (moved && !P->hold) {
          let_go();
        }
        return moved;
      }
      return k == 0 ? bump(&P->poly, det, 0, 1) : bump(k == 1 ? &P->glide : &P->drive, WIDE, 0, 127);
    case PG_OUT:
      if (k == 0) {
        return bump(&store.outmode, det, 0, 1) * 2;
      }
      if (k == 1) {
        int to = det > 0 ? 96 : 32, moved = to != store.seq[3];
        store.seq[3] = (uint8_t)to;
        clock_setup();
        return moved * 2;
      }
      return 0;
    case PG_TMPO: { /* LOW up to TEMPO, HIGH from there */
      int t = seq_bpm(store.seq[0]), by = range_by(), ev = range_every(), i = k > 2 ? 2 : k, was = store.rng[i];
      if (k < 2) {
        int d = WIDE;
        store.rng[k] = (uint8_t)((k ? clamp(range_hi() + d, t, 240) - t : t - clamp(range_lo() + d, 40, t)) ^ 10);
      } else {
        by = k == 2 ? clamp(by + det, 0, TB_COUNT - 1) : by, ev = k == 3 ? clamp(ev + det, 0, AEVERYS - 1) : ev;
        store.rng[2] = (uint8_t)(by | (ev ^ 2) << 4);
      }
      clock_setup();
      return (was != store.rng[i]) * 2;
    }
    case PG_ARP:
      if (k == 1 && arp_tempo) {
        int moved = store.seq[3] < 64 && bump(&store.seq[0], accel(e, det), 0, 127);
        clock_setup();
        return moved * 2;
      }
      if (k < 3) {
        int n = k == 0 ? A_COUNT : k == 1 ? RATES : 4, was = store.arp[k] * n >> 7, to = clamp(was + det, 0, n - 1);
        store.arp[k] = to == was ? store.arp[k] : (uint8_t)((2 * to + 1) * 64 / n);
        return (to != was) * 2;
      }
      return bump(&store.arp[3], WIDE, 0, 127) * 2;
    case PG_SEQ:
      if (k == 1) {
        int was = seq_len(store.patlen[pat_now]), to = clamp(was + det, 1, STEPS);
        store.patlen[pat_now] = to == was ? store.patlen[pat_now] : (uint8_t)len_val(to);
        return (to != was) * 2;
      }
      if (k == 3) {
        int was = pat_dir(pat_now), to = clamp(was + det, 0, W_COUNT - 1);
        to = to == W_RAND ? to + (det > 0 ? 1 : -1) : to; /* (that one is an amount now) */
        pat_set_dir(pat_now, to);
        return (to != was) * 2;
      }
      {
        int moved = bump(&store.seq[k], WIDE, 0, 127);
        clock_setup();
        return moved * 2;
      }
    case PG_SEQ2: {
      int was = k == 0 ? pat_chance(pat_now) : k == 1 ? pat_rot(pat_now) : store.orn[pat_now][k - 2];
      int to = k == 1 ? clamp(was + det, 0, seq_len(store.patlen[pat_now]) - 1) : clamp(was + WIDE, 0, 100);
      if (k == 0) {
        pat_set_chance(pat_now, to);
      } else if (k == 1) {
        pat_set_rot(pat_now, to);
      } else {
        store.orn[pat_now][k - 2] = (uint8_t)to;
      }
      return (to != was) * 2;
    }
    case PG_SEQ3: return k ? 0 : bump(&store.dis[pat_now], WIDE, 0, 100) * 2;
    default: { /* FX */
      int ty = fx_type(P->fx[0]);
      if (k == 0) {
        int was = 0;
        while (FORDER[was] != ty) {
          was++;
        }
        int to = clamp(was + det, 0, F_COUNT - 1);
        P->fx[0] = to == was ? P->fx[0] : (uint8_t)fx_type_val(FORDER[to]);
        return to != was;
      }
      int n = k != 1 ? 0 : ty == F_DELAY || ty == F_TAPE ? DTIMES : ty == F_PAN ? PRATES : ty == F_CRUSH ? CBITS : 0;
      if (!ty) {
        return 0;
      }
      if (n) {
        int was = P->fx[1] * n >> 7, to = clamp(was + det, 0, n - 1);
        P->fx[1] = to == was ? P->fx[1] : (uint8_t)((2 * to + 1) * 64 / n);
        return to != was;
      }
      return bump(&P->fx[k], WIDE, 0, 127);
    }
  }
#undef WIDE
}

static void sane(patch_t *p) { /* whatever the flash held: within bounds */
  for (int i = 0; i < 2; i++) {
    p->freq[i] = (int16_t)clamp(p->freq[i], FREQ_LO, FREQ_HI);
    p->amt[i] = (uint8_t)clamp(p->amt[i], 0, 100), p->timb[i] = (uint8_t)clamp(p->timb[i], 0, 100), p->symm[i] = (uint8_t)clamp(p->symm[i], 0, 100);
    p->fn[i][0] &= 127, p->fn[i][1] &= 127, p->fn[i][2] = (uint8_t)clamp(p->fn[i][2], 0, 100), p->fn[i][3] %= M_COUNT;
  }
  p->gmode %= G_COUNT, p->ring = (uint8_t)clamp(p->ring, 0, 100), p->open = (uint8_t)clamp(p->open, 0, 100);
  p->trig2 %= T_COUNT, p->rnd[0] &= 127, p->rnd[1] = (uint8_t)clamp(p->rnd[1], 2, 16), p->rnd[2] = (uint8_t)clamp(p->rnd[2], 0, 100), p->rnd[3] %= K_COUNT;
  p->poly &= 1, p->hold &= 1, p->glide &= 127, p->drive &= 127;
  for (int k = 1; k < 4; k++) {
    p->fx[k] &= 127;
  }
}
static void load_slot(void) {
  gate_r = 0;
  patch = store.patches[store.slot % PRESETS_N];
  sane(&patch);
  modified = 0;
  let_go();
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      pin_was[r][c] = 0;
    }
  }
}

static void rand_is_much(int p) { /* DIR RAND as it was: RAND 100 */
  if (pat_dir(p) == W_RAND) {
    pat_set_dir(p, W_FWD), store.dis[p] = 100;
  }
}
static void pat_factory(int p) {
  const uint8_t *w = PATWAY_INIT[p];
  for (int i = 0; i < STEPS; i++) {
    store.pat[p][i] = PAT_INIT[p][i];
  }
  store.patlen[p] = (uint8_t)len_val(PATLEN_INIT[p]);
  pat_set_dir(p, w[0]), pat_set_chance(p, w[1]), pat_set_rot(p, w[2]);
  store.orn[p][0] = w[3], store.orn[p][1] = w[4], store.dis[p] = 0;
  rand_is_much(p);
}

/* what the flash holds: the head of store, the sounds, the rest of store. A sound: what stands before its pins, a list of
 * them (from, to, DEPTH; 0: none), its effect. Before: the whole board, 14 columns (beta 4) or 8 (up to beta 3) */
#define PIN_AT __builtin_offsetof(patch_t, pin)
#define HEAD __builtin_offsetof(__typeof__(store), patches)
#define TAIL (sizeof store - HEAD - sizeof store.patches)
#define BOX_AS(pins, tail) (HEAD + PRESETS_N * (PIN_AT + (pins) + 4) + (tail)) /* (the old ones: and an empty byte) */
#define BOX_N BOX_AS(3 * PINS_MAX, TAIL)
#define BOX_V2 BOX_AS(ROWS * 14 + 1, TAIL - PATS)
#define BOX_V1 BOX_AS(ROWS * 8 + 1, TAIL - PATS)
_Static_assert(BOX_N <= SETTINGS_MAX && BOX_V2 == 3620 && BOX_V1 == 2468, "the flash");
static uint8_t box[BOX_V2];
static uint8_t *carry(uint8_t *to, const void *from, uint32_t n) {
  for (uint32_t i = 0; i < n; i++) {
    to[i] = ((const uint8_t *)from)[i];
  }
  return to + n;
}
static void pack(void) {
  uint8_t *b = carry(box, &store, HEAD);
  for (int n = 0; n < PRESETS_N; n++) {
    const patch_t *p = &store.patches[n];
    b = carry(b, p, PIN_AT);
    int k = 0;
    for (int r = 0; r < ROWS; r++) {
      for (int c = 0; c < COLS; c++) {
        if (p->pin[r][c] && k < PINS_MAX) {
          b[0] = (uint8_t)r, b[1] = (uint8_t)c, b[2] = (uint8_t)p->pin[r][c], b += 3, k++;
        }
      }
    }
    for (; k < PINS_MAX; k++) {
      b[0] = b[1] = b[2] = 0, b += 3;
    }
    b = carry(b, p->fx, 4);
  }
  carry(b, (const uint8_t *)&store + HEAD + sizeof store.patches, TAIL);
}
static int unpack(void) { /* 0: there is something, and it is ours */
  uint32_t magic = 0;
  int v = !settings_load(box, BOX_N) ? 3 : !settings_load(box, BOX_V2) ? 2 : !settings_load(box, BOX_V1) ? 1 : 0;
  __builtin_memcpy(&magic, box, 4);
  v = v == 3 && magic == STORE_MAGIC_V1 ? 1 : v; /* (as long as each other, by chance) */
  if (!v || magic != (v == 3 ? STORE_MAGIC : v == 2 ? STORE_MAGIC_V2 : STORE_MAGIC_V1)) {
    return -1;
  }
  const uint8_t *b = box;
  carry((uint8_t *)&store, b, HEAD), b += HEAD;
  for (int n = 0; n < PRESETS_N; n++) {
    patch_t *p = &store.patches[n];
    *p = (patch_t){.freq = {0, 0}};
    carry((uint8_t *)p, b, PIN_AT), b += PIN_AT;
    for (int i = 0; i < (v == 3 ? PINS_MAX : ROWS * (v == 2 ? 14 : 8)); i++) {
      int r = v == 3 ? b[0] : i / (v == 2 ? 14 : 8), c = v == 3 ? b[1] : i % (v == 2 ? 14 : 8), d = (int8_t)(v == 3 ? b[2] : b[0]);
      b += v == 3 ? 3 : 1;
      c = v == 1 && c == 7 ? C_RT : c; /* (the eighth was RATE) */
      if (d && r < ROWS && c < (r <= R_B ? C_GT : COLS)) {
        p->pin[r][c] = (int8_t)clamp(d, -100, 100);
      }
    }
    carry(p->fx, b, 4), b += v == 3 ? 4 : 5;
    if (v == 1) { /* where SYMM is now were B's SYMM and an ORDER; one WAVE, A's */
      int order = p->symm[1];
      p->symm[1] = p->symm[0], p->symm[0] = 0;
      p->waves = (uint8_t)WAVES(p->waves & 3, WV_SIN, Y_FOLD, order ? Y_FOLD2 : Y_FOLD);
    }
  }
  store.magic = STORE_MAGIC;
  for (int p = 0; p < PATS; p++) {
    store.dis[p] = 0;
  }
  carry((uint8_t *)&store + HEAD + sizeof store.patches, b, v == 3 ? TAIL : TAIL - PATS);
  return 0;
}

void setup(void) {
  sine_setup();
  fx_layout();
  if (unpack()) {
    store.magic = STORE_MAGIC;
    store.octave = 0, store.slot = 0, store.outmode = 0, store.arp_on = 0, store.cur_pat = 0;
    for (int i = 0; i < PRESETS_N; i++) {
      store.patches[i] = FACTORY[i].p;
    }
    for (int k = 0; k < 4; k++) {
      store.arp[k] = ARP_INIT[k], store.seq[k] = SEQ_INIT[k];
    }
    for (int p = 0; p < PATS; p++) {
      pat_factory(p);
    }
    store.rng[0] = store.rng[1] = store.rng[2] = 0;
  }
  store.octave = (int8_t)clamp(store.octave, -2, 2);
  store.slot %= PRESETS_N, store.outmode = store.outmode == 1, store.arp_on &= ARP_ON | ARP_LATCH;
  for (int k = 0; k < 4; k++) {
    store.arp[k] &= 127, store.seq[k] &= 127;
  }
  for (int p = 0; p < PATS; p++) {
    pat_set_dir(p, pat_dir(p)), pat_set_chance(p, pat_chance(p));
    store.dis[p] = store.dis[p] > 100 ? 0 : store.dis[p];
    rand_is_much(p);
    for (int k = 0; k < 2; k++) {
      store.orn[p][k] = store.orn[p][k] > 100 ? 0 : store.orn[p][k];
    }
    store.patlen[p] &= 127;
  }
  store.cur_pat &= PATS - 1;
  if ((store.rng[0] ^ 10) > 200 || (store.rng[1] ^ 10) > 200 || range_by() >= TB_COUNT || range_every() >= AEVERYS) {
    store.rng[0] = store.rng[1] = store.rng[2] = 0;
  }
  pat_now = pat_next = store.cur_pat;
  load_slot();
  clock_setup();
  led_backlight(1);
  splash_on = 1, splash_t0 = millis();
  print("LISSAJOUS ready");
}

static void arp_switch(void) { /* on: the sequencer stops */
  store.arp_on ^= ARP_ON;
  if ((store.arp_on & ARP_ON) && seq_play) {
    clock_stop();
  }
  latch_n = 0;
  arp_publish();
  keep_store();
}
static void arp_off(void) {
  if (store.arp_on & ARP_ON) {
    arp_switch();
    want_all = 1;
  }
}
static void latch_switch(void) {
  store.arp_on = (uint8_t)(store.arp_on & ARP_LATCH ? store.arp_on & ~ARP_LATCH : ARP_ON | ARP_LATCH);
  if ((store.arp_on & ARP_ON) && seq_play) {
    clock_stop();
  }
  latch_n = 0;
  for (int i = 0; i < nstack && latching() && latch_n < 16; i++) {
    latch_set[latch_n++] = stack[i];
  }
  arp_publish();
  keep_store();
}
static void go_slot(int s) {
  store.slot = (uint8_t)((s % PRESETS_N + PRESETS_N) % PRESETS_N);
  load_slot();
  want_all = 1;
}

static void keymap_press(int key) { /* with FX held */
  for (int i = 0; i < 16; i++) {
    if (KEY_WHITE[i] == key) {
      go_slot(i);
    }
  }
  for (int i = 0; i < 11; i++) {
    if (KEY_BLACK[i] != key) {
      continue;
    }
    if (i < 8) {
      if (!rec_on) {
        pat_next = (uint8_t)((pat_next & 8) + i);
        store.cur_pat = pat_next;
        keep_store();
      }
    } else if (i == 8) {
      patch.poly ^= 1, modified = 1;
    } else if (i == 9) {
      arp_switch();
    } else {
      latch_switch();
    }
  }
  want_all = 1;
}

enum { PK_COL = 16, PK_FACE = 32 };
static int pin_key(int key) { /* the lower half: the rows (white, then black). The upper: the seven columns seen, the other face */
  for (int i = 0; i < 16; i++) {
    if (KEY_WHITE[i] == key) {
      return i < 8 ? i : i == 15 ? PK_FACE : i - 8 + cur_col / FACE * FACE < COLS ? PK_COL + i - 8 + cur_col / FACE * FACE : -1;
    }
  }
  for (int i = 0; i < 4; i++) {
    if (KEY_BLACK[i] == key) {
      return 8 + i;
    }
  }
  return -1;
}
static void next_face(void) {
  int f = page == PG_TOOL ? 0 : cur_col / FACE + 1;
  told = 1;
  if (f == FACES) {
    page = PG_TOOL;
    return;
  }
  page = PG_PINS;
  cur_col = (uint8_t)clamp(f * FACE + cur_col % FACE, 0, COLS - 1);
}
/* EDIT held and a knob: the pins on that knob. The knob goes through what can move it, PRESETS gives the DEPTH, 0 is out:
 * as many at once as one likes */
static int wire_turn(int k, int32_t det) {
  int c = dest_of(page, k);
  if (c < 0) {
    toast("NO PIN", 0, "THIS KNOB TAKES NONE");
    want_all = 1;
    return 0;
  }
  if (!wire_on || wire_c != c) { /* the first turn shows it */
    wire_on = 1, wire_c = (uint8_t)c, toast_on = warn_on = 0;
    for (int r = R_FN1, much = 0; r < ROWS; r++) { /* the deepest one, else the one looked at last */
      if (iabs(patch.pin[r][c]) > much) {
        much = iabs(patch.pin[r][c]), wire_r = (uint8_t)r;
      }
    }
  } else {
    wire_r = (uint8_t)clamp(wire_r + det, R_FN1, ROWS - 1);
  }
  want_all = 1;
  return 0;
}
static int wire_depth(int32_t det) {
  int8_t *p = &patch.pin[wire_r][wire_c];
  int was = *p;
  if (!was) { /* in: half way; the other way round: half way down */
    if (pin_count() >= PINS_MAX) {
      return 0;
    }
    *p = (int8_t)(det > 0 ? 50 : -50);
  } else {
    int v = was + accel(ENC_PRESETS, det);
    *p = (int8_t)(was > 0 ? clamp(v, 0, 100) : clamp(v, -100, 0)); /* it stops at 0: out */
  }
  cur_row = wire_r, cur_col = wire_c; /* the board shows it next */
  want_all = 1;
  return 1;
}
static void pin_press(int key) { /* with EDIT held: from, then to */
  static uint8_t from = 0xFF;
  int n = pin_key(key);
  if (n < 0) {
    return;
  }
  told = n >= PK_COL;
  if (n == PK_FACE) {
    next_face();
  } else if (n < PK_COL) {
    from = (uint8_t)n, cur_row = from;
  } else {
    cur_col = (uint8_t)(n - PK_COL), cur_row = from < ROWS ? from : cur_row;
    modified |= put_pin(cur_row, cur_col, !patch.pin[cur_row][cur_col]);
  }
  want_all = 1;
}

static void rec_end(void) {
  rec_on = 0;
  if (rec_pos) {
    store.patlen[pat_now] = (uint8_t)len_val(rec_pos);
  }
  keep_store();
  want_all = 1;
}
static void rec_step(int note) { /* 0: a rest */
  if (!rec_pos) {
    pat_set_rot(pat_now, 0);
  }
  pat_set(pat_now, rec_pos, note);
  if (++rec_pos >= STEPS) {
    rec_end();
  }
  want_all = 1;
}

static void midi_in(void) {
  uint8_t st, d1, d2;
  while (midi_read(&st, &d1, &d2)) {
    uint8_t t = st & 0xF0;
    if (t == 0x90 && d2) {
      note_on(d1, d2);
    } else if (t == 0x80 || t == 0x90) {
      note_off(d1);
    } else if (t == 0xE0) {
      bend = (int32_t)((d2 << 7) | d1) - 8192;
    } else if (t == 0xD0) {
      after = d1;
    } else if (t == 0xB0 && d1 == 1) {
      modwh = d2;
    } else if (t == 0xB0 && (d1 == 74 || d1 == 71)) {
      *(d1 == 74 ? &patch.timb[1] : &patch.amt[0]) = (uint8_t)(d2 * 100 / 127);
      modified = 1, want_mid = 1;
    }
  }
}

/* the screen's moving parts, a piece a pass (sending a row takes 0.3 ms, and the keys wait for it) */
static void animate(void) {
  static uint32_t at;
  static uint8_t part;
  static int8_t shown_pos = -1;
  static uint8_t shown_skip, shown_on;
  static uint32_t shown_look;
  uint32_t t = millis();
  int32_t gone = (int32_t)(t - at);
  if (tracks()) { /* the knobs' own */
    return;
  }
  if (page == PG_HOME || page == PG_SCOPE) {
    if (gone < 45) {
      return;
    }
    now_t += (uint32_t)gone * 700000u; /* round in 6 s */
    look();
    ui_drift = ui_rt < 0 ? ui_drift + (uint32_t)gone * 250000u : 0;
    if (page == PG_SCOPE) {
      part ? scope_wave() : scope_top();
      part ^= 1;
    } else { /* the ruler only when there is another sum on it */
      uint32_t sum = ui_k.ia * 31u + ui_k.ib * 17u + (uint32_t)(ui_k.timb[0] / 200 + ui_k.timb[1] / 200 * 97 + ui_k.am[0] / 500 * 7 + ui_k.am[1] / 500 * 13) + ui_on;
      for (int i = 0; i < 12; i++) {
        sum = sum * 33u + (uint32_t)ui_k.d[i / 6][i % 6];
      }
      if (part && (sum != shown_look || want_mid)) {
        waves(ui_drift);
        home_ruler();
        shown_look = sum, want_mid = 0;
      } else {
        home_top();
      }
      part ^= 1;
    }
  } else if (page == PG_WAVA || page == PG_WAVB) { /* where the pins have it now */
    int i = page == PG_WAVB;
    if (gone < 45) {
      return;
    }
    look();
    if (!part && iabs(wave_sum(i) - wave_shown) < 60) {
      return;
    }
    part ? wave_now(i) : wave_track(i);
    part ^= 1;
  } else if (page == PG_GATE) {
    int32_t lamp = vo[lead].stage ? vo[lead].lamp >> 8 : patch.open * 32767 / 100;
    if (gone < 80 || iabs(lamp - gate_shown) < 200) {
      return;
    }
    look();
    draw_gate();
  } else if (page == PG_FN1 || page == PG_FN2) {
    const voice_t *v = &vo[lead];
    int i = page - PG_FN1, on = v->fs[i];
    if (gone < 70 || (!on && !shown_on)) {
      return;
    }
    now_t += (uint32_t)gone * 700000u;
    shown_on = (uint8_t)on;
    draw_func(i);
  } else if (page == PG_RND) {
    if (gone < 90) {
      return;
    }
    now_t += (uint32_t)gone * 700000u;
    draw_random(0);
  } else if (page == PG_GLO) {
    if (gone < 90) {
      return;
    }
    look();
    draw_glo();
  } else if (page == PG_TMPO && range_goes() && range_drawn != tp_w) {
    draw_range();
    draw_knobs();
  } else if (is_seq(page) && !rec_on && (shown_pos != seq_pos || shown_skip != seq_skip)) {
    shown_pos = seq_pos, shown_skip = seq_skip;
    if (seq_drawn != seq_sig()) { /* a pin moved LENGTH or ROTATE: other places */
      draw_seq();
    } else {
      draw_seq_notes(), draw_seq_mark();
    }
#if LOAD_METER
  } else if (page == PG_OUT && gone > 250) {
    draw_load();
#endif
  } else if (page == PG_ARP) {
    static uint32_t shown;
    uint32_t h = (uint32_t)arp_n_set;
    for (int i = 0; i < arp_n_set; i++) {
      h = h * 131u + arp_set[i];
    }
    if (h == shown) {
      return;
    }
    shown = h;
    draw_arp();
  } else {
    return;
  }
  at = t;
}

void loop(void) {
  static uint8_t edit_down, edit_used;
  static uint32_t edit_at;
  static uint8_t held[KEY_COUNT], fx_down, fx_used, sel_alone, shown_play = 0xFF, shown_pat, shown_note;
  static uint32_t fx_at, save_from, bpm_at;
  static int shown_bpm;
  int base = KEY_FIRST_NOTE + 12 * store.octave, shift = button_held(BTN_SEL);

  if (splash_on) {
    if (splash_touched() || millis() - splash_t0 >= SPL_END) {
      splash_on = 0;
      want_all = 1;
    } else {
      midi_in();
      splash_frame();
      return;
    }
  }

  /* FX: tapped, its page; held, the keys pick */
  if (button_pressed(BTN_FX) && !save_dlg) {
    fx_down = 1, fx_used = 0, fx_at = millis();
  }
  if (fx_down && save_dlg) {
    fx_down = 0, keymap_on = 0, want_all = 1;
  }
  /* EDIT: tapped, the board, and its next face; held, the keys pin on it, and a knob shows its own pins */
  if (button_pressed(BTN_EDIT) && !save_dlg && !keymap_on) {
    edit_down = 1, edit_used = 0, edit_at = millis();
  }
  int fx_keys = fx_down, pin_keys = edit_down && button_held(BTN_EDIT) && !save_dlg;
  if (fx_down && !keymap_on && button_held(BTN_FX) && millis() - fx_at >= FX_TAP_MS) {
    keymap_on = 1, warn_on = 0, toast_on = 0, want_all = 1;
  }

  /* SEL alone, pressed and let go, is a rest while recording */
  if (button_pressed(BTN_SEL)) {
    sel_alone = rec_on && !save_dlg;
  }
  for (int e = 0; e < ENC_COUNT && sel_alone; e++) {
    sel_alone = !encoder(e);
  }
  for (int b = 0; b < BTN_COUNT && sel_alone; b++) {
    sel_alone = b == BTN_SEL || !button_pressed(b);
  }
  for (int k = 0; k < KEY_COUNT; k++) {
    if (key_pressed(k)) {
      sel_alone = 0;
      if (fx_keys) {
        keymap_press(k);
        fx_used = 1, held[k] = 0xFF;
        if (button_held(BTN_FX) && !keymap_on) {
          keymap_on = 1, warn_on = 0, toast_on = 0;
        }
      } else if (pin_keys) {
        held[k] = 0xFF;
        wire_on = 0, edit_used = 1;
        page = PG_PINS;
        pin_press(k);
      } else {
        held[k] = (uint8_t)(base + k);
        note_on(held[k], 100);
        midi_send(0x90, held[k], 100);
        if (rec_on) {
          rec_step(held[k]);
        }
      }
    }
    if (key_released(k) && held[k] != 0xFF) {
      note_off(held[k]);
      midi_send(0x80, held[k], 0);
    }
  }
  if (fx_down && !button_held(BTN_FX)) {
    if (!fx_used && !keymap_on && page != PG_FX) {
      page = PG_FX;
      want_all = 1;
    }
    want_all |= keymap_on;
    fx_down = 0, keymap_on = 0;
  }
  if (edit_down && (!button_held(BTN_EDIT) || save_dlg)) {
    gate_r = wire_on && wire_c == C_GT ? wire_r : gate_r;
    if (!edit_used && page != PG_PINS && page != PG_TOOL) {
      page = PG_PINS, warn_on = toast_on = 0;
    } else if (!edit_used && millis() - edit_at < FX_TAP_MS) {
      next_face();
    }
    edit_down = 0, wire_on = 0, want_all = 1;
  }
  midi_in();

  /* the pages: a button again goes on to the next behind it */
  static const uint8_t TAB[7] = {PG_HOME, PG_FN1, PG_RND, PG_GLO, PG_ARP, PG_SEQ, PG_PINS};
  for (int t = 0; t < 6; t++) { /* (EDIT: above) */
    int p = TAB[t], here = pg_first(page) == p;
    if (!button_pressed(PGBTN[p]) || save_dlg || keymap_on) {
      continue;
    }
    if (p == PG_ARP) { /* also its switch; SEL: LATCH */
      if (shift) {
        latch_switch();
      } else if (here || !(store.arp_on & ARP_ON)) {
        arp_switch();
      }
    } else if (p == PG_SEQ) {
      p = here && !(store.arp_on & ARP_ON) ? pg_next(page) : PG_SEQ;
      arp_off();
    } else if (p == PG_RND && shift) { /* a throw for this page's knobs, or its pins */
      dice_sync();
      if (page == PG_PINS || page == PG_TOOL) {
        dice_face = (uint8_t)(page == PG_PINS ? cur_col / FACE + 1 : dice_face);
        turn_tool(2, 1);
      } else {
        dice_what = page <= PG_SCOPE ? D_CROSS : page <= PG_WAVB ? D_WAVE : page >= PG_FN1 && page <= PG_LOGIC ? D_FUNC : page == PG_RND ? D_RND : page == PG_DICE ? dice_what : D_ALL;
        turn_dice(2, 1);
      }
      modified = 1, want_all = 1;
      continue;
    } else if (here) {
      p = pg_next(page);
    }
#if LOAD_METER
    if (p == PG_OUT) {
      load_max = 0;
    }
#endif
    page = (uint8_t)p;
    gate_r = 0;
    warn_on = toast_on = wire_on = 0;
    want_all = 1;
  }
  if (arp_tempo != (shift && page == PG_ARP)) {
    arp_tempo = !arp_tempo;
    if (page == PG_ARP) {
      draw_knobs();
    }
  }

  /* the knobs */
  int turned = 0;
  if (!save_dlg && !keymap_on) {
    for (int k = 0; k < 4; k++) {
      int32_t det = encoder(ENC_KNOB1 + k);
      if (det && pin_keys && page != PG_PINS && page != PG_TOOL) {
        edit_used = 1;
        turned |= wire_turn(k, det);
      } else if (det) {
        edit_used = 1;
        turned |= turn(k, det, shift);
      }
    }
    int32_t ds = encoder(ENC_SELECT), da = encoder(ENC_ALGORITHM);
    if (ds && page == PG_GATE) { /* here: whose DEPTH KNOB4 turns */
      gate_r = (uint8_t)clamp(gate_row() + ds, R_FN1, ROWS - 1), want_all = 1, ds = 0;
    }
    if (ds || da) {
      int moved = (ds ? turn_way(R_A, ds) : 0) | (da ? turn_way(R_B, da) : 0);
      turned |= moved, want_all = 1;
      if (moved && page != PG_HOME && page != PG_SCOPE && page != PG_PINS && page != PG_TOOL) { /* it is seen there */
        page = PG_HOME;
      }
    }
  }
  if (turned & 1) {
    modified = 1;
  }
  if (turned & 2) {
    keep_store();
  }
  if (turned) {
    draw_knobs();
    want_mid = 1;
  }

  /* the sound, the pattern, the dialogs */
  int32_t dp = keymap_on ? 0 : encoder(ENC_PRESETS);
  if (dp && wire_on) {
    modified |= wire_depth(dp);
    dp = 0;
  }
  int sel = button_pressed(BTN_SEL);
  if (save_dlg) {
    if (dp && (save_dlg == DLG_SAVE || save_dlg == DLG_COPY)) {
      int of = save_dlg == DLG_SAVE ? PRESETS_N : PATS;
      save_to = (uint8_t)(((save_to + dp) % of + of) % of);
      save_dlg_at = millis();
      draw_save_dlg();
    }
    dp = 0;
    if (sel || millis() - save_dlg_at > SAVE_DLG_MS) {
      save_dlg = 0;
      want_all = 1;
    }
  }
  if (toast_on && millis() - toast_at > TOAST_MS) {
    toast_on = 0;
    want_all = 1;
  }
  if (dp && shift) { /* SEL + PRESETS on the SEQ page: copy the pattern */
    if (is_seq(page) && !rec_on) {
      save_dlg = DLG_COPY;
      save_to = (uint8_t)((pat_now + dp) & (PATS - 1));
      save_dlg_at = millis();
      warn_on = 0, toast_on = 0, want_all = 1;
    }
  } else if (dp && is_seq(page)) {
    if (!rec_on) {
      pat_next = (uint8_t)((pat_next + dp) & (PATS - 1));
      store.cur_pat = pat_next;
      keep_store();
      want_all = 1;
    }
  } else if (dp) {
    if (modified && !warn_on) { /* not saved: the first turn only says so */
      warn_on = 1, warn_at = millis();
      draw_warn();
    } else {
      warn_on = 0;
      go_slot(store.slot + dp);
      toast("P", store.slot + 1, sound_name(store.slot));
    }
  }
  if (warn_on && millis() - warn_at >= WARN_MS) {
    warn_on = 0;
    want_all = 1;
  }
  if (sel_alone && button_released(BTN_SEL)) {
    sel_alone = 0;
    if (rec_on) {
      rec_step(0);
    }
  }
  int oct = clamp(store.octave + button_pressed(BTN_OCT_UP) - button_pressed(BTN_OCT_DOWN), -2, 2);
  if (oct != store.octave) {
    store.octave = (int8_t)oct;
    keep_store();
  }
  if (button_pressed(BTN_SAVE)) {
    if (!save_dlg) {
      save_dlg = shift ? DLG_FACTORY : DLG_SAVE;
      save_to = store.slot;
      save_dlg_at = millis();
      warn_on = 0, toast_on = 0;
    } else {
      switch (save_dlg) {
        case DLG_SAVE:
          store.patches[save_to] = patch;
          store.slot = save_to;
          save_now = DLG_SAVE;
          break;
        case DLG_FACTORY:
          patch = FACTORY[store.slot].p;
          modified = 1;
          toast("BACK", 0, "NOT SAVED YET");
          break;
        case DLG_COPY:
          for (int i = 0; i < STEPS; i++) {
            store.pat[save_to][i] = store.pat[pat_now][i];
          }
          store.patlen[save_to] = store.patlen[pat_now];
          store.orn[save_to][0] = store.orn[pat_now][0], store.orn[save_to][1] = store.orn[pat_now][1], store.dis[save_to] = store.dis[pat_now];
          save_now = DLG_COPY;
          break;
        default:
          for (int i = 0; i < STEPS; i++) {
            pat_set(pat_now, i, 0);
          }
          save_now = DLG_CLEAR;
          break;
      }
      save_dlg = 0;
    }
    want_all = 1;
  }

  /* PLAY and REC */
  if (button_pressed(BTN_PLAY)) {
    if (rec_on) {
      rec_end();
    }
    seq_play ? clock_stop() : clock_start();
  }
  if (button_pressed(BTN_REC) && !save_dlg) {
    if (rec_on) {
      rec_end();
    } else if (shift) {
      save_dlg = DLG_CLEAR;
      save_dlg_at = millis();
      warn_on = 0, toast_on = 0, want_all = 1;
    } else if (!seq_play) {
      rec_on = 1, rec_pos = 0;
      arp_off();
      page = PG_SEQ;
      want_all = 1;
    }
  }
  if (store_dirty && millis() - store_at > 2000) {
    store_dirty = 0;
    save_pending = 1;
  }
  /* writing stalls the sound for some 60 ms, so it is faded out first. What was asked for with YES: at once. What is kept by
   * the way (the octave, the pattern): not while something is played, and then when it is silent or after 3 s */
  if (!save_pending || nstack || seq_play || arp_n_set) {
    save_from = millis();
  }
  if (!hush && (save_now || (save_pending && ((env_idle && fx_idle) || millis() - save_from > 3000u)))) {
    hush = 1;
  } else if (hush && hushed > 3) { /* (both halves of what is sent out are silent) */
    pack();
    int bad = settings_save(box, BOX_N) || settings_check(box, BOX_N);
    bad = bad && (settings_save(box, BOX_N) || settings_check(box, BOX_N)); /* once more */
    hush = 0, save_pending = store_dirty = 0;
    if (save_now) { /* only now: it is in the flash, read again */
      if (bad) {
        toast("NOT SAVED", 0, "TRY AGAIN");
      } else if (save_now == DLG_SAVE) {
        modified = 0;
        toast("SAVED", 0, "P"), cat_int(toast_b, store.slot + 1);
      } else if (save_now == DLG_COPY) {
        toast("COPIED", 0, "TO PAT "), cat_int(toast_b, save_to + 1);
      } else {
        toast("EMPTY", 0, "");
      }
      save_now = 0, want_all = 1;
    }
  }

  /* what audio() changed */
  if (shown_play != seq_play) {
    shown_play = seq_play;
    if (shown_play) {
      arp_off();
    }
    if (is_seq(page)) {
      want_all = 1;
    }
  }
  static uint8_t shown_len, shown_rot;
  if (is_seq(page) && !overlay() && seq_play && (shown_len != seq_len_now || shown_rot != seq_rot_now)) { /* another round */
    shown_len = seq_len_now, shown_rot = seq_rot_now, want_mid = 1;
  }
  if (shown_pat != pat_now) {
    shown_pat = pat_now;
    want_all |= is_seq(page) || keymap_on;
  }
  if ((page == PG_HOME || page == PG_SCOPE) && shown_note != played() && !overlay()) { /* the Hz go with the key */
    static uint32_t note_at;
    if (millis() - note_at > 120) {
      note_at = millis();
      shown_note = (uint8_t)played();
      draw_knobs();
    }
  }
  if (range_goes() && !overlay() && shown_bpm != bpm_now() && millis() - bpm_at > 200 && (page == PG_SEQ || (page == PG_ARP && arp_tempo))) {
    shown_bpm = bpm_now(), bpm_at = millis();
    draw_knobs();
  }
  if (want_all) {
    want_all = want_mid = 0;
    draw_all();
  } else if (!overlay()) {
    if (want_mid && page != PG_HOME && page != PG_SCOPE) {
      want_mid = 0;
      draw_page();
    } else {
      animate();
    }
  }

  /* the lights */
  for (int t = 0; t < 7; t++) {
    int p = TAB[t];
    led_button(PGBTN[p], p == PG_ARP ? store.arp_on & ARP_ON : pg_first(page) == p);
  }
  led_button(BTN_OCT_DOWN, store.octave < 0);
  led_button(BTN_OCT_UP, store.octave > 0);
  led_button(BTN_SAVE, modified && (millis() & 512));
  led_button(BTN_FX, fx_type(patch.fx[0]) || page == PG_FX || keymap_on);
  led_button(BTN_SEL, shift || save_dlg);
  led_button(BTN_PLAY, seq_play ? beat_led : 0);
  led_button(BTN_REC, rec_on && (millis() & 256));
  uint32_t lit = 0;
  for (int w = 0; w < VOICES; w++) {
    if (snd_on[w] && snd_note[w] >= base && snd_note[w] < base + KEY_COUNT) {
      lit |= 1u << (snd_note[w] - base);
    }
  }
  if (keymap_on) {
    lit = keymap_lit();
  } else if (pin_keys) { /* EDIT held: the row, the columns it goes to */
    lit = 0;
    for (int k = 0; k < KEY_COUNT; k++) {
      int n = pin_key(k);
      lit |= n == cur_row || (n >= PK_COL && n < PK_FACE && patch.pin[cur_row][n - PK_COL]) ? 1u << k : 0;
    }
  }
  for (int k = 0; k < KEY_COUNT; k++) {
    led_key(k, lit >> k & 1);
  }
}
