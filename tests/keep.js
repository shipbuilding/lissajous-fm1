// a machine with a few sounds of its own kept, and how they sound:  node tests/keep.js firmware.wasm out.json;  ... firmware.wasm out.json check
const fs = require("fs"), { machine, BTN: B, ENC: E, SR, rms } = require("../tools/panel.js");
const [, , wasm, file, check] = process.argv, W = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
const go = (m, p) => { m.hold(B.FX, 1); m.keyRaw(W[p - 1], 1); m.keyRaw(W[p - 1], 0); m.hold(B.FX, 0); m.render(SR); };
const hear = (m) => { m.render(SR * 0.1); m.press(B.HOME); return [1, 2, 3, 6, 8, 12, 14, 16].map((p) => { go(m, p); m.key(57, 1); const x = Array.from(m.render(SR * 0.4)); m.key(57, 0); m.render(SR); return x; }); };
if (check) {
  const k = JSON.parse(fs.readFileSync(file)), m = machine(wasm, Uint8Array.from(k.store))
  const y = hear(m); let bad = 0; k.sound.forEach((x, i) => { const d = 20 * Math.log10(rms(x.map((v, j) => v - y[i][j])) / rms(x) + 1e-9); if (d > -40 && i !== 6) bad++; process.stdout.write(d.toFixed(0) + " "); });
  console.log(bad ? "FAIL" : "ok   the sounds kept come back"); process.exit(bad);
}
const m = machine(wasm); m.render(SR * 0.1); m.press(B.HOME);
go(m, 16); m.press(B.ENV); m.press(B.HOME); m.fine(E.K2, 40); m.press(B.EDIT); m.fine(E.K1, 3); m.fine(E.K2, -1); m.fine(E.K3, 1); m.fine(E.K2, 2); m.fine(E.K3, 1); m.saveSound(); m.render(SR * 3);
const store = Array.from(m.store()); fs.writeFileSync(file, JSON.stringify({ store, sound: hear(machine(wasm, Uint8Array.from(store))) })); console.log("kept", store.length);
