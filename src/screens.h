/* SPDX-License-Identifier: GPL-3.0-only */
/* the screens: each draws the sum it does. Colour says what moves a thing, thickness how much, white what is now */

enum { PG_HOME, PG_SCOPE, PG_WAVA, PG_WAVB, PG_GATE, PG_FN1, PG_FN2, PG_LOGIC, PG_RND, PG_DICE, PG_PINS, PG_TOOL, PG_GLO, PG_OUT, PG_TMPO, PG_ARP, PG_SEQ, PG_SEQ2, PG_SEQ3, PG_FX, NPAGES };
static const uint8_t PGBTN[NPAGES] = {BTN_HOME, BTN_HOME, BTN_HOME, BTN_HOME, BTN_HOME, BTN_ENV, BTN_ENV, BTN_ENV, BTN_LFO, BTN_LFO, BTN_EDIT, BTN_EDIT, BTN_GLO, BTN_GLO, BTN_GLO, BTN_ARP, BTN_SEQ, BTN_SEQ, BTN_SEQ, BTN_FX};
static int is_seq(int pg) { return pg >= PG_SEQ && pg <= PG_SEQ3; }
static int pg_first(int pg) { /* of the pages behind its button */
  while (pg && PGBTN[pg - 1] == PGBTN[pg]) {
    pg--;
  }
  return pg;
}
static int pg_next(int pg) { return pg + 1 < NPAGES && PGBTN[pg + 1] == PGBTN[pg] ? pg + 1 : pg_first(pg); }

static uint8_t rec_pos, want_all, want_mid;
static uint8_t cur_row = R_FN1, cur_col = C_GT; /* PINS */
static uint32_t now_t;                          /* the white dot's time, a turn of 2^32 */

/* ---- where the pins have a knob now */
static int dest_of(int pg, int k) { /* the column that moves knob k; -1: none does */
  static const int8_t AT[NPAGES][4] = {
      [PG_HOME] = {C_AFM, C_AB, C_BA, C_BFM}, [PG_SCOPE] = {C_AFM, C_AB, C_BA, C_BFM},
      [PG_WAVA] = {-1, C_ATI, -1, C_SA}, [PG_WAVB] = {-1, C_BTI, -1, C_SB}, [PG_GATE] = {-1, C_RG, C_GT, C_GT},
      [PG_FN1] = {C_R1, C_F1, C_V1, -1}, [PG_FN2] = {C_R2, C_F2, C_V2, -1}, [PG_LOGIC] = {-1, -1, -1, -1},
      [PG_RND] = {C_RT, C_ST, C_SP, -1}, [PG_PINS] = {-1, -1, -1, -1}, [PG_DICE] = {-1, -1, -1, -1}, [PG_TOOL] = {-1, -1, -1, -1}, [PG_GLO] = {-1, -1, -1, -1},
      [PG_OUT] = {-1, -1, -1, -1}, [PG_TMPO] = {-1, -1, -1, -1}, [PG_ARP] = {-1, -1, -1, -1},
      [PG_SEQ] = {-1, C_LE, C_SG, -1}, [PG_SEQ2] = {C_CH, C_RO, C_RC, C_OC}, [PG_SEQ3] = {C_RA, -1, -1, -1},
      [PG_FX] = {-1, C_X1, C_X2, C_X3}};
  return pg == PG_FX && !fx_type(patch.fx[0]) ? -1 : AT[pg][k];
}
static int32_t mod_now(int c) { /* what the pins of a column add, Q15 */
  const voice_t *v = is_once(c) ? &ghost : &vo[lead];
  int32_t sum = 0;
  for (int r = R_FN1; r < ROWS && (is_once(c) || v->stage); r++) {
    int d = patch.pin[r][c];
    sum += d ? c == C_AFM || c == C_BFM ? v->src[r] / 100 * (d * iabs(d)) / 100 : v->src[r] * d / 100 : 0;
  }
  return sum;
}
static int amt_now(int r) { return clamp(patch.amt[r] + ((mod_now(C_AB + r) * 100) >> 15), 0, 100); }
static int curve_now(int i) { return vo[lead].stage ? vo[lead].cv[i] : patch.fn[i][2] - 50; }
/* a knob as it is set, and where the pins have it: 0..1000 of its way */
static int dest_at(int c, int *now) {
  const patch_t *P = &patch;
  int v, of = 100;
  switch (c) {
    case C_AFM:
    case C_BFM: v = 50; break; /* (the middle: 4 octaves either way) */
    case C_ATI:
    case C_BTI: v = P->timb[c == C_BTI]; break;
    case C_GT: v = P->open; break;
    case C_R1:
    case C_F1:
    case C_R2:
    case C_F2: v = P->fn[(c - C_R1) >> 1][(c - C_R1) & 1], of = 127; break;
    case C_RT: v = P->rnd[0], of = 127; break;
    case C_ST: v = P->rnd[1] - 2, of = 14; break;
    case C_SP: v = P->rnd[2]; break;
    case C_AB:
    case C_BA: v = P->amt[c - C_AB]; break;
    case C_SA:
    case C_SB: v = P->symm[c - C_SA]; break;
    case C_RG: v = P->ring; break;
    case C_V1:
    case C_V2: v = P->fn[c - C_V1][2]; break;
    case C_LE: v = seq_len(store.patlen[pat_now]) - 1, of = STEPS - 1; break;
    case C_RO: v = pat_rot(pat_now), of = STEPS - 1; break;
    case C_RA: v = store.dis[pat_now]; break;
    case C_CH: v = pat_chance(pat_now); break;
    case C_RC:
    case C_OC: v = store.orn[pat_now][c - C_RC]; break;
    case C_SG: v = store.seq[2], of = 127; break;
    default: v = P->fx[c - C_X1 + 1], of = 127; break;
  }
  int32_t m = clamp(mod_now(c), -65536, 65536);
  v = v * 1000 / of;
  m = c == C_AFM || c == C_BFM ? m * 750 / 65536 : c >= C_R1 && c <= C_F2 ? m * 504 / 32768 : c == C_ATI || c == C_BTI ? m * 1321 / 32768 : m * 1000 / 32768;
  *now = clamp(v + m, 0, 1000);
  if (seq_play && (c == C_LE || c == C_RO)) { /* these hold for a round */
    *now = (c == C_LE ? seq_len_now - 1 : seq_rot_now) * 1000 / (STEPS - 1);
  }
  return v;
}
/* under a knob with pins on it: a line in the colours of what moves it, a bar from where it is set to the white dot, now */
static int track_at[4];
static void track(int k) {
  int c = page == PG_GATE && k == 3 ? -1 : dest_of(page, k), n = 0, x0 = k * 60 + 8, by = 0, much = 0, now;
  for (int r = R_FN1; r < ROWS && c >= 0; r++) {
    int d = iabs(patch.pin[r][c]);
    n += d != 0;
    if (d > much) {
      much = d, by = r;
    }
  }
  track_at[k] = -1;
  if (!n) {
    return;
  }
  int set = x0 + 44 * dest_at(c, &now) / 1000, at;
  at = x0 + 44 * now / 1000;
  rect(k * 60, 231, 60, 9, BG);
  for (int r = R_FN1, i = 0; r < ROWS; r++) {
    if (patch.pin[r][c]) {
      rect(x0 + 44 * i / n, 235, 44 * (i + 1) / n - 44 * i / n + (i == n - 1), 1, row_col(r));
      i++;
    }
  }
  rect(set, 232, 1, 7, MIDG);
  if (at != set) {
    rect(at < set ? at : set, 234, iabs(at - set), 3, row_col(by));
  }
  disc(PX(at) + 128, PX(235) + 128, 680, WHITE);
  track_at[k] = at;
}
static int tracks(void) { /* the ones that moved, now and then; 1: something was sent */
  static uint32_t when;
  int any = 0;
  if (millis() - when < 60) {
    return 0;
  }
  when = millis();
  for (int k = 0; k < 4; k++) {
    if (track_at[k] >= 0 && dest_of(page, k) >= 0) {
      int now;
      dest_at(dest_of(page, k), &now);
      if (k * 60 + 8 + 44 * now / 1000 != track_at[k]) {
        track(k), any = 1;
      }
    }
  }
  return any;
}

