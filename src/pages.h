/* SPDX-License-Identifier: GPL-3.0-only */
/* the other pages: GLO, SYS, TMPO, ARP, SEQ, FX, the dialogs, the start screen (after PRISM 2.0) */

/* ---- the knobs: a name, a value */
static void knob(int k, const char *label, uint16_t lc, const char *v) {
  int n = text_width(v, FONT_BIG) / 16, by = n > 3 ? 14 : 16, w = n * by, x = k * 60 + (60 - w) / 2; /* four: closer */
  mid(k * 60, 60, 178, label, lc, FONT_SMALL);
  if (n > 4) {
    mid(k * 60, 60, 204, v, PAPER, FONT_SMALL);
    return;
  }
  for (int i = 0; i < n; i++) {
    char c[2] = {v[i], 0};
    text(x + i * by, 196, c, PAPER, FONT_BIG);
  }
}
static void knob_int(int k, const char *label, uint16_t lc, int v) {
  char s[12];
  format_int(s, v);
  knob(k, label, lc, s);
}
static void dec_str(char *s, uint32_t v, uint32_t one) { /* v / one, one 10 or 100, with its decimals */
  char n[12];
  s[0] = 0;
  cat_int(s, (int)(v / one));
  cat(s, ".");
  format_int(n, (int32_t)(v % one + one));
  cat(s, n + 1);
}
static void freq_str(char *s, uint32_t inc) { /* Hz, four signs at most */
  uint32_t c = (uint32_t)(((uint64_t)inc * 4410000u + 0x80000000u) >> 32); /* 1/100 Hz */
  if (c < 1000) {
    dec_str(s, c, 100);
  } else if (c < 10000) {
    dec_str(s, (c + 5) / 10, 10);
  } else if (c < 1000000) {
    format_int(s, (int32_t)((c + 50) / 100));
  } else {
    dec_str(s, (c + 5000) / 10000, 10), cat(s, "K");
  }
}
static void time_str(char *s, int v) {
  uint32_t ms = hill_ms(v);
  if (ms < 1000) {
    format_int(s, (int32_t)ms);
  } else {
    dec_str(s, (ms + 50) / 100, 10), cat(s, "S");
  }
}
static void signed_str(char *s, int v) {
  s[0] = v > 0 ? '+' : 0, s[1] = 0;
  cat_int(s, v);
}
static void rand_str(char *s) { /* RATE, Hz */
  dec_str(s, (uint32_t)(((uint64_t)rnd_rate(patch.rnd[0]) * 4410000u) >> 32), 100);
  int n = 0;
  while (s[n]) {
    n++;
  }
  if (n > 4) {
    s[4] = 0;
  }
}

static uint8_t arp_tempo; /* SEL held on the ARP page: KNOB2 is the TEMPO */
static uint8_t save_dlg, keymap_on;
enum { DLG_NONE, DLG_SAVE, DLG_FACTORY, DLG_COPY, DLG_CLEAR };

