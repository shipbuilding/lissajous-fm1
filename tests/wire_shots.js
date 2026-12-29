// the pins on a knob, the board's faces, the tracks:  node tests/wire_shots.js out-dir
const { machine, BTN: B, ENC: E, SR } = require("../tools/panel.js");
const out = process.argv[2] || "/tmp/s", m = machine(__dirname + "/../build/web/firmware.wasm"); let n = 0;
const s = (name) => { m.render(SR * 0.3); m.shot(`${out}/${String(n++).padStart(2, "0")}-${name}.png`); };
const wire = (k, list) => { m.hold(B.EDIT, 1); m.turn(k, 1); let at = 2; for (const [r, d] of list) { m.fine(k, r - 20); m.fine(k, r - 2); m.fine(E.PRESETS, d < 0 ? -1 : 1); m.render(SR * 0.3); if (d !== 50 && d !== -50) m.fine(E.PRESETS, d - (d < 0 ? -50 : 50)); at = r; } };
m.press(B.HOME); m.press(B.SEQ); m.press(B.SEQ); wire(E.K1, [[5, -60], [2, 30], [6, 50]]); s("wire"); m.hold(B.EDIT, 0); s("seq2");
m.press(B.PLAY); s("seq2-play"); m.press(B.SEQ); wire(E.K1, [[3, 40]]); m.hold(B.EDIT, 0); s("seq3"); m.press(B.SEQ); wire(E.K2, [[5, 50]]); m.hold(B.EDIT, 0); s("seq-len"); s("seq-len");
m.press(B.FX); wire(E.K4, [[5, 40]]); m.hold(B.EDIT, 0); s("fx"); m.press(B.HOME); s("home"); m.press(B.HOME); m.press(B.HOME);
m.press(B.ENV); m.press(B.HOME); wire(E.K2, [[2, 60], [5, -40]]); s("wire-ab"); m.hold(B.EDIT, 0); s("home-ab"); m.press(B.PLAY); m.key(60, 1); s("home-ab-key");
m.press(B.ENV); wire(E.K3, [[7, 50]]); m.hold(B.EDIT, 0); s("func"); m.key(60, 0);
for (let i = 0; i < 6; i++) { m.press(B.EDIT); s("pins" + i); }