static void page_dots(void) {
  int f = pg_first(page), n = 0;
  while (f + n < NPAGES && PGBTN[f + n] == PGBTN[f]) {
    n++;
  }
  for (int i = 0; n > 1 && i < n; i++) {
    int on = f + i == page;
    rect(238 - (n - i) * 7, on ? 3 : 4, on ? 4 : 2, 2, on ? PAPER : MIDG);
  }
}
static void title(const char *t, uint16_t c) {
  text(4, 0, t, c, FONT_BIG);
  page_dots();
}

/* ---- the two waves, as the voice makes them now: N points over the time both take to come round */
#define NW 512
static int16_t wa[NW], wb[NW] POOL;
static osc_t ui_k;             /* the lead voice's, or at rest what the knobs say */
static int ui_p, ui_q, ui_rt;  /* cycles of A, of B in it; the ratio if it is exact, else -1 */
static uint8_t ui_on;          /* it sounds */
static uint32_t ui_drift;
static void look(void) {
  const voice_t *x = &vo[lead];
  ui_on = x->stage != 0;
  if (ui_on) {
    ui_k = vk[lead];
  } else {
    ui_k.ia = freq_inc(patch.freq[0] + (x->root ? (x->root - 60) * 256 : 0)), ui_k.ib = freq_inc(patch.freq[1] + (x->root ? (x->root - 60) * 256 : 0));
    osc_pins(&patch, &ui_k, 0, 0, 1);
  }
  int32_t na = note_of_inc(ui_k.ia), nb = note_of_inc(ui_k.ib);
  ui_rt = ratio_at(patch.freq[0] - patch.freq[1]);
  int near = ui_rt;
  if (near >= 0 && iabs(na - nb - RATIO[near].d) > 12) { /* (a pin moves one of them) */
    near = -1;
  }
  if (near >= 0) {
    ui_p = RATIO[near].p, ui_q = RATIO[near].q;
    return;
  }
  /* as near as it gets with few cycles; one that hardly moves stands still */
  uint32_t a = ui_k.ia, b = ui_k.ib, best = 0xFFFFFFFFu;
  while ((a | b) >> 26) {
    a >>= 1, b >>= 1;
  }
  ui_p = a >= b ? 24 : 0, ui_q = a >= b ? 0 : 24;
  if (b && a / b < 28) {
    for (int q = 1; q <= 9; q++) {
      uint32_t p = (a * (uint32_t)q + b / 2) / b, w = p * b, v = a * (uint32_t)q, e = (w > v ? w - v : v - w) / (uint32_t)q;
      if (p <= 28 && p && e < best - (best >> 3)) {
        best = e, ui_p = (int)p, ui_q = q;
      }
    }
  }
  if (!ui_p) { /* A far below */
    ui_q = 2;
  } else if (!ui_q) {
    ui_p = 2 * 7;
  }
}
static void waves(uint32_t off) { /* off: A's lead */
  duo_t d = {ui_p ? off : vo[lead].duo.pa, ui_q ? 0 : vo[lead].duo.pb, 0, 0};
  uint32_t ia = (0x80000000u / (NW / 2)) * (uint32_t)ui_p, ib = (0x80000000u / (NW / 2)) * (uint32_t)ui_q;
  for (int i = -NW / 2; i < NW; i++) {
    int32_t a, b;
    if (i == -NW / 2 && ui_p) {
      d.pa -= ia * (NW / 2), d.pb -= ib * (NW / 2);
    }
    duo_step(&d, &ui_k, ia, ib, H_ANY, ui_k.to[0], ui_k.to[1], &a, &b);
    if (i >= 0) {
      wa[i] = (int16_t)clamp(a, -32767, 32767), wb[i] = (int16_t)clamp(b, -32767, 32767);
    }
  }
}

/* B's partials: the square of each, log2 Q8, 0 dB = 28 * 256 */
static int32_t fr[NW], fi[NW] POOL;
static void spectrum(void) {
  for (int i = 0; i < NW; i++) {
    int j = 0;
    for (int k = 0; k < 9; k++) {
      j |= (i >> k & 1) << (8 - k);
    }
    fr[j] = wb[i], fi[j] = 0;
  }
  for (int len = 2; len <= NW; len *= 2) {
    for (int k = 0; k < len / 2; k++) {
      uint32_t ph = (uint32_t)k * (0x80000000u / (uint32_t)(len / 2));
      int32_t c = sine(ph + 0x40000000u), s = -sine(ph);
      for (int i = k; i < NW; i += len) {
        int j = i + len / 2;
        int32_t r = (int32_t)(((int64_t)fr[j] * c - (int64_t)fi[j] * s) >> 15), m = (int32_t)(((int64_t)fr[j] * s + (int64_t)fi[j] * c) >> 15);
        fr[j] = (fr[i] - r) / 2, fi[j] = (fi[i] - m) / 2;
        fr[i] = (fr[i] + r) / 2, fi[i] = (fi[i] + m) / 2;
      }
    }
  }
}

/* ---- HOME: two phase circles, every route between them, and what comes out on a ruler of frequencies */
static void circle(int cx, int cy, int r, const int16_t *w, int cyc, uint32_t still, uint16_t c) { /* cx, cy, r: px */
  for (int i = 0; i < 24; i++) {
    uint32_t a = (uint32_t)i * 0x0AAAAAABu;
    int l = i % 6 ? 2 : 5, x = sine(a + 0x40000000u), y = sine(a);
    stroke(PX(cx) + x * r / 128, PX(cy) - y * r / 128, PX(cx) + x * (r + l) / 128, PX(cy) - y * (r + l) / 128, 230, i % 6 ? HAIR : MIDG, 15);
  }
  ring(PX(cx), PX(cy), r * 158 + 100, r * 158 - 100, HAIR, 15);
  int turns = cyc > 5 ? 5 : cyc, e = cyc ? NW * turns / cyc : 0, px = 0, py = 0;
  for (int i = 0; i <= e; i++) {
    uint32_t a = (uint32_t)i * (0x80000000u / (NW / 2)) * (uint32_t)cyc;
    int d = r * 158 + (int)(((int64_t)w[i & (NW - 1)] * r * 87) >> 15);
    int x = PX(cx) + (int)(((int64_t)sine(a + 0x40000000u) * d) >> 15), y = PX(cy) - (int)(((int64_t)sine(a) * d) >> 15);
    if (!i) {
      px = x, py = y;
    } else if (iabs(x - px) + iabs(y - py) > 300 || i == e) {
      stroke(px, py, x, y, 330, c, turns > 3 ? 10 : 15);
      px = x, py = y;
    }
  }
  int q = (int)(now_t >> 23) & (NW - 1);
  uint32_t a = cyc ? (uint32_t)q * (0x80000000u / (NW / 2)) * (uint32_t)cyc : still;
  int d = r * 158 + (int)(((int64_t)w[q] * r * 87) >> 15);
  int x = PX(cx) + (int)(((int64_t)sine(a + 0x40000000u) * d) >> 15), y = PX(cy) - (int)(((int64_t)sine(a) * d) >> 15);
  stroke(PX(cx), PX(cy), x, y, 256, PAPER, 15);
  disc(x, y, 620, PAPER);
  disc(PX(cx), PX(cy), 400, PAPER);
}