static int played(void) { return vo[lead].root ? vo[lead].root : 60; }
static void draw_knobs(void) {
  char s[16] = "";
  const patch_t *P = &patch;
  if (save_dlg || keymap_on) {
    return;
  }
  rect(0, 175, SCREEN_W, 65, BG);
  rect(0, 175, SCREEN_W, 1, HAIR);
  switch (page) {
    case PG_HOME:
    case PG_SCOPE: {
      int32_t key = (played() - 60) * 256;
      int rt = ratio_at(P->freq[0] - P->freq[1]);
      uint32_t ib = freq_inc(P->freq[1] + key), ia = rt < 0 ? freq_inc(P->freq[0] + key) : ib / RATIO[rt].q * RATIO[rt].p;
      freq_str(s, ia);
      knob(0, "A FREQ", COL_A, s);
      knob_int(1, "A>B", P->amt[0] ? COL_A : MIDG, P->amt[0]);
      knob_int(2, "B>A", P->amt[1] ? COL_B : MIDG, P->amt[1]);
      freq_str(s, ib);
      knob(3, "B FREQ", COL_B, s);
      break;
    }
    case PG_WAVA:
    case PG_WAVB: {
      int i = page == PG_WAVB, to = way_of(P, i);
      uint16_t c = i ? COL_B : COL_A;
      knob(0, "WAVE", c, WAVE_S[wave_of(P, i)]);
      knob_int(1, "TIMBRE", c, P->timb[i]);
      knob(2, "TO", c, WAY_S[to]);
      if (to == Y_SAW) { /* a ramp has but one side */
        knob(3, "SKEW", MIDG, "-");
      } else {
        knob_int(3, "SKEW", c, P->symm[i]);
      }
      break;
    }
    case PG_GATE:
      knob(0, "MODE", PAPER, GMODE_S[P->gmode]);
      knob_int(1, "RING", PAPER, P->ring);
      knob_int(2, "GATE", PAPER, P->open);
      { /* the pin of the source in the corners: the same DEPTH as on PINS */
        int r = gate_row(), d = P->pin[r][C_GT];
        signed_str(s, d);
        knob(3, "DEPTH", d ? row_col(r) : MIDG, d ? s : "OFF");
      }
      break;
    case PG_FN1:
    case PG_FN2: {
      const uint8_t *f = P->fn[page - PG_FN1];
      time_str(s, f[0]);
      knob(0, "RISE", PAPER, s);
      time_str(s, f[1]);
      knob(1, "FALL", PAPER, s);
      knob_int(2, "CURVE", PAPER, f[2] - 50);
      knob(3, "MODE", PAPER, MODE_S[f[3]]);
      break;
    }
    case PG_LOGIC:
      knob_int(0, "AMT 1", COL_F, P->amount[0]);
      knob_int(1, "AMT 2", COL_F, P->amount[1]);
      knob(2, "TRIG 2", PAPER, TRIG_S[P->trig2]);
      break;
    case PG_RND:
      rand_str(s);
      knob(0, "RATE", PAPER, s);
      knob_int(1, "STEPS", PAPER, P->rnd[1]);
      knob_int(2, "SPREAD", PAPER, P->rnd[2]);
      knob(3, "CLOCK", PAPER, CLOCK_S[P->rnd[3]]);
      break;
    case PG_DICE:
      dice_sync();
      knob(0, "WHAT", PAPER, DICE_S[dice_what]);
      knob_int(1, "AMOUNT", PAPER, dice_much[dice_what]);
      knob_int(2, "ROLL", PAPER, dice_n[dice_what]);
      break;
    case PG_TOOL:
      dice_sync();
      knob(0, "FACE", PAPER, dice_face ? FACE_S[dice_face - 1] : "ALL");
      knob_int(1, "PINS", PAPER, dice_pins[dice_face]);
      knob_int(2, "ROLL", PAPER, dice_pn[dice_face]);
      knob(3, "CLEAR", PAPER, dice_clear[dice_face] > 1 ? "ALL" : dice_clear[dice_face] ? "BUT GT" : "-");
      break;
    case PG_PINS: {
      int d = P->pin[cur_row][cur_col];
      knob(0, "FROM", row_col(cur_row), ROW_S[cur_row]);
      knob(1, COL_TO[cur_col], to_col(cur_col), cur_col >= C_X1 && *fx_label(cur_col) ? fx_label(cur_col) : COL_L[cur_col]);
      knob(2, "PIN", d ? row_col(cur_row) : MIDG, d ? "ON" : "OFF");
      signed_str(s, d);
      knob(3, "DEPTH", PAPER, d ? s : "-");
      mid(0, 240, 224, told ? COL_SAY[cur_col] : ROW_SAY[cur_row], MIDG, FONT_SMALL);
      break;
    }
    case PG_GLO:
      knob(0, "VOICES", PAPER, P->poly ? "4" : "1");
      knob_int(1, "GLIDE", PAPER, P->glide);
      knob_int(2, "DRIVE", PAPER, P->drive);
      knob(3, "HOLD", PAPER, P->hold ? "ON" : "OFF");
      break;
    case PG_OUT:
      knob(0, "OUTPUT", PAPER, store.outmode ? "MOD" : "LINE");
      knob(1, "SYNC", PAPER, store.seq[3] >= 64 ? "EXT" : "INT");
      break;
    case PG_TMPO:
      knob_int(0, "LOW", PAPER, range_lo());
      knob_int(1, "HIGH", PAPER, range_hi());
      knob(2, "BY", PAPER, TBNAME[range_by()]);
      knob(3, "EVERY", PAPER, AENAME[range_every()]);
      break;
    case PG_ARP:
      knob(0, AL[0], PAPER, ANAME[arp_mode(store.arp[0])]);
      if (arp_tempo && store.seq[3] >= 64) {
        knob(1, SL[0], PAPER, "EXT");
      } else if (arp_tempo) {
        knob_int(1, SL[0], PAPER, bpm_now());
      } else {
        knob(1, AL[1], PAPER, RATE_S[arp_rate(store.arp[1])]);
      }
      knob_int(2, AL[2], PAPER, arp_oct(store.arp[2]));
      knob_int(3, AL[3], PAPER, gate_q8(store.arp[3]) * 100 / 256);
      break;
    case PG_SEQ:
      if (store.seq[3] >= 64) {
        knob(0, SL[0], PAPER, "EXT");
      } else {
        knob_int(0, SL[0], PAPER, bpm_now());
      }
      knob_int(1, SL[1], PAPER, seq_len(store.patlen[pat_now]));
      knob_int(2, SL[2], PAPER, gate_q8(store.seq[2]) * 100 / 256);
      knob(3, SL[3], PAPER, WNAME[pat_dir(pat_now)]);
      break;
    case PG_SEQ2:
      knob_int(0, "CHANCE", PAPER, pat_chance(pat_now));
      knob_int(1, "ROTATE", PAPER, pat_rot(pat_now));
      knob_int(2, "RATCHET", PAPER, store.orn[pat_now][0]);
      knob_int(3, "OCTAVE", PAPER, store.orn[pat_now][1]);
      break;
    case PG_SEQ3: knob_int(0, "RAND", PAPER, store.dis[pat_now]); break;
    case PG_FX: {
      int ty = fx_type(P->fx[0]), a = P->fx[1], b = P->fx[2];
      knob(0, FLABEL[ty][0], PAPER, FNAME[ty]);
      if (!ty) {
        break;
      }
      if (ty == F_PAN) {
        knob(1, FLABEL[ty][1], PAPER, PR_S[pan_rate(a)]);
      } else if (ty == F_DELAY || ty == F_TAPE) {
        knob(1, FLABEL[ty][1], PAPER, DT_S[fx_dtime(a)]);
      } else if (ty == F_CRUSH) {
        knob_int(1, FLABEL[ty][1], PAPER, fx_bits(a));
      } else if (fx_light(ty)) {
        dec_str(s, (uint32_t)(((uint64_t)fx_rate(a) * 4410000u) >> 32), 100);
        knob(1, FLABEL[ty][1], PAPER, s);
      } else {
        knob_int(1, FLABEL[ty][1], PAPER, a);
      }
      if (ty == F_CRUSH) {
        dec_str(s, (cr_rate(b) * 441u) >> 16, 10), cat(s, "K");
        knob(2, FLABEL[ty][2], PAPER, s);
      } else {
        knob_int(2, FLABEL[ty][2], PAPER, b);
      }
      knob_int(3, FLABEL[ty][3], PAPER, P->fx[3]);
      break;
    }
    default:
      break;
  }
  for (int k = 0; k < 4; k++) {
    track(k);
  }
}

