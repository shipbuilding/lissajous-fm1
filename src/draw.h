/* SPDX-License-Identifier: GPL-3.0-only */
/* drawing with soft edges, in integers: places are Q8 pixels */

#define BG RGB(9, 10, 12)
#define PAPER RGB(236, 233, 222) /* what sounds, what is now, the values */
#define HAIR RGB(52, 55, 60)     /* scales */
#define MIDG RGB(126, 130, 136)  /* names, explanations, what has no effect */
#define COL_A RGB(80, 180, 255)
#define COL_B RGB(255, 140, 60)
#define COL_F RGB(120, 235, 140) /* the functions */
#define COL_R RGB(255, 215, 80)  /* chance */
static uint16_t row_col(int r) { /* what moves gives the colour */
  return r == R_A ? COL_A : r == R_B ? COL_B : r >= R_FLUX && r <= R_BELL ? COL_R : r <= R_OR ? COL_F : PAPER;
}

static uint32_t isqrt32(uint32_t v) {
  uint32_t r = 0, b = 1u << 30;
  while (b > v) {
    b >>= 2;
  }
  while (b) {
    if (v >= r + b) {
      v -= r + b, r = (r >> 1) + b;
    } else {
      r >>= 1;
    }
    b >>= 2;
  }
  return r;
}
static uint16_t mix(uint16_t p, uint16_t q, int a) { /* a 0..32: from p to q */
  int r = (p >> 11) * (32 - a) + (q >> 11) * a, g = (p >> 5 & 63) * (32 - a) + (q >> 5 & 63) * a, b = (p & 31) * (32 - a) + (q & 31) * a;
  return (uint16_t)((r >> 5) << 11 | (g >> 5) << 5 | b >> 5);
}

/* a stroke, w wide (Q8), a 0..15 strong. Its far end is left to the next one, so a chain has no knots */
static void stroke(int x0, int y0, int x1, int y1, int w, uint16_t c, int a) {
  int sw = iabs(y1 - y0) > iabs(x1 - x0), t;
  if (sw) {
    t = x0, x0 = y0, y0 = t, t = x1, x1 = y1, y1 = t;
  }
  if (x1 < x0) {
    t = x0, x0 = x1, x1 = t, t = y0, y0 = y1, y1 = t;
  }
  if (x1 == x0) {
    return;
  }
  int g = ((y1 - y0) * 4096) / (x1 - x0), g8 = g / 16;
  w += (w * ((g8 * g8) >> 8)) * 106 >> 16;
  for (int i = (x0 + 128) >> 8, e = (x1 + 128) >> 8; i < e; i++) {
    int y = y0 + (int)(((int64_t)(i * 256 - x0) * g) >> 12), lo = y - w / 2, hi = lo + w;
    for (int j = (lo + 128) >> 8; j * 256 - 128 < hi; j++) {
      int p = hi < j * 256 + 128 ? hi : j * 256 + 128, q = lo > j * 256 - 128 ? lo : j * 256 - 128, v = ((p - q) * a + 128) >> 8;
      if (sw) {
        shade(j, i, c, v);
      } else {
        shade(i, j, c, v);
      }
    }
  }
}
/* a ring from r0 to r1, or with r0 < 0 a disc */
static void ring(int cx, int cy, int r1, int r0, uint16_t c, int a) {
  for (int y = (cy - r1 - 128) >> 8; y <= (cy + r1 + 384) >> 8; y++) {
    for (int x = (cx - r1 - 128) >> 8; x <= (cx + r1 + 384) >> 8; x++) {
      int dx = x * 256 - cx, dy = y * 256 - cy, d = (int)isqrt32((uint32_t)(dx * dx + dy * dy));
      int o = clamp(r1 + 128 - d, 0, 256), i = r0 < 0 ? 256 : clamp(d - r0 + 128, 0, 256);
      shade(x, y, c, (o * i >> 8) * a >> 8);
    }
  }
}
#define PX(v) ((v) * 256)
static void disc(int cx, int cy, int r, uint16_t c) { ring(cx, cy, r, -1, c, 15); }
static void dot(int cx, int cy) { /* now */
  disc(cx, cy, 1000, BG);
  disc(cx, cy, 760, WHITE);
}
static void dashes(int x0, int y0, int x1, int y1, uint16_t c) { /* straight ones */
  for (int i = 0; i < (x1 - x0) + (y1 - y0); i += 4) {
    rect(x1 > x0 ? x0 + i : x0, x1 > x0 ? y0 : y0 + i, 1 + (x1 > x0), 1 + (x1 <= x0), c);
  }
}
static void arrow_head(int x, int y, int dx, int dy, int s, uint16_t c) { /* the tip at x, y; dx, dy: the way it goes */
  int n = (int)isqrt32((uint32_t)(dx * dx + dy * dy)) + 1;
  dx = dx * 256 / n, dy = dy * 256 / n;
  for (int k = 0; k < 2; k++) {
    int e = k ? s / 2 : -s / 2;
    for (int z = 0; z <= 8; z++) { /* a fan from the tip */
      int f = e * z / 8;
      stroke(x, y, x - (dx * s >> 8) - (dy * f >> 8), y - (dy * s >> 8) + (dx * f >> 8), 256, c, 15);
    }
  }
}

static void cat(char *d, const char *s) {
  while (*d) {
    d++;
  }
  while ((*d++ = *s++)) {
  }
}
static void cat_int(char *d, int v) {
  char n[12];
  format_int(n, v);
  cat(d, n);
}
static void mid(int x, int w, int y, const char *s, uint16_t c, int font) { text(x + (w - text_width(s, font)) / 2, y, s, c, font); }

/* log2 of a Q16 number, Q8 */
static int32_t log2_q8(uint64_t v) {
  int n = -16;
  while (v >> 17) {
    v >>= 1, n++;
  }
  while (v && !(v >> 16)) {
    v <<= 1, n--;
  }
  int32_t m = (int32_t)((v & 0xFFFF) >> 8);
  return (n + 16) * 256 + m + ((m * (256 - m) * 88) >> 16);
}
/* the frequency ruler, 30 Hz .. 14 kHz over 232 px: a note's place (Q8 note; Q8 px) */
#define NOTE_30 5760
static int fx_of(int32_t note) { return PX(4) + (int)((int64_t)(note - NOTE_30) * 232 * 256 / 27238); }
static int32_t note_of_inc(uint32_t inc) { return 69 * 256 + 12 * (log2_q8((uint64_t)inc << 16) - 256 * 25 - 90); } /* 440 Hz: 2^25.354 */