/* one route: a curve out of a source into a socket. Thick: much; a ring at its end: the depth is negative */
static void route(int x0, int y0, int x1, int y1, int bend_x, int much, int neg, uint16_t c) {
  int w = 230 + much * 5, px = PX(x0), py = PX(y0);
  for (int i = 1; i <= 16; i++) {
    int u = 16 - i, x = (PX(x0) * u * u + 2 * PX(bend_x) * u * i + PX(x1) * i * i) / 256;
    int y = (PX(y0) * (u * u + 2 * u * i * (much >= 0)) + PX(y1) * i * i) / 256;
    stroke(px, py, x, y, w, c, 15);
    px = x, py = y;
  }
  if (neg) {
    disc(PX(x1), PX(y1), 700, BG);
    ring(PX(x1), PX(y1), 700, 420, c, 15);
  } else {
    disc(PX(x1), PX(y1), 480 + much * 3, c);
  }
}

static int part_of(int c) { /* the source a column belongs to */
  return c == C_R1 || c == C_F1 || c == C_V1 ? R_FN1 : c == C_R2 || c == C_F2 || c == C_V2 ? R_FN2 : c == C_RT ? R_FLUX : c == C_ST ? R_STEP : c == C_SP ? R_BELL : -1;
}
static const char *const IN_S[3] = {"FM", "AM", "TI"};
static const uint8_t IN_Y[3] = {44, 62, 80};
static void home_top(void) {
  rect(0, 0, SCREEN_W, 114, BG);
  page_dots();
  waves(ui_drift);
  circle(36, 46, 31, wa, ui_p, vo[lead].duo.pa, COL_A);
  circle(204, 46, 31, wb, ui_q, vo[lead].duo.pb, COL_B);
  text(0, 0, "A", COL_A, FONT_SMALL);
  text(232, 8, "B", COL_B, FONT_SMALL);
  if (ui_rt >= 0) {
    char s[8] = "";
    cat_int(s, RATIO[ui_rt].p), cat(s, ":"), cat_int(s, RATIO[ui_rt].q);
    mid(60, 120, 0, s, PAPER, FONT_BIG);
  }
  /* the slow sources that are plugged in, in a row under it; a bar over a name, in the colour of what moves it */
  static const char *const SHORT[ROWS] = {"A", "B", "F1", "F2", "SU", "FX", "ST", "BL", "MX", "VE", "WH", "AF"};
  const char *const *name = ROW_S;
  uint8_t used[ROWS], n = 0, sx[ROWS] = {0};
  int gate_src = 0, wide = 0;
  for (int r = R_FN1; r < ROWS; r++) {
    int in = 0;
    for (int c = 0; c < COLS; c++) {
      in |= patch.pin[r][c];
    }
    if (in) {
      used[n++] = (uint8_t)r, wide += text_width(ROW_S[r], FONT_SMALL);
    }
    gate_src |= patch.pin[r][C_GT];
  }
  if (wide + 5 * n > 208) {
    name = SHORT, wide = 16 * n;
  }
  int room = n > 1 ? clamp((196 - wide) / (n - 1), 3, 16) : 0, x = 100 - (wide + room * (n - 1)) / 2;
  x = x < 2 ? 2 : x;
  for (int i = 0; i < n; i++) {
    int w = text_width(name[used[i]], FONT_SMALL);
    sx[used[i]] = (uint8_t)(x + w / 2);
    x += w + room;
  }
  /* into the six sockets, the biggest first in line */
  for (int c = 0; c < 6; c++) {
    int left = c < 3, k = 0, most = 0;
    uint16_t lc = MIDG;
    for (int r = R_AFTER; r >= 0; r--) { /* (A's and B's own lie on top) */
      int d = patch.pin[r][c], cross = r < 2 && left == (r == R_B), m = iabs(d);
      m = cross ? m * amt_now(r) / 100 : r < 2 ? m / 2 : m;
      if (!d) {
        continue;
      }
      uint16_t col = cross && !amt_now(r) ? HAIR : row_col(r);
      int ex = left ? 93 + k * 6 : 147 - k * 6, y = IN_Y[c % 3];
      if (r < 2) { /* out of the circle's top */
        int ox = r == R_A ? 70 : 170;
        route(ox, 31, ex, y, cross ? (ox + ex) / 2 : r == R_A ? 106 : 134, m, d < 0, col);
      } else {
        route(sx[r], 97, ex, y, ex, m, d < 0, col);
      }
      k++;
      if (m > most) {
        most = m, lc = col;
      }
    }
    text(left ? 73 : 151, IN_Y[c % 3] - 8, IN_S[c % 3], lc, FONT_SMALL);
  }
  for (int i = 0; i < n; i++) {
    int r = used[i], w = text_width(name[r], FONT_SMALL), much = 0, by = 0;
    text(sx[r] - w / 2, 97, name[r], row_col(r), FONT_SMALL);
    for (int c = C_R1; c <= C_V2; c++) {
      if (part_of(c) != r) {
        continue;
      }
      for (int q = R_FN1; q < ROWS; q++) {
        if (iabs(patch.pin[q][c]) > much) {
          much = iabs(patch.pin[q][c]), by = q;
        }
      }
    }
    if (much) {
      rect(sx[r] - w / 2, 97, w - 1, 2, row_col(by));
    }
  }
  /* and the gate, down at the right */
  if (gate_src) {
    uint16_t gc = MIDG;
    int k = 0;
    for (int r = ROWS - 1; r >= R_FN1; r--) {
      int d = patch.pin[r][C_GT];
      if (d) {
        gc = row_col(r);
        int y = 113 - k * 2, h = 1 + iabs(d) / 60;
        if (d > 0) {
          rect(sx[r], y - (h > 1), 212 - sx[r], h, gc);
        } else {
          dashes(sx[r], y, 212, y, gc);
        }
        k = k < 1 ? k + 1 : k;
      }
    }
    rect(212, 105, 1, 9, gc);
    text(216, 97, "GT", gc, FONT_SMALL);
  }
}

static void ruler_scale(int base, int top) {
  static const uint16_t AT[] = {30, 40, 50, 60, 70, 80, 90, 100, 200, 300, 400, 500, 600, 700, 800, 900, 1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000};
  for (unsigned i = 0; i < sizeof AT / sizeof AT[0]; i++) {
    int f = AT[i], big = f == 100 || f == 1000 || f == 10000, half = f == 50 || f == 500 || f == 5000;
    int x = fx_of(69 * 256 + 12 * (log2_q8((uint64_t)f << 16) - 2248)) >> 8; /* log2 440 = 8.781 */
    rect(x, base + 1, 1, big ? 6 : half ? 5 : 3, big ? PAPER : MIDG);
    for (int y = top; big && y < base; y += 3) {
      rect(x, y, 1, 1, HAIR);
    }
    if (big) {
      text(x - (f == 1000 ? 8 : 12), base + 5, f == 100 ? "100" : f == 1000 ? "1k" : "10k", MIDG, FONT_SMALL);
    }
  }
  rect(4, base, 232, 1, MIDG);
}
static void home_ruler(void) { /* white: it sounds; grey: it would */
  const int base = 154, H = 36;
  static uint8_t h[SCREEN_W];
  rect(0, 114, SCREEN_W, 61, BG);
  ruler_scale(base, base - H);
  spectrum();
  for (int x = 0; x < SCREEN_W; x++) {
    h[x] = 0;
  }
  int32_t f0 = ui_q ? note_of_inc(ui_k.ib) - 12 * log2_q8((uint64_t)ui_q << 16) : note_of_inc(ui_k.ia) - 12 * log2_q8((uint64_t)ui_p << 16);
  for (int i = 1; i < NW / 2; i++) {
    uint64_t m = (uint64_t)((int64_t)fr[i] * fr[i] + (int64_t)fi[i] * fi[i]);
    if (m < 4000) {
      continue;
    }
    int32_t v = ((log2_q8(m << 16) - 28 * 256) * 771 >> 16) + 46; /* dB over -46 */
    int x = fx_of(f0 + 12 * log2_q8((uint64_t)i << 16)) >> 8;
    v = v * H / 46;
    if (v > 0 && x >= 4 && x < 236 && v > h[x]) {
      h[x] = (uint8_t)(v > H ? H : v);
    }
  }
  for (int i = 0; i < 2; i++) {
    int x = fx_of(note_of_inc(i ? ui_k.ib : ui_k.ia)) >> 8;
    uint16_t c = i ? COL_B : COL_A;
    if (x < 4) { /* below hearing: it points out of the ruler */
      for (int j = 0; j < 5; j++) {
        rect(1 + j, base - 14 - i * 14 - j, 1, 2 * j + 1, c);
      }
      continue;
    }
    x = x > 235 ? 235 : x;
    rect(x, base - H, 1, H + 4, c);
    for (int j = 0; j < 5; j++) {
      rect(x - j, base - H + 1 - j, 2 * j + 1, 1, c);
    }
  }
  for (int x = 4; x < 236; x++) {
    if (h[x]) {
      rect(x, base - h[x], 1, h[x], ui_on ? PAPER : MIDG);
    }
  }
}