/* ---- GLO: the voices, each a dot at its note, on the ruler */
static void draw_glo(void) {
  rect(0, 0, SCREEN_W, 175, BG);
  title("VOICES", PAPER);
  ruler_scale(154, 48);
  for (int v = 0; v < (patch.poly ? VOICES : 1); v++) {
    const voice_t *x = &vo[v];
    int y = patch.poly ? 60 + v * 24 : 96, on = x->stage != 0;
    rect(4, y, 232, 1, HAIR);
    int a = clamp(fx_of(note_of_inc(on ? vk[v].ia : ui_k.ia)) >> 8, 6, 233), b = clamp(fx_of(note_of_inc(on ? vk[v].ib : ui_k.ib)) >> 8, 6, 233);
    rect(a < b ? a : b, y, iabs(a - b), 1, on ? PAPER : MIDG);
    disc(PX(a), PX(y), on ? 900 : 560, on ? COL_A : mix(BG, COL_A, 14));
    disc(PX(b), PX(y), on ? 900 : 560, on ? COL_B : mix(BG, COL_B, 14));
  }
}
/* ---- SYS: the output's curve, in across, out up */
#if LOAD_METER
static volatile uint32_t load_now, load_max; /* us of 5805 */
static void draw_load(void) {
  char t[32] = "LOAD ";
  cat_int(t, (int)(load_now * 100u / 5805u)), cat(t, "%  MAX "), cat_int(t, (int)(load_max * 100u / 5805u)), cat(t, "%");
  rect(0, 156, SCREEN_W, 18, BG);
  mid(0, 240, 157, t, load_max > 5000u ? WHITE : MIDG, FONT_SMALL);
}
#endif
static void draw_out(void) {
  rect(0, 0, SCREEN_W, 175, BG);
  title("SYSTEM", PAPER);
  rect(68, 96, 105, 1, HAIR);
  rect(120, 44, 1, 105, HAIR);
  for (int i = -10; i <= 10; i++) {
    int l = i % 5 ? 1 : 3;
    rect(120 + i * 5, 96 - l, 1, 2 * l + 1, HAIR);
    rect(120 - l, 96 + i * 5, 2 * l + 1, 1, HAIR);
  }
  for (int m = 0; m < 2; m++) {
    int on = m == store.outmode, py = 0;
    for (int x = -50; x <= 50; x++) {
      int32_t s = clamp(x * 655 * (m ? 4 : 1), m ? -41000 : -49151, m ? 41000 : 49151), s3 = (int32_t)((((int64_t)s * s >> 15) * s) >> 15);
      int y = PX(96) - (s - ((s3 * 4855) >> 15)) * 50 / 128;
      if (x > -50) {
        stroke(PX(119 + x), py, PX(120 + x), y, on ? 460 : 256, on ? PAPER : MIDG, 15);
      }
      py = y;
    }
  }
  text(182, 60, "MOD", store.outmode ? PAPER : MIDG, FONT_SMALL);
  text(182, 76, "+12dB", store.outmode ? PAPER : MIDG, FONT_SMALL);
  text(24, 60, "LINE", store.outmode ? MIDG : PAPER, FONT_SMALL);
#if LOAD_METER
  draw_load();
#endif
}

/* ---- TMPO: the tempo at the last seven bars' beats */
static uint32_t range_drawn;
static int range_y(int bpm100) {
  int lo = range_lo() * 100, hi = range_hi() * 100;
  return 166 - (clamp(bpm100, lo, hi) - lo) * 112 / (hi - lo + (hi == lo));
}
static void draw_range(void) {
  char s[8] = "EXT";
  uint32_t w = range_drawn = tp_w;
  rect(0, 0, SCREEN_W, 175, BG);
  title("TEMPO", PAPER);
  if (store.seq[3] < 64) {
    format_int(s, bpm_now());
  }
  text(214 - text_width(s, FONT_BIG), 6, s, PAPER, FONT_BIG);
  for (int x = 8; x < 234; x += 8) {
    rect(x, 166, 1, (x - 8) % 32 ? 2 : 5, MIDG);
  }
  rect(8, 54, 1, 113, MIDG);
  rect(8, 166, 225, 1, MIDG);
  for (int x = 10; x < 232; x += 6) {
    rect(x, range_y(seq_bpm(store.seq[0]) * 100), 2, 1, MIDG);
  }
  for (int i = (int)(w < THIST ? w : THIST) - 1, px = 0, py = 0; range_goes() && i >= 0; i--) {
    int x = PX(229 - i * 219 / (THIST - 1)), y = PX(range_y(tp_hist[(w - 1 - (uint32_t)i) % THIST]));
    if (px) {
      stroke(px, py, x, y, 440, PAPER, 15);
    }
    px = x, py = y;
  }
}

