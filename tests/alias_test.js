// what of each wave is no partial of the note (mirror images, noise), dB under the note itself, on TWO SINES
const { machine, BTN: B, ENC: E, SR } = require("../tools/panel.js");
const m = machine(__dirname + "/../build/web/firmware.wasm"), W = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
m.hold(B.FX, 1); m.keyRaw(W[15], 1); m.keyRaw(W[15], 0); m.hold(B.FX, 0); m.press(B.ENV); m.press(B.HOME); m.fine(E.K4, 0);
for (let i = 0; i < 3; i++) m.press(B.HOME);
m.press(B.OCTUP); m.press(B.OCTUP);
const N = 16384;
function clean(k, f) { // k: key; f: B's Hz
  m.keyRaw(k, 1); m.render(SR * 0.3); const x = m.render(N); m.keyRaw(k, 0); m.render(SR);
  let tot = 0; const win = x.map((v, i) => v * (0.36 - 0.49 * Math.cos((2 * Math.PI * i) / N) + 0.14 * Math.cos((4 * Math.PI * i) / N) - 0.01 * Math.cos((6 * Math.PI * i) / N)));
  const re = Float64Array.from(win), im = new Float64Array(N);
  for (let i = 1, j = 0; i < N; i++) { let b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) [re[i], re[j]] = [re[j], re[i]]; }
  for (let l = 2; l <= N; l *= 2) for (let s = 0; s < l / 2; s++) { const c = Math.cos((2 * Math.PI * s) / l), d = -Math.sin((2 * Math.PI * s) / l);
    for (let i = s; i < N; i += l) { const j = i + l / 2, r = re[j] * c - im[j] * d, q = re[j] * d + im[j] * c; re[j] = re[i] - r; im[j] = im[i] - q; re[i] += r; im[i] += q; } }
  let on = 0, off = 0;
  for (let i = 8; i < N / 2; i++) { const p = re[i] ** 2 + im[i] ** 2, h = (i * SR) / N / f, d = Math.abs(h - Math.round(h)) * f; if (Math.round(h) === 1 && d < 15) on += p; if (d > 15 && i * SR / N < 16000) off += p; }
  return (10 * Math.log10(off / on)).toFixed(0);
}
const f = (k) => 440 * 2 ** ((53 + 24 + k - 12 - 69) / 12), row = (n) => console.log(n.padEnd(12), [7, 19, 26].map((k) => `${f(k).toFixed(0)} Hz ${clean(k, f(k))} dB`).join("   "));
row("SIN"); for (const n of ["TRI", "SAW", "SQU"]) { m.fine(E.K1, 1); row(n); } m.fine(E.K1, -3);
m.fine(E.K2, 100); for (const n of ["to FOLD", "to FLD2", "to SAW", "to SQU"]) { row(n); m.fine(E.K3, 1); }