/* ---- SCOPE: A across, B up; under it B over time. The colour: which one moves the beam there */
static uint16_t mover(int dx, int dy) {
  int t = dx + dy ? dy * 64 / (dx + dy) : 32;
  t = t * t * (192 - 2 * t) >> 12; /* eased, 0..64 */
  return t < 32 ? mix(COL_A, PAPER, t) : mix(PAPER, COL_B, t - 32);
}
#define FX(i) (PX(120) + wa[(i) & (NW - 1)] * 50 / 128)
#define FY(i) (PX(56) - wb[(i) & (NW - 1)] * 50 / 128)
static void figure(int from, int n, int flat, uint16_t fc) {
  static const uint8_t SHADE[4] = {3, 5, 9, 15};
  for (int pass = flat ? 3 : 0; pass < 4; pass++) { /* the slow, bright parts last */
    int px = FX(from), py = FY(from);
    for (int i = from + 1; i <= from + n; i++) {
      int x = FX(i), y = FY(i), v = (iabs(x - px) + iabs(y - py)), step = iabs(x - FX(i - 1)) + iabs(y - FY(i - 1));
      if (v < 280 && i < from + n) {
        continue;
      }
      if (flat) {
        stroke(px, py, x, y, 256, fc, 15);
      } else {
        int e = step > 4000 ? 0 : step > 2000 ? 1 : step > 1000 ? 2 : 3;
        if (e == pass) {
          int dx = 0, dy = 0;
          for (int z = i - 3; z < i + 3; z++) {
            dx += iabs(FX(z + 1) - FX(z)), dy += iabs(FY(z + 1) - FY(z));
          }
          stroke(px, py, x, y, 360, mover(dx, dy), SHADE[e]);
        }
      }
      px = x, py = y;
    }
  }
}
static int scope_n(void) { return ui_rt < 0 && ui_q > 2 ? NW * 2 / ui_q : NW; } /* off a ratio: two cycles of B */
static void scope_top(void) {
  rect(0, 0, SCREEN_W, 115, BG);
  page_dots();
  if (ui_rt >= 0) {
    char s[8] = "";
    cat_int(s, RATIO[ui_rt].p), cat(s, ":"), cat_int(s, RATIO[ui_rt].q);
    text(2, 0, s, PAPER, FONT_BIG);
  }
  rect(67, 56, 107, 1, HAIR);
  rect(120, 3, 1, 107, HAIR);
  for (int i = -10; i <= 10; i++) {
    int l = i % 5 ? 1 : 3, m = i % 5 ? 2 : 4;
    rect(120 + i * 5, 56 - l, 1, 2 * l + 1, HAIR);
    rect(120 - l, 56 + i * 5, 2 * l + 1, 1, HAIR);
    rect(120 + i * 5, 110, 1, m, MIDG);
    rect(68 - m, 56 + i * 5, m, 1, MIDG);
  }
  text(48, 48, "B", COL_B, FONT_SMALL);
  text(180, 97, "A", COL_A, FONT_SMALL);
  int n = scope_n();
  if (ui_rt < 0) { /* it turns: where it was, faintly */
    waves(ui_drift - 0x06000000u);
    figure(0, n, 1, RGB(40, 42, 48));
  }
  waves(ui_drift);
  figure(0, n, 0, 0);
  int q = (int)((now_t >> 16) * (uint32_t)n >> 16);
  dot(FX(q), FY(q));
}
static void scope_wave(void) {
  const int wy = 145;
  int n = scope_n();
  rect(0, 115, SCREEN_W, 60, BG);
  rect(6, wy, 228, 1, HAIR);
  for (int i = 0; i <= 20; i++) {
    int l = i % 5 ? 1 : 3;
    rect(6 + i * 228 / 20, wy - l, 1, 2 * l + 1, HAIR);
  }
#define WX(i) (PX(7) + (i) * (226 * 256) / n)
#define WY(i) (PX(wy) - wb[(i) & (NW - 1)] * 25 / 128)
  static const uint8_t SHADE[4] = {4, 6, 10, 15};
  for (int i = 0; i < n; i++) {
    int s = iabs(WY(i + 1) - WY(i)) * n / NW, e = s > 2600 ? 0 : s > 1300 ? 1 : s > 700 ? 2 : 3, dx = 0, dy = 0;
    for (int z = i - 3; z < i + 3; z++) {
      dx += iabs(FX(z + 1) - FX(z)), dy += iabs(FY(z + 1) - FY(z));
    }
    stroke(WX(i), WY(i), WX(i + 1), WY(i + 1), 360, mover(dx, dy), SHADE[e]);
  }
  int q = (int)((now_t >> 16) * (uint32_t)n >> 16);
  for (int y = wy - 27; y < wy + 28; y += 3) {
    rect(WX(q) >> 8, y, 1, 1, PAPER);
  }
  dot(WX(q), WY(q));
}

/* ---- WAVE A, WAVE B: where it starts, where TIMBRE takes it, and how far it is now */
static int32_t wave_shown;
static void one_wave(int x0, int w, int y0, int h, const osc_t *k, int i, int thick, uint16_t c) { /* a cycle and a bit */
  int py = 0;
  for (int x = 0; x <= w; x++) {
    uint32_t ph = (uint32_t)x * (0xFFFFFFFFu / (uint32_t)w);
    int32_t s = i ? osc(ph, 0, 0, k, 3, H_ANY, k->wave[1], k->to[1]) : osc(ph, 0, 0, k, 0, H_ANY, k->wave[0], k->to[0]);
    int y = PX(y0) - s * h / 128;
    if (x) {
      stroke(PX(x0 + x - 1), py, PX(x0 + x), y, thick, c, 15);
    }
    py = y;
  }
}
static int wave_sum(int i) { return ui_k.timb[i] + ui_k.symm[i]; }
static void wave_k(osc_t *k, int i, int32_t t) {
  *k = (osc_t){.am = {32768, 32768}};
  k->wave[i] = (uint8_t)wave_of(&patch, i), k->to[i] = (uint8_t)way_of(&patch, i), k->timb[i] = t;
  k->symm[i] = t ? ui_k.symm[i] : 0;
  edges(k, i, 1);
  ready(k);
}
static void wave_track(int i) { /* the way from one to the other: as far as the knob says, and now */
  int at = 64 + 112 * patch.timb[i] / 100, now = 64 + 112 * clamp(ui_k.timb[i], 0, 15500) / 15500;
  rect(56, 45, 128, 23, BG);
  rect(64, 56, 113, 1, MIDG);
  for (int x = 0; x <= 4; x++) {
    rect(64 + x * 28, 53, 1, 7, MIDG);
  }
  rect(64, 55, at - 64 + 1, 3, i ? COL_B : COL_A);
  if (iabs(now - at) > 1) { /* (the pins') */
    rect(at < now ? at : now, 56, iabs(now - at), 1, PAPER);
  }
  dot(PX(now), PX(56));
}
static void wave_now(int i) {
  osc_t k;
  rect(0, 86, SCREEN_W, 89, BG);
  rect(4, 130, 232, 1, HAIR);
  wave_k(&k, i, 0);
  one_wave(4, 232, 130, 38, &k, i, 256, MIDG);
  wave_k(&k, i, ui_k.timb[i]);
  k.symm[i] = ui_k.symm[i];
  ready(&k);
  one_wave(4, 232, 130, 38, &k, i, 440, i ? COL_B : COL_A);
  wave_shown = wave_sum(i);
}
static void draw_wave(int i) {
  osc_t k;
  rect(0, 0, SCREEN_W, 86, BG);
  title(i ? "WAVE B" : "WAVE A", i ? COL_B : COL_A);
  wave_k(&k, i, 0);
  one_wave(6, 44, 56, 14, &k, i, 256, PAPER);
  wave_k(&k, i, 15500);
  one_wave(190, 44, 56, 14, &k, i, 256, PAPER);
  wave_track(i);
  wave_now(i);
}