/* ---- ARP and SEQ: pitch over time, a step a column */
static void note_name(char *s, int note) {
  s[0] = 0;
  cat(s, NOTE_S[note % 12]);
  cat_int(s, note / 12 - 1);
}
static void draw_arp(void) {
  rect(0, 0, SCREEN_W, 175, BG);
  title("ARP", store.arp_on & ARP_ON ? PAPER : MIDG);
  text(66, 14, store.arp_on & ARP_ON ? store.arp_on & ARP_LATCH ? "LATCH" : "ON" : "OFF", store.arp_on & ARP_ON ? PAPER : MIDG, FONT_SMALL);
  uint8_t in[16], list[64];
  int n = arp_n_set, k = 0, m = arp_mode(store.arp[0]), oct = arp_oct(store.arp[2]), ghost = !n;
  for (int i = 0; i < n; i++) {
    in[i] = arp_set[i];
  }
  if (ghost) { /* nothing held: a triad, in grey */
    in[0] = 60, in[1] = 64, in[2] = 67, n = 3;
  }
  for (int i = 1; i < n && m != A_ORDER; i++) {
    for (int j = i; j > 0 && in[j - 1] > in[j]; j--) {
      uint8_t t = in[j];
      in[j] = in[j - 1], in[j - 1] = t;
    }
  }
  for (int o = 0; o < oct; o++) {
    for (int i = 0; i < n; i++) {
      list[k++] = (uint8_t)clamp(in[i] + 12 * o, 0, 127);
    }
  }
  int lo = 127, hi = 0;
  for (int i = 0; i < k; i++) {
    lo = list[i] < lo ? list[i] : lo, hi = list[i] > hi ? list[i] : hi;
  }
  int gw = 3 + 10 * gate_q8(store.arp[3]) / 256, was = -1;
  rect(8, 166, 224, 1, MIDG);
  uint32_t r = 77;
  for (int i = 0; i < 16; i++) {
    int at = i % k;
    if (m == A_DOWN) {
      at = k - 1 - at;
    } else if (m == A_UPDN && k > 1) {
      at = i % (2 * k - 2), at = at < k ? at : 2 * k - 2 - at;
    } else if (m == A_RAND) {
      r = r * 1103515245u + 12345u, at = (int)((r >> 16) % (uint32_t)k);
    }
    int x = 8 + i * 14, y = 156 - (list[at] - lo) * 104 / (hi - lo + (hi == lo));
    rect(x, 167, 1, i % 4 ? 2 : 5, MIDG);
    if (was >= 0) {
      stroke(PX(x - 7), PX(was), PX(x + 3), PX(y), 256, HAIR, 15);
    }
    rect(x, y - 1, gw, 3, ghost ? MIDG : PAPER);
    was = y;
  }
}

static int seq_lo, seq_hi; /* the pattern's span */
static int seq_y(int note) { return 138 - (note - seq_lo) * 90 / (seq_hi - seq_lo); }
static void draw_seq_mark(void) { /* the row under the steps: where it is, which note */
  rect(0, 144, SCREEN_W, 30, BG);
  rect(8, 146, 224, 1, MIDG);
  for (int i = 0; i <= 16; i++) {
    rect(8 + i * 14, 147, 1, i % 4 ? 2 : 5, MIDG);
  }
  int i = rec_on ? rec_pos : seq_pos;
  if (i < 0 || i >= STEPS) {
    return;
  }
  char s[8] = "-";
  int note = pat_note(pat_now, pat_at(pat_now, i)), x = 8 + i * 14 + 6;
  if (rec_on) {
    s[0] = 0;
    cat_int(s, i + 1);
  } else if (note && !seq_skip) {
    note_name(s, clamp(note + 12 * seq_oct, 0, 127));
  }
  disc(PX(x), PX(152), 640, rec_on || !seq_skip ? WHITE : MIDG);
  int w = text_width(s, FONT_SMALL);
  text(clamp(x - w / 2, 2, 238 - w), 158, s, PAPER, FONT_SMALL);
  for (int j = 0; j < seq_rat && seq_rat > 1 && !rec_on; j++) {
    rect(x - 6 + j * 5, 145, 3, 3, PAPER);
  }
}
/* a note: white; lit while it sounds, in the colour of chance, which let it through; faint when CHANCE left it out the last
 * time it came */
