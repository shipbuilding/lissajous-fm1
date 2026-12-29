// every sound: level, that it ends, that it never clips or hangs:  node tests/sound_test.js
const { machine, BTN: B, ENC: E, SR, rms, peak, check, done } = require("../tools/panel.js");
const w = __dirname + "/../build/web/firmware.wasm", FULL = 32767 / 65536, db = (v) => (20 * Math.log10(v / FULL + 1e-9)).toFixed(1);
const m = machine(w);
for (let p = 1; p <= 16; p++) {
  if (p > 1) m.turn(E.PRESETS, 1);
  m.render(SR);
  let pk = 0, bad = 0, l = 0;
  for (const n of [53, 60, 67, 79]) {
    m.key(n, 1); const [L, R] = m.render2(SR * 0.8); m.key(n, 0);
    pk = Math.max(pk, peak(L), peak(R)); l = Math.max(l, rms(L), rms(R)); m.render(SR * 0.4);
    for (const v of L) if (!Number.isFinite(v)) bad++;
  }
  for (const n of [60, 64, 67, 71]) m.key(n, 1);
  const c = m.render2(SR), cp = Math.max(peak(c[0]), peak(c[1]));
  for (const n of [60, 64, 67, 71]) m.key(n, 0);
  m.render(SR * 12); const tail = rms(m.render(SR * 0.5)), dc = (() => { const x = m.render(SR * 0.5); let s = 0; for (const v of x) s += v; return Math.abs(s / x.length); })();
  const free = p === 4 || p === 15;
  check(!bad && l > FULL * 0.03 && pk <= FULL * 1.001 && cp <= FULL * 1.001 && (free ? tail > FULL * 0.001 : tail < FULL * 0.0005) , `P${p} peak ${db(pk)} rms ${db(l)} chord ${db(cp)} after 12 s ${db(tail)} dc ${db(dc)}`);
}
done();