/* ---- GATE: how much it lets through, on HOME's ruler */
static int32_t gate_shown = -1;
static uint8_t gate_r; /* whose DEPTH KNOB4 turns; 0: the deepest pin's */
static int gate_row(void) {
  int by = R_FN1, much = 0;
  for (int r = R_FN1; r < ROWS && !gate_r; r++) {
    if (iabs(patch.pin[r][C_GT]) > much) {
      much = iabs(patch.pin[r][C_GT]), by = r;
    }
  }
  return gate_r = gate_r ? gate_r : (uint8_t)by;
}
static void corners(int x, int y, int w, int h);
static void gate_sum(void) { /* everything that opens it, one after the other, up to all the way (the white mark) */
  static const char *const SHORT[ROWS] = {"A", "B", "F1", "F2", "SU", "FX", "ST", "BL", "MX", "VE", "WH", "AF"};
  const int X = 76, W = 128;
  int me = gate_row(), n = 0, wide = 0;
  for (int r = R_FN1; r < ROWS; r++) {
    if (patch.pin[r][C_GT] || r == me) {
      n++, wide += text_width(ROW_S[r], FONT_SMALL) + 8;
    }
  }
  int x = X, at = X + W * patch.open / 100, lit = vo[lead].stage != 0;
  rect(X, 30, 160, 1, HAIR);
  rect(X, 28, at - X, 5, MIDG);
  for (int pass = 0; pass < 2; pass++) { /* what opens it, then what closes it again */
    for (int r = R_FN1; r < ROWS; r++) {
      int d = patch.pin[r][C_GT], v = lit ? vo[lead].src[r] / 100 * d * W / 32768 : 0;
      if (v && (v < 0) == pass) {
        int to = clamp(at + v, X, X + 160);
        if (pass) {
          rect(to, 28, at - to, 5, BG);
          rect(to, 30, at - to, 1, row_col(r));
        } else {
          rect(at, 28, to - at, 5, row_col(r));
          rect(at, 28, 1, 5, BG);
        }
        at = to;
      }
    }
  }
  rect(X + W, 25, 1, 11, WHITE);
  for (int r = R_FN1; r < ROWS; r++) {
    if (patch.pin[r][C_GT] || r == me) {
      const char *t = wide > 128 ? SHORT[r] : ROW_S[r];
      int w = text_width(t, FONT_SMALL);
      text(x + 2, 6, t, patch.pin[r][C_GT] ? row_col(r) : MIDG, FONT_SMALL);
      if (r == me) {
        corners(x - 1, 5, w + 5, 18);
      }
      x += w + (wide > 128 ? n > 6 ? 0 : 5 : 9);
    }
  }
}
static void draw_gate(void) {
  const int y0 = 44, H = 110;
  rect(0, 0, SCREEN_W, 175, BG);
  title("GATE", PAPER);
  gate_sum();
  ruler_scale(y0 + H, y0);
  for (int i = 0; i < 4; i++) {
    for (int x = 4; x < 236; x += 4) {
      rect(x, y0 + i * H / 4, 1, 1, HAIR);
    }
  }
  int32_t lamp = gate_shown = ui_on ? vo[lead].lamp >> 8 : patch.open * 32767 / 100;
  static const uint16_t AT[3] = {4000, 11000, 32767};
  int mode = patch.gmode;
  for (int c = 0; c < 4; c++) {
    int32_t v = c == 3 ? lamp : AT[c];
    if (v < 40) {
      continue;
    }
    int32_t fc = 69 * 256 + 12 * (log2_q8((uint64_t)gate_f(mode, v) << 16) - 2817), g = mode == G_LPF ? 0 : (log2_q8((uint64_t)v << 16) - 15 * 256) * 2;
    int py = 0, mx = clamp(fx_of(fc) >> 8, 5, 234);
    for (int x = 4; x < 236; x++) {
      int32_t n = NOTE_30 + (x - 4) * 27238 / 232, e = clamp((n - fc) * 2 / 12, -14 * 256, 14 * 256); /* (f / fc)^2, log2 */
      int32_t w = e >= 0 ? (256 + (e & 255)) << (e >> 8) : (256 + (e & 255)) >> -(e >> 8);
      int32_t lg = mode == G_VCA ? g : g - 2 * (log2_q8((uint64_t)(256 + w) << 8)); /* two poles */
      int y = PX(y0 + 3) - (int)(((int64_t)lg * 771 * H / 48) >> 8);                 /* 48 dB down to the foot */
      y = y > PX(y0 + H) ? PX(y0 + H) : y;
      if (x > 4 && !(y >= PX(y0 + H) && py >= PX(y0 + H))) {
        stroke(PX(x - 1), py, PX(x), y, c == 3 ? 460 : 256, c == 3 ? PAPER : HAIR, 15);
      }
      py = y;
      if (c == 3 && x == mx) {
        gate_shown = lamp;
      }
    }
    if (c == 3) {
      int32_t lg = mode == G_VCA ? g : g - 512;
      int y = clamp(PX(y0 + 3) - (int)(((int64_t)lg * 771 * H / 48) >> 8), 0, PX(y0 + H)), by = -1, much = 0;
      for (int r = R_FN1; r < ROWS; r++) {
        if (iabs(patch.pin[r][C_GT]) > much) {
          much = iabs(patch.pin[r][C_GT]), by = r;
        }
      }
      if (by >= 0) { /* what opens it, in its colour */
        dashes(mx, y0 - 2, mx, y0 + H, row_col(by));
      }
      dot(PX(mx), y);
    }
  }
}