static uint16_t seq_lit[STEPS];
static uint8_t seq_drawn; /* LENGTH and ROTATE of the notes on the screen */
static int seq_gw(void) { return 3 + 10 * gate_q8(store.seq[2]) / 256; }
static uint16_t seq_col(int i) {
  if (i >= pat_len(pat_now)) {
    return HAIR;
  }
  int runs = seq_play && !rec_on;
  return runs && seq_miss >> pat_at(pat_now, i) & 1 ? mix(BG, PAPER, 9) : runs && i == seq_pos ? COL_R : PAPER;
}
static int seq_sig(void) { return (pat_len(pat_now) - 1) | pat_at(pat_now, 0) << 4; }
static void draw_seq_notes(void) { /* those that changed */
  for (int i = 0; i < STEPS; i++) {
    int n = pat_note(pat_now, pat_at(pat_now, i));
    uint16_t c = seq_col(i);
    if (n && c != seq_lit[i]) {
      rect(8 + i * 14, seq_y(n) - 1, seq_gw(), 3, seq_lit[i] = c);
    }
  }
}
static void draw_seq(void) {
  int p = pat_now, len = pat_len(p), was = -1, any = 0;
  char s[16] = "PAT ";
  rect(0, 0, SCREEN_W, 175, BG);
  title(rec_on ? "REC" : "SEQ", PAPER);
  cat_int(s, p + 1);
  if (pat_next != p) {
    cat(s, " > "), cat_int(s, pat_next + 1);
  }
  text(66, 14, s, PAPER, FONT_SMALL);
  seq_lo = 127, seq_hi = 0;
  for (int i = 0; i < STEPS; i++) {
    int n = pat_note(p, i);
    if (n) {
      seq_lo = n < seq_lo ? n : seq_lo, seq_hi = n > seq_hi ? n : seq_hi, any = 1;
    }
  }
  if (!any) {
    seq_lo = 48, seq_hi = 72;
  }
  while (seq_hi - seq_lo < 12) {
    seq_lo--, seq_hi++;
  }
  for (int n = (seq_lo + 11) / 12 * 12; n <= seq_hi; n += 12) { /* the Cs */
    for (int x = 8; x < 232; x += 4) {
      rect(x, seq_y(n), 1, 1, HAIR);
    }
    char c[8];
    note_name(c, n);
    text(214, seq_y(n) - 15, c, MIDG, FONT_SMALL);
  }
  int gw = seq_gw();
  seq_drawn = (uint8_t)seq_sig();
  for (int i = 0; i < STEPS; i++) {
    int n = pat_note(p, pat_at(p, i)), x = 8 + i * 14, in = i < len;
    if (n) {
      int y = seq_y(n);
      if (was >= 0) {
        stroke(PX(x - 14 + gw), PX(was), PX(x), PX(y), 256, HAIR, 15);
      }
      rect(x, y - 1, gw, 3, seq_lit[i] = seq_col(i));
      was = y;
    } else {
      was = -1;
      rect(x + 4, 142, 3, 1, in ? MIDG : HAIR);
    }
  }
  draw_seq_mark();
}

