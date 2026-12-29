/* the pins on what there is one of, from the inside: built with src/main.c in front and platform/web.c beside (tests/pins_test.sh) */
#include <stdio.h>
#include <string.h>
void web_boot(void);
void web_render(uint32_t);
void web_keys(uint32_t);
static int bad;
static void check(int ok, const char *t) { printf("%s %s\n", ok ? "ok  " : "FAIL", t), bad += !ok; }
static void start(int slot, int pat) {
  seq_play ? clock_stop() : (void)0;
  web_render(4096);
  patch = FACTORY[slot].p, pat_now = pat_next = (uint8_t)pat, pat_factory(pat);
  store.seq[0] = 127, clock_setup();
}
static int run(int blocks, int *lens, int *jumps, int *notes) { /* rounds; the lengths they had; a LENGTH that changed in the middle */
  int was = seq_pos, len = 0, rounds = 0, skip = 0;
  *jumps = *notes = 0;
  for (int i = 0; i < blocks; i++) {
    web_render(128);
    if (seq_pos != was) {
      if (seq_i == 1) {
        lens[rounds < 200 ? rounds++ : 199] = seq_len_now;
      } else if (len > 1 && seq_len_now != len) { /* (rounds of one step go by unseen) */
        ++*jumps;
      }
      len = seq_len_now, was = seq_pos, skip += seq_skip, *notes += !seq_skip;
    }
  }
  return rounds;
}
int main(void) {
  int L[200], j, n, r, lo = 99, hi = 0;
  char t[200];
  web_boot();
  for (int i = 0; i < 300; i++) web_render(1024);
  start(15, 0), patch.pin[R_BELL][C_LE] = 100, patch.rnd[2] = 100, clock_start();
  r = run(12000, L, &j, &n);
  for (int i = 0; i < r; i++) lo = L[i] < lo ? L[i] : lo, hi = L[i] > hi ? L[i] : hi;
  sprintf(t, "BELL on LENGTH: %d rounds, %d..%d steps long, changed inside a round %d times", r, lo, hi, j);
  check(r > 10 && lo >= 1 && lo < 8 && hi > 12 && !j, t);
  start(15, 0), pat_set_chance(0, 30), patch.pin[R_STEP][C_CH] = 100, clock_start();
  r = run(3000, L, &j, &n);
  int n2, late = 0;
  for (int k = 0; k < 6; k++) run(3000, L, &j, &n2), late += n2 == 0;
  sprintf(t, "STEP on CHANCE, RANDOM by the key: it comes back out of every silence (%d notes)", n);
  check(n > 5 && !late, t);
  start(15, 0), pat_set_chance(0, 0), patch.fn[1][0] = 90, patch.fn[1][1] = 90, patch.fn[1][3] = M_CYCLE, patch.pin[R_FN2][C_CH] = 100, clock_start();
  r = run(6000, L, &j, &n);
  sprintf(t, "FN2 round and round on CHANCE 0: %d notes", n);
  check(n > 10, t);
  start(15, 0), patch.pin[R_FN1][C_RA] = 100, patch.pin[R_FLUX][C_RO] = 100, patch.pin[R_STEP][C_RC] = 60, patch.pin[R_BELL][C_OC] = 60, patch.pin[R_FLUX][C_SG] = -100, clock_start();
  r = run(6000, L, &j, &n);
  check(n > 30, "RAND ROTATE RATCHET OCTAVE GATE all at once");
  clock_stop(), web_render(4096);
  /* every slow source into everything, each effect: it stays in bounds */
  int32_t o[512], pk = 0;
  for (int f = 0; f < F_COUNT; f++) {
    start(13, 0), patch.poly = 1;
    int k = 0;
    memset(patch.pin, 0, sizeof patch.pin);
    patch.fx[0] = (uint8_t)fx_type_val(f), patch.pin[R_FN1][C_GT] = 100, patch.pin[R_A][C_BFM] = 100, patch.pin[R_B][C_ATI] = 100;
    for (int c = C_R1; c < COLS; c++) patch.pin[R_FN1 + k++ % (ROWS - 2)][c] = (int8_t)(k & 1 ? 100 : -100);
    clock_start();
    for (int i = 0; i < 2000; i++) {
      web_keys(i & 512 ? 1 | 1 << 7 : 0);
      memset(o, 0, sizeof o), audio(o, 256);
      for (int q = 0; q < 512; q++) pk = iabs(o[q]) > pk ? iabs(o[q]) : pk;
      if (i % 8 == 0) web_render(1);
    }
    clock_stop();
  }
  sprintf(t, "%d pins, ten effects: peak %d", pin_count(), pk);
  check(pk > 3000 && pk <= 32767 && pin_count() >= 26, t);
  /* kept and read again: the same, 32 pins */
  memset(patch.pin, 0, sizeof patch.pin);
  for (int i = 0; i < 32; i++) patch.pin[R_FN1 + i % 10][C_BFM + i % 27] = (int8_t)(i * 6 - 100 ? i * 6 - 100 : 1);
  static __typeof__(store) was;
  store.patches[5] = patch, store.dis[3] = 77;
  memcpy(&was, &store, sizeof store), pack(), settings_save(box, BOX_N), memset(&store, 0x55, sizeof store);
  int e = unpack();
  sprintf(t, "%d bytes kept, %d pins, read again the same", (int)BOX_N, pin_count());
  check(!e && !memcmp(&was, &store, sizeof store) && pin_count() == 32, t);
  /* RANDOMIZE and ROLL: every sound, many throws: whole, what must stay stays, back again, the same again */
  int faults[6] = {0};
  for (int s = 0; s < 16; s++) {
    start(s, 0), dice_what = D_ALL, dice_face = 0, dice_much[0] = 100, dice_pins[0] = 16, dice_rest();
    patch_t first = patch, at7;
    for (int i = 1; i <= 80; i++) {
      i & 1 ? turn_dice(2, 1) : turn_tool(2, 1);
      patch_t q = patch;
      sane(&q);
      faults[0] += !same_patch(&q, &patch) || pin_count() > PINS_MAX;
      for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) {
        faults[1] += r < 2 && c >= C_GT && patch.pin[r][c];
        faults[1] += !in_tune(&first, r, c) && patch.pin[r][c] != first.pin[r][c];
      }
      faults[1] += patch.freq[0] != first.freq[0] || patch.freq[1] != first.freq[1] || patch.ring != first.ring || patch.open != first.open || patch.drive != first.drive || memcmp(patch.fx, first.fx, 4);
      if (i == 7) at7 = patch;
    }
    turn_tool(2, -99), turn_dice(2, -99), faults[2] += !same_patch(&patch, &first);
    turn_dice(2, 4), turn_tool(2, 3), faults[3] += !same_patch(&patch, &at7);
    dice_what = D_WAVE, turn_dice(2, 1), faults[3] += same_patch(&patch, &at7), turn_dice(2, -1), faults[3] += !same_patch(&patch, &at7);
    turn_tool(3, 2), faults[4] += pin_count() != 0, turn_tool(3, -2), faults[4] += !same_patch(&patch, &at7);
    patch.ring ^= 1, turn_dice(2, 1), faults[5] += dice_from.ring != (at7.ring ^ 1) || dice_n[D_WAVE] != 1 || dice_n[D_ALL];
  }
  sprintf(t, "1280 throws: bounds %d, pitch and level %d, back to 0 %d, the same again %d, CLEAR %d, a hand on a knob %d", faults[0], faults[1], faults[2], faults[3], faults[4], faults[5]);
  check(!(faults[0] | faults[1] | faults[2] | faults[3] | faults[4] | faults[5]), t);
  /* the GATE's KNOB4 is the pin's DEPTH */
  start(15, 0), page = PG_GATE, gate_r = 0;
  int g0 = gate_row();
  turn(3, -30, 1);
  int a = patch.pin[g0][C_GT];
  gate_r = R_FN2, turn(3, 25, 1);
  check(g0 == R_FN1 && a == 70 && patch.pin[R_FN2][C_GT] == 25 && patch.pin[R_FN1][C_GT] == 70, "GATE KNOB4: the DEPTH of the pin of the source chosen");
  /* the notes CHANCE left out: faint till they come again; the one that sounds: lit */
  start(15, 0), pat_set_chance(0, 50), pat_set_dir(0, W_FWD), page = PG_SEQ, clock_start();
  int wrong = 0, faint = 0, lit = 0;
  uint16_t miss = 0;
  for (int i = 0, was = -1; i < 6000; i++) {
    web_render(128);
    if (seq_pos != was && seq_pos >= 0) {
      int st = pat_at(0, seq_pos);
      was = seq_pos, miss = (uint16_t)((miss & ~(1 << st)) | seq_skip << st);
      web_render(1);
      wrong += miss != seq_miss;
      if (pat_note(0, st)) wrong += seq_col(seq_pos) != (seq_skip ? mix(BG, PAPER, 9) : COL_R), faint += seq_skip, lit += !seq_skip;
    }
  }
  clock_stop(), web_render(4096);
  for (int i = 0; i < pat_len(0); i++) wrong += seq_col(i) != PAPER;
  sprintf(t, "SEQ, CHANCE 50: %d lit, %d faint, %d wrong; all white when it stops", lit, faint, wrong);
  check(lit > 20 && faint > 20 && !wrong, t);
  return bad;
}