/* ---- FUNC: a hill with its measures, and a ball that goes over it */
static uint32_t hill_ms(int v) { return time_q10(v) / 1024u; }
static int32_t hill(int i, int32_t t, int32_t r, int32_t h, int32_t f) { /* its height at t, all in one unit */
  int32_t x = t < r ? (int32_t)((uint32_t)t * 4096u / (uint32_t)r) * 8 : t < r + h ? 32767 : t < r + h + f ? 32767 - (int32_t)((uint32_t)(t - r - h) * 4096u / (uint32_t)f) * 8 : 0;
  return fn_shape(clamp(x, 0, 32767), curve_now(i));
}
static void hill_parts(int i, int width, int32_t *r, int32_t *h, int32_t *f) { /* RISE and FALL over a width, in 1/64 px */
  const voice_t *v = &vo[lead];
  const uint8_t *k = patch.fn[i], *t = v->stage ? v->tm[i] : k; /* (with the pins on RISE and FALL) */
  uint32_t a = time_q10(t[0]) >> 6, b = time_q10(t[1]) >> 6, sum = a + b, by = (time_q10(k[0]) >> 6) + (time_q10(k[1]) >> 6); /* (16 a ms) */
  int w = width * 64;
  if (sum < by) { /* shorter than the knobs say: so it looks */
    while (by > 60000u) {
      by >>= 1, sum >>= 1, a >>= 1, b >>= 1;
    }
    w = clamp((int32_t)(sum * 64u / by), 5, 64) * width;
    sum = a + b;
  }
  *h = patch.fn[i][3] == M_HOLD ? w / 4 : 0;
  w = patch.fn[i][3] == M_CYCLE ? w * 47 / 100 : w * 92 / 100 - *h;
  while (sum > 60000u) {
    a >>= 1, sum = a + b / 2, b >>= 1;
  }
  *r = clamp((int32_t)(a * (uint32_t)w / (sum ? sum : 1)), 64, w - 64), *f = w - *r;
}
static void dim_line(int x0, int x1, int y, const char *t) { /* a measure, as on a drawing */
  int w = text_width(t, FONT_SMALL), m = (x0 + x1) / 2;
  rect(x0, y - 5, 1, 11, MIDG);
  rect(x1, y - 5, 1, 11, MIDG);
  if (x1 - x0 > w + 18) {
    rect(x0, y, m - w / 2 - 3 - x0, 1, PAPER);
    rect(m + w / 2 + 3, y, x1 - m - w / 2 - 3, 1, PAPER);
    text(m - w / 2, y - 8, t, PAPER, FONT_SMALL);
  } else {
    rect(x0, y, x1 - x0, 1, PAPER);
    text(clamp(m - w / 2, 2, 238 - w), y + 6, t, PAPER, FONT_SMALL);
  }
  for (int i = 0; i < 4 && x1 - x0 > 9; i++) {
    rect(x0 + 1 + i, y - i / 2, 1, i / 2 * 2 + 1, PAPER);
    rect(x1 - 1 - i, y - i / 2, 1, i / 2 * 2 + 1, PAPER);
  }
}
static void draw_func(int i) {
  static const int8_t ICON[3][8] = {{0, 14, 10, 0, 34, 14, 34, 14}, {0, 14, 9, 0, 24, 0, 34, 14}, {0, 14, 6, 0, 17, 14, 23, 0}};
  const int y = 44, H = 92, X = 6, W = 228;
  int mode = patch.fn[i][3];
  rect(0, 0, SCREEN_W, 175, BG);
  title(i ? "FUNC 2" : "FUNC 1", COL_F);
  for (int m = 0; m < 3; m++) {
    const int8_t *p = ICON[m];
    int x = 112 + m * 42, on = m == mode;
    for (int j = 0; j < 3; j++) {
      stroke(PX(x + p[j * 2]), PX(13 + p[j * 2 + 1]), PX(x + p[j * 2 + 2]), PX(13 + p[j * 2 + 3]), on ? 460 : 256, on ? COL_F : MIDG, 15);
    }
    if (m == 2) {
      stroke(PX(x + 23), PX(13), PX(x + 34), PX(27), on ? 460 : 256, on ? COL_F : MIDG, 15);
    }
  }
  int32_t r, h, f;
  hill_parts(i, W, &r, &h, &f);
  int32_t per = r + h + f;
  rect(X, y + H, W, 1, MIDG);
  int py = PX(y + H);
  for (int x = 1; x <= W; x++) {
    int32_t t = x * 64;
    t = mode == M_CYCLE ? t % per : t;
    int v = PX(y + H) - hill(i, t, r, h, f) * (H - 6) / 128;
    for (int k = (v >> 8) + 3; k < y + H; k++) {
      if ((x + k) % 6 == 0) {
        rect(X + x, k, 1, 1, HAIR);
      }
    }
    stroke(PX(X + x - 1), py, PX(X + x), v, 460, COL_F, 15);
    py = v;
  }
  int xr = X + r / 64, xh = X + (r + h) / 64, xf = X + per / 64;
  dashes(xr, y + 6, xr, y + H, MIDG);
  dim_line(X, xr, y + H + 11, "RISE");
  dim_line(xh, xf, y + H + 11, "FALL");
  const voice_t *v = &vo[lead];
  int32_t at = 0, x = v->fn[i] >> 12; /* 0..4096 */
  if (v->fs[i] == 1) {
    at = (int32_t)((uint32_t)r * (uint32_t)x >> 12);
  } else if (v->fs[i] == 2) {
    at = r + (int32_t)(((int64_t)h * (now_t >> 20)) >> 12);
  } else if (v->fs[i] == 3) {
    at = r + h + (int32_t)((uint32_t)f * (uint32_t)(4096 - x) >> 12);
  }
  int top = PX(y + H) - hill(i, at, r, h, f) * (H - 6) / 128;
  disc(PX(X) + at * 4 + 300, top - 1400, 1500, BG);
  disc(PX(X) + at * 4 + 300, top - 1400, 1280, v->fs[i] ? WHITE : MIDG);
}
static void draw_logic(void) { /* both over one time; under them what comes of them */
  static const char *const RN[2] = {"SUM", "MAX"};
  rect(0, 0, SCREEN_W, 175, BG);
  title("LOGIC", COL_F);
  uint32_t t1 = time_q10(patch.fn[0][0]) + time_q10(patch.fn[0][1]), t2 = time_q10(patch.fn[1][0]) + time_q10(patch.fn[1][1]);
  uint32_t off = patch.trig2 == T_EOR ? time_q10(patch.fn[0][0]) : patch.trig2 == T_EOC ? t1 : 0, all = t1 > t2 + off ? t1 : t2 + off;
  int32_t u[2][2];
  for (int i = 0; i < 2; i++) { /* in 1/4096 of it all */
    for (int k = 0; k < 2; k++) {
      u[i][k] = (int32_t)((time_q10(patch.fn[i][k]) >> 4) * 256u / ((all >> 8) + 1)) + 1;
    }
  }
  int32_t o = (int32_t)((off >> 4) * 256u / ((all >> 8) + 1));
  for (int g = 0; g < 3; g++) {
    int y = 60 + g * 46;
    rect(44, y, 190, 1, HAIR);
    int py[2] = {PX(y), PX(y)};
    if (!g) {
      text(4, y - 24, "FN1", COL_F, FONT_SMALL);
      text(4, y - 6, "FN2", mix(BG, COL_F, 20), FONT_SMALL);
    } else {
      text(4, y - 8, RN[g - 1], COL_F, FONT_SMALL);
    }
    for (int x = 0; x <= 188; x++) {
      int32_t t = x * 4096 / 180, a = hill(0, t, u[0][0], 0, u[0][1]) * patch.amount[0] / 100;
      int32_t b = t < o ? 0 : hill(1, t - o, u[1][0], 0, u[1][1]) * patch.amount[1] / 100;
      int32_t v[2] = {g == 0 ? a : g == 1 ? clamp(a + b, -32767, 32767) : a > b ? a : b, b};
      for (int k = 0; k < (g ? 1 : 2); k++) {
        int yy = PX(y) - v[k] * 19 / 128;
        if (x) {
          stroke(PX(44 + x), py[k], PX(45 + x), yy, g ? 440 : 330, k ? mix(BG, COL_F, 20) : COL_F, 15);
        }
        py[k] = yy;
      }
    }
  }
}