/* ---- FX: what it does to a sound, over time or over frequency (PRISM's) */
#define FXY 166 /* the ground */
#define FXH 70
static void draw_fx(void) {
  /* four all-passes' turn, 4 octaves under their middle to 4 over it, half an octave a step; 256 a full turn */
  static const uint16_t TURN[17] = {20, 29, 41, 57, 80, 111, 151, 201, 256, 311, 361, 401, 432, 455, 471, 483, 492};
  int ty = fx_type(patch.fx[0]), h = 4 + patch.fx[3] * (FXH - 4) / 127, a = patch.fx[1], b = patch.fx[2], mix = patch.fx[3];
  rect(0, 0, SCREEN_W, 175, BG);
  title("FX", PAPER);
  for (int i = 0, x = 0, room = 0; i < F_COUNT; i++) {
    int t = FORDER[i], w = text_width(FNAME[t], FONT_SMALL) + 4, y = i < 5 ? 40 : 59;
    if (i % 5 == 0) { /* a row of five, over the screen's width */
      x = room = 0;
      for (int j = 0; j < 5; j++) {
        room += text_width(FNAME[FORDER[i + j]], FONT_SMALL) + 4;
      }
      room = SCREEN_W - room;
    }
    if (t == ty) {
      rect(x, y, w, 18, PAPER);
    }
    text(x + 2, y + 1, FNAME[t], t == ty ? BG : MIDG, FONT_SMALL);
    x += w + room * (i % 5 + 1) / 4 - room * (i % 5) / 4;
  }
  if (ty == F_CRUSH) { /* three rounds of a sine, and what is left of it: rougher than it is, to see each step of BITS
                        * (how high a stair) and RATE (how long) */
    static const uint8_t UP[CBITS] = {1, 2, 3, 4, 5, 6, 8, 10, 13};
    int q = UP[a * CBITS >> 7], hold = 1 + b * b * 12 / (127 * 127), y = 0, was = 0;
    int c = 96 + mix * 159 / 127; /* MIX: how bright */
    uint16_t col = RGB(236 * c / 255, 233 * c / 255, 222 * c / 255);
    for (int x = 0; x < 224; x++) {
      int32_t v = sine((uint32_t)x * (0xFFFFFFFFu / 224u * 3u)) * 24 / 32768;
      if (x % hold == 0) {
        y = 128 - (v < 0 ? -((-v + q / 2) / q) : (v + q / 2) / q) * q;
        y = y < 100 ? 100 : y > 152 ? 152 : y;
      }
      int lo = x && was < y ? was : y, hi = x && was > y ? was : y;
      rect(8 + x, lo, 1 + (lo != hi && x < 223), hi - lo + 2, col);
      rect(8 + x, 128 - v, 1, 1, MIDG);
      was = y;
    }
    return;
  }
  if (ty == F_PAN) {
    int32_t was = 0;
    line(22, 126, 231, 126, HAIR);
    text(8, 98, "L", MIDG, FONT_SMALL);
    text(8, 138, "R", MIDG, FONT_SMALL);
    for (int x = 0; x < 208; x++) {
      int32_t u = clamp(sine((uint32_t)x * (uint32_t)(0xFFFFFFFFu / 208u / PR_TICKS[pan_rate(a)] * 96u)) * (16 + b) / 16, -32767, 32767);
      int32_t y = 126 + u * 28 / 32768 * mix / 127, lo = x && was < y ? was : y, hi = x && was > y ? was : y;
      rect(24 + x, lo, 1, hi - lo + 2, PAPER);
      was = y;
    }
    return;
  }
  if (ty == F_CHORUS) { /* how far the two copies are behind, over four seconds */
    line(8, 104, 231, 104, HAIR);
    uint32_t inc = fx_rate(a);
    int32_t hz = (int32_t)(((uint64_t)inc * 44100) >> 24), deep = 14 * 128 * b / (128 + hz), was[2] = {0, 0};
    for (int x = 0; x < 224; x++) {
      int32_t u = sine((uint32_t)x * inc * 788u) * deep / 127 / 32768;
      for (int t = 0; t < 2; t++) {
        int32_t y = t ? 142 - u * 2 : 120 + u * 2, lo = x && was[t] < y ? was[t] : y, hi = x && was[t] > y ? was[t] : y;
        rect(8 + x, lo, 1, hi - lo + 1 + (mix > 40) + (mix > 90), t ? WHITE : PAPER);
        was[t] = y;
      }
    }
    return;
  }
  line(8, FXY, 231, FXY, HAIR);
  if (ty == F_PHASER || ty == F_FLANGER) { /* what gets through, the lows on the left */
    int32_t k = ty == F_PHASER ? b * 193 : b * 232, was = 0;
    for (int x = 0; x < 224; x++) {
      uint32_t turn = ty == F_PHASER ? (uint32_t)(TURN[x / 14] * (14 - x % 14) + TURN[x / 14 + 1] * (x % 14)) * 256 / 14 :
                                       (uint32_t)x * 1500;
      int32_t p = (32768 + sine((turn << 16) + 0x40000000u)) / 2;
      p = (int32_t)((int64_t)p * (32768 - k) / (32768 - (int32_t)((int64_t)k * p >> 15) + 1));
      int32_t y = FXY - 2 - (FXH - 4) * (32768 - (32768 - p) / 127 * mix) / 32768;
      int32_t lo = x && was < y ? was : y, hi = x && was > y ? was : y;
      rect(8 + x, lo, 1, hi - lo + 2, PAPER);
      was = y;
    }
  } else if (ty == F_TAPE) {
    int step = 6 + DT_TICKS[fx_dtime(a)] * 2, y = h, c = 256;
    rect(8, FXY - FXH, 4, FXH, WHITE);
    for (int i = 1, x = 8 + step; x < 228 && y > 0; x += step, i++) {
      rect(x + (i & 1 ? 1 : -1), FXY - y, 4, y, RGB(236 * c / 256, 233 * c / 256, 222 * c / 256));
      y = y * (b * 245) / 32768, c = c * 13 / 16;
    }
  } else if (ty == F_DELAY) {
    int step = 6 + DT_TICKS[fx_dtime(a)] * 2, y = h;
    rect(8, FXY - FXH, 4, FXH, WHITE);
    for (int x = 8 + step; x < 230 && y > 0; x += step) {
      rect(x, FXY - y, 4, y, PAPER);
      y = y * (b * 240) / 32768;
    }
  } else if (ty) {
    int x0 = 14 + (ty == F_REVERB ? a / 4 : 0);
    int32_t y = h << 12, keep = 3800 + b * 2; /* of 4096 a pixel */
    rect(8, FXY - FXH, 4, FXH, WHITE);
    for (int x = x0; x < 231; x++) {
      int t = (int)(y >> 12);
      if (t > 0) {
        rect(x, FXY - t, 1, t, PAPER);
      }
      if (ty == F_SHIMMER && t > 1 && (x & 3) == 0) { /* sparks, the higher the more OCTAVE */
        int up = t + 2 + (int)((random32() >> 24) * a >> 13);
        rect(x, FXY - (up > FXH ? FXH : up), 2, 2, WHITE);
      }
      y = (y >> 6) * keep >> 6;
    }
  }
}

