// GATE with its sources, RANDOMIZE, all of the pins:  node tests/dice_shots.js out-dir
const { machine, BTN: B, ENC: E, SR } = require("../tools/panel.js");
const out = process.argv[2] || "/tmp/s", m = machine(__dirname + "/../build/web/firmware.wasm"); let n = 0;
const s = (name) => { m.render(SR * 0.3); m.shot(`${out}/${String(n++).padStart(2, "0")}-${name}.png`); };
const gate = () => { m.press(B.ENV); m.press(B.HOME); for (let i = 0; i < 4; i++) m.press(B.HOME); };
const pick = (d) => m.turn(E.SELECT, d);
gate(); m.key(60, 1); s("gate"); m.fine(E.K4, -50); pick(1); s("gate-pick"); m.fine(E.K4, 50); s("gate-two"); pick(2); m.fine(E.K4, -40); m.key(60, 0); m.key(62, 1); s("gate-minus"); pick(1); m.fine(E.K4, 30); pick(1); m.fine(E.K4, 30); pick(1); m.fine(E.K4, 30); s("gate-many"); m.key(62, 0);
m.press(B.LFO); m.press(B.LFO); m.fine(E.K2, -40); s("dice-0"); m.fine(E.K2, 40); s("dice-40"); m.fine(E.K3, 1); s("dice-1"); m.fine(E.K2, 60); s("dice-100"); m.fine(E.K1, 2); s("dice-wave"); m.fine(E.K3, 1); s("dice-wave1"); m.fine(E.K1, 3); m.fine(E.K3, 1); s("dice-depth");
for (let i = 0; i < 6; i++) { m.press(B.EDIT); s("pins" + i); }
m.fine(E.K3, 1); s("tool-roll"); m.fine(E.K1, 5); m.fine(E.K3, 1); s("tool-fx"); m.fine(E.K1, -5); m.fine(E.K4, 1); s("tool-clear"); m.fine(E.K4, 1); s("tool-clear-all"); m.fine(E.K4, -2); s("tool-back");
m.press(B.HOME); s("home"); m.press(B.HOME); m.press(B.HOME); m.hold(B.SEL, 1); m.press(B.LFO); m.hold(B.SEL, 0); s("throw-here");