/* ---- RANDOM: a float on the water, a ball on the stairs, balls through pins; under each what it gave lately */
#define RHIST 68
static volatile int8_t rnd_hist[3][RHIST]; /* audio(): one more each ~59 ms */
static volatile uint32_t rnd_hist_w;
static void draw_random(int all) { /* all: with the names and the scales; else only the pictures and the traces */
  static const char *const RS[3] = {"FLUX", "STEP", "BELL"};
  rect(0, all ? 0 : 38, SCREEN_W, all ? 175 : 134, BG);
  if (all) {
    title("RANDOM", COL_R);
  }
  for (int c = 0; c < 3; c++) {
    mid(4 + c * 80, 72, 106, RS[c], COL_R, FONT_SMALL);
    for (int y = 40; c && y < 172; y += 4) {
      rect(c * 80, y, 1, 2, HAIR);
    }
  }
  const voice_t *v = &vo[lead];
  { /* the water stands as high as FLUX is */
    int lvl = rnd_flux * 14 / 32768;
    uint32_t t = now_t * 3;
    for (int l = 0; l < 3; l++) {
      int py = 0;
      for (int i = 0; i <= 72; i += 2) {
        int y = PX(82 + l * 9 - lvl) - (sine((uint32_t)i * 90000000u + t + (uint32_t)l * 900000000u) >> (6 + l / 2));
        if (i) {
          stroke(PX(2 + i), py, PX(4 + i), y, l ? 256 : 440, l ? mix(BG, COL_R, l == 1 ? 18 : 10) : COL_R, 15);
        }
        py = y;
      }
    }
    int y = PX(82 - lvl) - (sine(36u * 90000000u + t) >> 6) - 1200;
    stroke(PX(40), y, PX(45), y - PX(18), 330, PAPER, 15);
    disc(PX(40), y, 1500, BG);
    disc(PX(40), y, 1280, WHITE);
  }
  { /* as many stairs as STEPS */
    int n = v->stage && v->stairs ? v->stairs : clamp(patch.rnd[1], 2, 16), w = 70 * 256 / n, up = 48 * 256 / (n - 1), on = ((v->step + 32767) * (n - 1) + 32767) / 65534;
    int bx = 0, by = 0;
    for (int s = 0; s < n; s++) {
      int x = PX(85) + s * w, y = PX(100) - s * up;
      stroke(x, y, x + w, y, 440, COL_R, 15);
      if (s < n - 1) {
        stroke(x + w, y, x + w, y - up, 300, mix(BG, COL_R, 18), 15);
      }
      if (s == on) {
        bx = x + w / 2, by = y;
      } else if (n <= 8) {
        ring(x + w / 2, y - 1100, 860, 620, MIDG, 15);
      }
    }
    int r = n <= 8 ? 1280 : 900;
    disc(bx, by - r - 160, r, WHITE);
  }
  { /* the pile: the last draws of BELL */
    for (int r = 0; r < 4; r++) {
      for (int k = 0; k <= r + 1; k++) {
        disc(PX(200) + (2 * k - r - 1) * 1280, PX(44 + r * 7), 290, MIDG);
      }
    }
    int b = clamp((v->bell + 32768) * BINS >> 16, 0, BINS - 1);
    for (int i = 0; i < BINS; i++) {
      for (int k = 0; k < bell_bin[i]; k++) {
        disc(PX(170 + i * 10), PX(100) - k * 1540, 690, k == bell_bin[i] - 1 && i == b ? WHITE : COL_R);
      }
    }
    for (int i = 0; i <= BINS; i++) {
      rect(165 + i * 10, 72, 1, 31, HAIR);
    }
    rect(165, 103, 71, 1, MIDG);
  }
  uint32_t w = rnd_hist_w;
  for (int c = 0; c < 3; c++) {
    int x = 5 + c * 80, py = 0;
    rect(x, 170, 68, 1, MIDG);
    for (int i = 0; i <= 8; i++) {
      rect(x + i * 17 / 2, 171, 1, i % 4 ? 1 : 3, MIDG);
    }
    for (int i = 0; i < RHIST; i++) {
      int y = PX(147) - rnd_hist[c][(w + (uint32_t)i) % RHIST] * 36;
      if (i) {
        stroke(PX(x + i - 1), py, PX(x + i), c ? py : y, 380, COL_R, 15);
        if (c && y != py) {
          stroke(PX(x + i), py, PX(x + i), y, 256, mix(BG, COL_R, 18), 15);
        }
      }
      py = y;
    }
  }
}

/* ---- PINS: a matrix. The rows move the columns */
static int pin_count(void) {
  int n = 0;
  for (int r = 0; r < ROWS; r++) {
    for (int c = 0; c < COLS; c++) {
      n += patch.pin[r][c] != 0;
    }
  }
  return n;
}
static uint16_t to_col(int c) {
  return c < 3 || c == C_AB || c == C_SA ? COL_A : c < 6 || c == C_BA || c == C_SB ? COL_B : c >= C_R1 && c <= C_F2 ? COL_F : c == C_V1 || c == C_V2 ? COL_F : c >= C_RT && c <= C_SP ? COL_R : MIDG;
}
static const char *fx_label(int c) { /* the effect's knob, "" with none on */
  int ty = fx_type(patch.fx[0]);
  return ty ? FLABEL[ty][c - C_X1 + 1] : "";
}
static void corners(int x, int y, int w, int h) { /* the cursor */
  for (int i = 0; i < 4; i++) {
    int r = i & 1, b = i >> 1;
    rect(r ? x + w - 4 : x, b ? y + h - 1 : y, 4, 1, WHITE);
    rect(r ? x + w - 1 : x, b ? y + h - 4 : y, 1, 4, WHITE);
  }
}
static void board_dots(int face) { /* the faces, the brighter ones have pins; the last: what works on all of it */
  rect(196, 3, 44, 3, BG);
  for (int i = 0; i <= FACES; i++) {
    int any = 0;
    for (int r = 0; r < ROWS; r++) {
      for (int c = i * FACE; c < COLS && c < i * FACE + FACE; c++) {
        any |= patch.pin[r][c];
      }
    }
    rect(238 - (FACES + 1 - i) * 7, i == face ? 3 : 4, i == face ? 4 : 2, 2, i == face || any ? PAPER : HAIR);
  }
}
static uint8_t told; /* PINS: the line under it is about the row (0) or the column */
#define PIN_X(c) (56 + (c) * 24)
#define PIN_MORE 235
static void draw_pins(void) { /* one face; at the right how many each row has on the others */
  static const struct {
    const char *name;
    uint8_t at, n;
    uint16_t c;
  } HEADS[] = {{"A", 0, 3, COL_A}, {"B", 3, 3, COL_B}, {"FN1", 7, 2, COL_F}, {"FN2", 9, 2, COL_F}, {"RANDOM", 11, 3, COL_R},
               {"CROSS", 14, 2, MIDG}, {"SKEW", 16, 2, MIDG}, {"CURVE", 19, 2, COL_F}, {"SEQ", 21, 7, MIDG}, {0, 28, 3, MIDG}};
  int face = cur_col / FACE, c0 = face * FACE, cols = COLS - c0 < FACE ? COLS - c0 : FACE;
  rect(0, 0, SCREEN_W, 175, BG);
  title("PINS", PAPER);
  text(72, 14, FACE_S[face], PAPER, FONT_SMALL);
  board_dots(face);
  int top = cur_row > 7 ? cur_row - 7 : 0;
  char s[12] = "";
  cat_int(s, pin_count()), cat(s, " IN");
  text(190 - text_width(s, FONT_SMALL), 2, s, MIDG, FONT_SMALL);
  for (unsigned i = 0; i < sizeof HEADS / sizeof HEADS[0]; i++) {
    int x = PIN_X(HEADS[i].at - c0) - 8, w = HEADS[i].n * 24 - 8;
    if (HEADS[i].at / FACE == face) {
      mid(x, w, 32, HEADS[i].name ? HEADS[i].name : FNAME[fx_type(patch.fx[0])], HEADS[i].c, FONT_SMALL);
      rect(x, 47, w, 1, HEADS[i].c);
    }
  }
  for (int c = 0; c < cols; c++) {
    char b[3];
    const char *n = c0 + c >= C_X1 ? fx_label(c0 + c) : "";
    b[0] = n[0], b[1] = n[0] ? n[1] : 0, b[2] = 0;
    text(PIN_X(c) - 8, 50, b[0] ? b : COL_S[c0 + c], c0 + c == cur_col ? WHITE : MIDG, FONT_SMALL);
    rect(PIN_X(c), 69, 1, 104, c0 + c == cur_col ? MIDG : HAIR);
  }
  for (int i = 0; i < 8; i++) {
    int r = top + i, w = r > R_B ? 20 + (cols - 1) * 24 : face ? 0 : 140, y = 75 + i * 13, many = 0;
    text(2, y - 8, ROW_S[r], w ? row_col(r) : HAIR, FONT_SMALL);
    if (w) {
      rect(44, y, w, 1, r == cur_row ? MIDG : HAIR);
    }
    for (int c = 0; c < COLS; c++) {
      many += c / FACE != face && patch.pin[r][c];
    }
    for (int k = 0; k < many && k < 4; k++) {
      disc(PX(218 + k * 6) + 128, PX(y) + 128, 560, row_col(r));
    }
  }
  text(220, 50, "+", MIDG, FONT_SMALL); /* the other faces */
  for (int i = 0; i < 4 && (top || cur_row < 8); i++) { /* more, that way */
    if (top < 4) {
      rect(PIN_MORE - i, 174 - i, 2 * i + 1, 1, MIDG);
    }
    if (top) {
      rect(PIN_MORE - i, 60 + i, 2 * i + 1, 1, MIDG);
    }
  }
  for (int i = 0; i < 8; i++) {
    for (int c = 0; c < cols; c++) {
      int d = patch.pin[top + i][c0 + c], x = PX(PIN_X(c)) + 128, y = PX(75 + i * 13) + 128, r = 400 + iabs(d) * 11;
      if (d) {
        disc(x, y, r + 300, BG);
        ring(x, y, r, d < 0 ? r - 440 : -1, row_col(top + i), 15);
      }
    }
  }
  corners(PIN_X(cur_col - c0) - 9, 69 + (cur_row - top) * 13, 19, 13);
}
/* ---- EDIT held and a knob turned: everything that moves this knob */
static uint8_t wire_on, wire_c, wire_r = R_FN1;
static void draw_wire(void) {
  char s[16] = "";
  rect(0, 0, SCREEN_W, 175, BG);
  text(4, 0, wire_c >= C_X1 ? fx_label(wire_c) : DEST_S[wire_c], wire_c < C_LE ? to_col(wire_c) == MIDG ? PAPER : to_col(wire_c) : PAPER, FONT_BIG);
  cat_int(s, pin_count()), cat(s, " IN");
  text(236 - text_width(s, FONT_SMALL), 2, s, MIDG, FONT_SMALL);
  for (int r = R_FN1; r < ROWS; r++) {
    int i = r - R_FN1, x = i < 5 ? 6 : 126, y = 42 + i % 5 * 22, d = patch.pin[r][wire_c], m = x + 64;
    uint16_t c = d ? row_col(r) : MIDG;
    text(x + 2, y, ROW_S[r], c, FONT_SMALL);
    rect(m, y + 8, 41, 1, HAIR); /* DEPTH: from the middle, more to the right, less to the left */
    rect(m + 20, y + 4, 1, 9, MIDG);
    if (d) {
      int w = iabs(d) / 5;
      rect(d > 0 ? m + 20 : m + 20 - w, y + 7, w + 1, 3, c);
    }
    if (r == wire_r) {
      corners(x - 3, y - 1, 114, 19);
    }
  }
  int d = patch.pin[wire_r][wire_c];
  s[0] = d > 0 ? '+' : 0, s[1] = 0;
  cat_int(s, d);
  text(4, 156, "KNOB: FROM", MIDG, FONT_SMALL);
  text(124, 156, "PRESETS:", MIDG, FONT_SMALL);
  text(194, 156, d ? s : pin_count() >= PINS_MAX ? "FULL" : "OFF", d ? PAPER : MIDG, FONT_SMALL);
}