/* ---- FX held: the keys pick. White: the 16 sounds; black: patterns 1..8 (or 9..16), POLY, ARP, LATCH */
static const uint8_t KEY_WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t KEY_BLACK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
static uint32_t keymap_lit(void) {
  uint32_t m = 1u << KEY_BLACK[pat_next & 7] | 1u << KEY_WHITE[store.slot & 15];
  m |= patch.poly ? 1u << KEY_BLACK[8] : 0;
  m |= store.arp_on & ARP_ON ? 1u << KEY_BLACK[9] : 0;
  m |= store.arp_on & ARP_LATCH ? 1u << KEY_BLACK[10] : 0;
  return m;
}
static void map_cell(int x, int y, int w, const char *t, int on) {
  if (on) {
    rect(x, y, w, 19, PAPER);
  } else {
    frame(x, y, w, 19, HAIR);
  }
  mid(x, w, y + 2, t, on ? BG : MIDG, FONT_SMALL);
}
static void draw_keymap(void) {
  static const char *const LAST[3] = {"POLY", "ARP", "LATCH"};
  uint32_t lit = keymap_lit();
  char n[12];
  clear(BG);
  text(4, 0, "KEYS", PAPER, FONT_BIG);
  text(4, 38, "SOUND", MIDG, FONT_SMALL);
  for (int i = 0; i < 16; i++) {
    format_int(n, i + 1);
    map_cell(4 + (i & 7) * 29, 56 + (i >> 3) * 21, 27, n, store.slot == i);
  }
  text(4, 104, "PATTERN", MIDG, FONT_SMALL);
  for (int i = 0; i < 8; i++) {
    int p = (pat_next & 8) + i;
    format_int(n, p + 1);
    map_cell(4 + i * 29, 122, 27, n, pat_next == p);
  }
  for (int i = 0; i < 3; i++) {
    map_cell(4 + i * 78, 150, 74, LAST[i], lit >> KEY_BLACK[8 + i] & 1);
  }
  for (int i = 0; i < 16; i++) {
    rect(i * 15, 188, 14, 48, lit >> KEY_WHITE[i] & 1 ? WHITE : MIDG);
  }
  for (int i = 0; i < 11; i++) {
    int k = KEY_BLACK[i], w = 0;
    while (KEY_WHITE[w] < k) {
      w++;
    }
    rect(w * 15 - 6, 188, 11, 29, BG);
    rect(w * 15 - 4, 188, 7, 27, lit >> k & 1 ? WHITE : HAIR);
  }
}

/* ---- the dialogs: YES is SAVE, NO is SEL; 15 s with nothing is NO */
#define WARN_MS 3000u
#define FX_TAP_MS 300u
#define SAVE_DLG_MS 15000u
#define TOAST_MS 1200u
static uint8_t warn_on, save_to, toast_on;
static uint32_t warn_at, save_dlg_at, toast_at;
static char toast_a[20], toast_b[28];
static int overlay(void) { return warn_on || save_dlg || toast_on || keymap_on || wire_on; }

static const char *sound_name(int slot) { /* a factory sound's, while it is one */
  const uint8_t *a = (const uint8_t *)&store.patches[slot], *b = (const uint8_t *)&FACTORY[slot].p;
  for (unsigned i = 0; i < sizeof(patch_t); i++) {
    if (a[i] != b[i]) {
      return "YOUR SOUND";
    }
  }
  return FACTORY[slot].name;
}
static void card(const char *top, const char *big, const char *low) {
  rect(0, 52, SCREEN_W, 84, BG);
  rect(0, 52, SCREEN_W, 1, MIDG);
  rect(0, 135, SCREEN_W, 1, MIDG);
  mid(0, 240, 58, top, MIDG, FONT_SMALL);
  mid(0, 240, 78, big, PAPER, FONT_BIG);
  mid(0, 240, 114, low, MIDG, FONT_SMALL);
}
static void draw_warn(void) { card("NOT SAVED YET", "SAVE?", "SAVE KEEPS IT, TURN DROPS IT"); }
static void draw_toast(void) { card("", toast_a, toast_b); }
static void toast(const char *a, int num, const char *b) {
  toast_a[0] = toast_b[0] = 0;
  cat(toast_a, a), cat(toast_b, b);
  if (num) {
    cat_int(toast_a, num);
  }
  toast_on = 1, toast_at = millis();
}
static void draw_save_dlg(void) {
  char s[40] = "", l[40] = "";
  const char *t = "", *more = "";
  if (save_dlg == DLG_SAVE) {
    t = "SAVE TO", more = "PRESETS: ANOTHER PLACE";
    cat(s, "P"), cat_int(s, save_to + 1);
    cat(l, save_to == store.slot ? "THIS ONE" : "NOW: "), cat(l, save_to == store.slot ? "" : sound_name(save_to));
  } else if (save_dlg == DLG_FACTORY) {
    t = "BACK TO THE FACTORY SOUND";
    cat(s, "P"), cat_int(s, store.slot + 1);
    cat(l, FACTORY[store.slot].name);
  } else if (save_dlg == DLG_COPY) {
    int used = 0;
    for (int i = 0; i < STEPS; i++) {
      used += pat_note(save_to, i) != 0;
    }
    t = "COPY THE PATTERN", more = "PRESETS: ANOTHER PLACE";
    cat_int(s, pat_now + 1), cat(s, " TO "), cat_int(s, save_to + 1);
    if (used) {
      cat(l, "NOW: "), cat_int(l, used), cat(l, " NOTES");
    } else {
      cat(l, "NOW: EMPTY");
    }
  } else {
    t = "EMPTY THE PATTERN";
    cat(s, "PAT "), cat_int(s, pat_now + 1);
  }
  card(t, s, l);
  rect(0, 175, SCREEN_W, 65, BG);
  rect(0, 175, SCREEN_W, 1, HAIR);
  mid(0, 240, 184, "YES: SAVE    NO: SEL", PAPER, FONT_SMALL);
  mid(0, 240, 206, more, MIDG, FONT_SMALL);
}

