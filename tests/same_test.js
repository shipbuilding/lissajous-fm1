// is it still the sound of an older build?  node tests/same_test.js old.wasm: every sound, a note, then what differs (dB under the note; RANDOM and what turns by itself make some differ)
const { machine, BTN: B, ENC: E, SR, rms, level } = require("../tools/panel.js");
const W = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
const a = machine(process.argv[2]), b = machine(__dirname + "/../build/web/firmware.wasm");
const spec = (x) => { const o = []; for (let f = 65.4 / 2; f < 9000; f *= 1.122) { let e = 0; for (let h = 0; h < 3; h++) e += level(x, f * (1 + 0.04 * h)) ** 2; o.push(e); } return o; };
for (let p = 1; p <= 16; p++) {
  const x = [a, b].map((m) => { m.hold(B.FX, 1); m.keyRaw(W[p - 1], 1); m.keyRaw(W[p - 1], 0); m.hold(B.FX, 0); m.render(SR); m.key(57, 1); const y = m.render(SR * 0.7).slice(); m.key(57, 0); m.render(SR * 2); return y; });
  const d = x[0].map((v, i) => v - x[1][i]), s = x.map(spec), top = Math.max(...s[0]); let off = 0; s[0].forEach((v, i) => { if (v > top * 1e-4) off = Math.max(off, Math.abs(10 * Math.log10(v / (s[1][i] + 1e-12)))); });
  console.log(`P${p}: loudness ${(20 * Math.log10(rms(x[1]) / rms(x[0]))).toFixed(2)} dB, difference ${(20 * Math.log10(rms(d) / rms(x[0]) + 1e-9)).toFixed(0)} dB, bands apart up to ${off.toFixed(1)} dB`);
}