static void board_small(int on) { /* all of the pins; on: the lit face, 0 every one */
  for (int f = 0; f < FACES; f++) {
    static const uint8_t X[FACES] = {10, 58, 106, 154, 202};
    int cols = COLS - f * FACE < FACE ? COLS - f * FACE : FACE, in = !on || on == f + 1;
    text(X[f] - 2, 38, f == 0 ? "SOUND" : FACE_S[f], in ? PAPER : MIDG, FONT_SMALL);
    rect(X[f] - 3, 56, 6 * cols - 1, 1, in ? PAPER : HAIR);
    for (int r = 0; r < ROWS; r++) {
      int y = 64 + r * 9;
      rect(X[f] - 3, y, 6 * cols - 1, 1, HAIR);
      for (int c = 0; c < cols; c++) {
        int d = patch.pin[r][f * FACE + c];
        if (d) {
          ring(PX(X[f] + c * 6) + 128, PX(y) + 128, 560 + iabs(d) * 3, d < 0 ? 380 : -1, in ? row_col(r) : mix(BG, row_col(r), 14), 15);
        }
      }
    }
  }
}
/* ---- EDIT's last page: the whole board at once, with ROLL and CLEAR */
static void draw_tool(void) {
  rect(0, 0, SCREEN_W, 175, BG);
  title("ALL PINS", PAPER);
  board_dots(FACES);
  char s[12] = "";
  cat_int(s, pin_count()), cat(s, " IN");
  text(190 - text_width(s, FONT_SMALL), 14, s, MIDG, FONT_SMALL);
  dice_sync();
  board_small(dice_face);
}
/* ---- RANDOMIZE: every knob a throw may turn: the band: anywhere in there, by AMOUNT; the line: where it was; the dot:
 * where it fell. What WHAT leaves out, and what shapes the note, is dark */
static void draw_dice(void) {
  static const char *const NAME[4] = {"CROSS", "WAVE", "FUNC", "RND"};
  static const uint8_t N[4] = {2, 4, 6, 3}, AT[4] = {20, 60, 117, 198}, LO[4][3] = {{5, 0}, {0, 0}, {0, 35, 0}, {16, 0, 10}}, HI[4][3] = {{90, 70}, {90, 60}, {100, 83, 100}, {87, 71, 100}};
  int much = dice_much[dice_what];
  rect(0, 0, SCREEN_W, 175, BG);
  title("RANDOMIZE", PAPER);
  dice_sync();
  if (dice_what == D_DEPTH) { /* of the pins that are in */
    board_small(0);
    return;
  }
  for (int g = 0; g < 4; g++) {
    int in = dice_what == D_ALL || dice_what == D_CROSS + g;
    for (int i = 0; i < N[g]; i++) {
      int v[2], x = AT[g] + i * 13;
      uint16_t c = g == 2 ? COL_F : g == 3 ? COL_R : (g ? i > 1 : i) ? COL_B : COL_A;
      for (int k = 0; k < 2; k++) {
        const patch_t *q = k ? &dice_mid : &patch;
        v[k] = g == 0 ? q->amt[i] : g == 1 ? (i & 1 ? q->symm[i >> 1] : q->timb[i >> 1]) : g == 2 ? (i % 3 == 2 ? q->fn[i / 3][2] : q->fn[i / 3][i % 3] * 100 / 127) : i == 1 ? (q->rnd[1] - 2) * 100 / 14 : i ? q->rnd[2] : q->rnd[0] * 100 / 127;
      }
      int o = g == 1 ? i & 1 : i % 3, lo = LO[g][o], hi = HI[g][o], can = in && !(g == 2 && shapes(&dice_mid, i / 3)) && !(g == 3 && shapes(&dice_mid, 2));
      if (!g && !multiple(&dice_mid)) {
        lo = v[1] * 3 / 4, hi = clamp(v[1] + 8, 0, 100);
      }
      lo = v[1] + (lo - v[1]) * much / 100, hi = v[1] + (hi - v[1]) * much / 100;
      int y = PX(166) - v[0] * 104 * 256 / 100, w = PX(166) - v[1] * 104 * 256 / 100;
      c = can ? c : mix(BG, c, 12);
      rect(x, 62, 1, 105, HAIR);
      if (can) {
        rect(x - 3, 166 - hi * 104 / 100, 7, (hi - lo) * 104 / 100 + 1, mix(BG, c, 9));
      }
      rect(x - 4, w >> 8, 9, 1, MIDG);
      disc(PX(x) + 128, y, 800, c);
    }
    text(AT[g] + (N[g] - 1) * 13 / 2 - text_width(NAME[g], FONT_SMALL) / 2, 40, NAME[g], in ? PAPER : MIDG, FONT_SMALL);
  }
}