static void draw_page(void) { /* over the knobs */
  look();
  switch (page) {
    case PG_HOME: home_top(), home_ruler(); break;
    case PG_SCOPE: scope_top(), scope_wave(); break;
    case PG_WAVA:
    case PG_WAVB: draw_wave(page == PG_WAVB); break;
    case PG_GATE: draw_gate(); break;
    case PG_FN1:
    case PG_FN2: draw_func(page - PG_FN1); break;
    case PG_LOGIC: draw_logic(); break;
    case PG_RND: draw_random(1); break;
    case PG_PINS: draw_pins(); break;
    case PG_TOOL: draw_tool(); break;
    case PG_DICE: draw_dice(); break;
    case PG_GLO: draw_glo(); break;
    case PG_OUT: draw_out(); break;
    case PG_TMPO: draw_range(); break;
    case PG_ARP: draw_arp(); break;
    case PG_FX: draw_fx(); break;
    default: draw_seq(); break;
  }
}
static void draw_all(void) {
  if (keymap_on) {
    draw_keymap();
    return;
  }
  if (wire_on) {
    draw_wire();
  } else {
    draw_page();
  }
  if (save_dlg) {
    draw_save_dlg();
    return;
  }
  if (warn_on) {
    draw_warn();
  } else if (toast_on) {
    draw_toast();
  }
  draw_knobs();
}

/* ---- the start screen: a 3:2 figure, bent more and more by its own two lines. Any key, button or knob ends it */
#define SPL_END 3200u
static uint8_t splash_on;
static uint32_t splash_t0;
static const char SPL_SMALL_CH[] = "oasintrume ";
static const char *const SPL_SMALL[11][7] = {
    {"0000", "0000", "0110", "1001", "1001", "1001", "0110"},           /* o */
    {"0000", "0000", "0110", "0001", "0111", "1001", "0111"},           /* a */
    {"0000", "0000", "0111", "1000", "0110", "0001", "1110"},           /* s */
    {"010", "000", "110", "010", "010", "010", "111"},                  /* i */
    {"0000", "0000", "1110", "1001", "1001", "1001", "1001"},           /* n */
    {"0100", "0100", "1110", "0100", "0100", "0100", "0011"},           /* t */
    {"0000", "0000", "1011", "1100", "1000", "1000", "1000"},           /* r */
    {"0000", "0000", "1001", "1001", "1001", "1001", "0111"},           /* u */
    {"00000", "00000", "11110", "10101", "10101", "10101", "10101"},    /* m */
    {"0000", "0000", "0110", "1001", "1111", "1000", "0111"},           /* e */
    {"0000", "0000", "0000", "0000", "0000", "0000", "0000"},           /* space */
};

static const char *const *spl_small(char ch) {
  int i = 0;
  while (SPL_SMALL_CH[i] && SPL_SMALL_CH[i] != ch) {
    i++;
  }
  return SPL_SMALL[SPL_SMALL_CH[i] ? i : 10];
}

static int spl_glyph_w(const char *const *g) {
  int w = 0;
  while (g[0][w]) {
    w++;
  }
  return w;
}

static void spl_maker(void) {
  const char *s = "oasi instruments";
  int cols = -1;
  for (const char *p = s; *p; p++) {
    cols += spl_glyph_w(spl_small(*p)) + 1;
  }
  int x = 120 - cols, y = 218;
  for (const char *p = s; *p; p++) {
    const char *const *g = spl_small(*p);
    int w = spl_glyph_w(g);
    for (int r = 0; r < 7; r++) {
      for (int q = 0; q < w; q++) {
        if (g[r][q] == '1') {
          rect(x + q * 2, y + r * 2, 2, 2, MIDG);
        }
      }
    }
    x += (w + 1) * 2;
  }
}
static void splash_frame(void) {
  static uint8_t begun;
  static uint32_t at;
  uint32_t t = millis() - splash_t0;
  if (!begun) {
    begun = 1;
    clear(BG);
    mid(0, 240, 8, "LISSAJOUS", PAPER, FONT_BIG);
    spl_maker();
  } else if (millis() - at < 40) {
    return;
  }
  at = millis();
  int32_t much = (int32_t)(t > 2600 ? 2600 : t) * 9000 / 2600;
  ui_k = (osc_t){.am = {32768, 32768}};
  ui_k.d[0][3] = much, ui_k.d[1][2] = much * 2 / 3;
  ready(&ui_k);
  ui_p = 3, ui_q = 2;
  waves(0x10000000u + t * 60000u);
  rect(40, 46, 160, 164, BG);
  int n = t > 700 ? NW : (int)(t * NW / 700), px = 0, py = 0; /* the beam draws it first */
  for (int i = 0; i <= n; i++) {
    int x = PX(120) + wa[i & (NW - 1)] * 76 / 128, y = PX(128) - wb[i & (NW - 1)] * 76 / 128;
    if (!i) {
      px = x, py = y;
    } else if (iabs(x - px) + iabs(y - py) > 400 || i == n) {
      int dx = iabs(x - px), dy = iabs(y - py);
      stroke(px, py, x, y, 420, mover(dx, dy), dx + dy > 2600 ? 9 : 15);
      px = x, py = y;
    }
  }
  dot(px, py);
}
static int splash_touched(void) {
  int any = buttons() != 0 || keys() != 0;
  for (int e = 0; e < ENC_COUNT; e++) {
    any |= encoder(e) != 0;
  }
  return any;
}
