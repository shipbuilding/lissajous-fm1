// the panel: what each control does to the sound, to the pins and to what is kept
const { machine, BTN: B, ENC: E, SR, rms, level, check, done } = require("../tools/panel.js");
const w = __dirname + "/../build/web/firmware.wasm", m = machine(w);
const home = () => { m.press(B.ENV); m.press(B.HOME); };
const go = (p) => { m.hold(B.FX, 1); m.keyRaw([0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26][p - 1], 1); m.keyRaw([0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26][p - 1], 0); m.hold(B.FX, 0); m.render(SR * 2); };
const note = (n, t = 0.6) => { m.key(n, 1); m.render(SR * 0.1); const x = m.render(SR * t); m.key(n, 0); m.render(SR * 3); return x.map((v, i) => v * (1 - Math.cos((2 * Math.PI * i) / x.length))); };
const lv = (x, f) => 20 * Math.log10(level(x, f) + 1e-9);
go(16); home();
let x = note(60);
check(lv(x, 130.81) - lv(x, 261.63) > 40, `TWO SINES: B alone, its octave ${(lv(x, 261.63) - lv(x, 130.81)).toFixed(0)} dB`);
x = note(69);
check(lv(x, 220) - lv(x, 215) > 30 && lv(x, 220) - lv(x, 225) > 30, "A4 plays B at 220.0 Hz");
m.fine(E.K2, 50); x = note(60);
check(lv(x, 392.4) - lv(x, 130.81) > -25, `A>B 50, FM: a partial at B+A ${(lv(x, 392.4) - lv(x, 130.81)).toFixed(0)} dB`);
const one = x; m.fine(E.K3, 50); x = note(60);
let d = 0; for (const h of [1, 2, 3, 5, 7, 9]) d = Math.max(d, Math.abs(lv(x, 130.81 * h) - lv(one, 130.81 * h)));
check(d > 4, `B>A on top of it changes the partials (up to ${d.toFixed(0)} dB)`);
const homes = m.area(0, 0, 240, 114);
for (const [n, e] of [["SELECT", E.SELECT], ["ALGORITHM", E.ALGORITHM]]) {
  const seen = new Set(); for (let i = 0; i < 7; i++) { m.turn(e, 1); seen.add(m.area(e === E.SELECT ? 145 : 70, 34, e === E.SELECT ? 168 : 95, 92)); }
  check(seen.size === 7, `${n}: seven ways, seen on HOME (${seen.size})`);
}
// the light stop at a ratio
go(16); home(); const at = m.area(60, 0, 180, 30); m.turn(E.K1, 1); check(m.area(60, 0, 180, 30) === at, "A FREQ: one slow detent stays at 2:1"); m.turn(E.K1, 1); m.turn(E.K1, 1); check(m.area(60, 0, 180, 30) !== at, "three leave it");
// save, and it is there after a restart
go(16); home(); m.press(B.HOME); m.press(B.HOME); m.fine(E.K2, 40); const mine = note(60); m.saveSound(); const st = m.store();
check(st.length > 1000, `kept ${st.length} bytes`);
const m2 = machine(w, st); m2.key(60, 1); m2.render(SR * 0.1); const y = m2.render(SR * 0.6).map((v, i, a) => v * (1 - Math.cos((2 * Math.PI * i) / a.length))); m2.key(60, 0);
check(Math.abs(rms(y) / rms(mine) - 1) < 0.05 && Math.abs(lv(y, 392.4) - lv(mine, 392.4)) < 1.5, "the same sound after a restart");
// SAVE while it plays: in the flash at once, not when it is silent again; the power goes 0.3 s later
for (const [what, on, off] of [["a key", () => m.key(60, 1), () => m.key(60, 0)], ["SEQ", () => m.press(B.PLAY), () => m.press(B.PLAY)]]) {
  go(2); m.press(B.ENV); m.press(B.HOME); m.fine(E.K2, what === "SEQ" ? 7 : -9); on(); m.render(SR); const was = Buffer.from(m.store());
  m.press(B.SAVE); m.press(B.SAVE); m.render(SR * 0.3); const now = Buffer.from(m.store()); check(!was.equals(now), `SAVE while ${what} plays: kept within 0.3 s`);
  const m3 = machine(w, now); check(m3.area(60, 176, 119, 230) === (off(), m.render(SR * 3), m.area(60, 176, 119, 230)), "and A>B is the same after a restart");
}
// GATE open: it sounds with no key; closed again: silent
go(16); home(); for (let i = 0; i < 4; i++) m.press(B.HOME); m.fine(E.K3, 60); m.render(SR); check(rms(m.render(SR * 0.3)) > 0.01, "GATE 60: a drone"); m.fine(E.K3, -100); m.render(SR * 3); check(rms(m.render(SR * 0.3)) < 1e-5, "GATE 0: silent");
// HOLD keeps, a new key takes over, HOLD off lets go
m.press(B.GLO); m.fine(E.K4, 1); m.key(60, 1); m.key(60, 0); m.render(SR * 4); check(rms(m.render(SR * 0.3)) > 0.01, "HOLD keeps the note"); m.fine(E.K4, -1); m.render(SR * 5); check(rms(m.render(SR * 0.3)) < 1e-5, "HOLD off lets it go");
// SEQ and ARP
go(2); m.press(B.PLAY); const s1 = m.render(SR * 4); check(rms(s1) > 0.01, "SEQ plays"); m.press(B.PLAY); m.render(SR * 6); check(rms(m.render(SR * 0.3)) < 1e-5, "and stops");
m.press(B.ARP); m.key(60, 1); m.key(67, 1); check(rms(m.render(SR * 2)) > 0.01, "ARP plays"); m.key(60, 0); m.key(67, 0); m.render(SR * 6); check(rms(m.render(SR * 0.3)) < 1e-5, "and stops");
// WAVE A, WAVE B: four waves, four ways; B alone, heard
go(16); home(); for (let i = 0; i < 3; i++) m.press(B.HOME);
const part = (h) => { const x = note(60, 0.4), f = lv(x, 130.81); return h.map((n) => (lv(x, 130.81 * n) - f).toFixed(0)).join(" "); };
const ws = []; for (let i = 0; i < 4; i++) { ws.push(part([2, 3])); m.fine(E.K1, i < 3 ? 1 : -3); }
check(new Set(ws).size === 4, `WAVE of B: partials 2 and 3, dB: ${ws.join(" | ")}`);
m.fine(E.K2, 100); const ys = []; for (let i = 0; i < 4; i++) { ys.push(part([2, 3])); m.fine(E.K3, 1); }
check(new Set(ys).size === 4 && ys[2] === ws[2] , `TIMBRE 100 to FOLD FLD2 SAW SQU: ${ys.join(" | ")}`);
// what the betas before kept:  node tests/ui_test.js beta3.store beta4.store (made by tests/keep.js)
done();
