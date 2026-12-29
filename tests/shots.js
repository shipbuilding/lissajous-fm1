// every page as a PNG, with a key held:  node tests/shots.js out-dir
const { machine, BTN: B, ENC: E, SR } = require("../tools/panel.js");
const out = process.argv[2] || "/tmp/s", w = __dirname + "/../build/web/firmware.wasm";
const m = machine(w); let n = 0;
const s = (name) => { m.render(SR * 0.4); m.shot(`${out}/${String(n++).padStart(2, "0")}-${name}.png`); };
s("home-idle"); m.key(60, 1); s("home"); m.key(60, 0);
m.press(B.HOME); m.key(60, 1); s("scope"); m.press(B.HOME); s("wave-a"); m.fine(E.K3, 2); m.fine(E.K2, 45); s("wave-a-saw"); m.fine(E.K3, 1); s("wave-a-squ"); m.fine(E.K2, -45); m.fine(E.K3, -3);
m.press(B.HOME); s("wave-b"); m.fine(E.K1, 1); m.fine(E.K3, 3); m.fine(E.K4, 30); s("wave-b-tri-squ"); m.fine(E.K1, 1); m.fine(E.K3, -2); s("wave-b-saw-fld2"); m.fine(E.K1, -2); m.fine(E.K3, -1); m.fine(E.K4, -30);
m.press(B.HOME); s("gate"); m.key(60, 0);
m.key(60, 1); m.press(B.ENV); s("fn1"); m.press(B.ENV); s("fn2"); m.press(B.ENV); s("logic"); m.key(60, 0);
m.press(B.LFO); s("random"); m.press(B.EDIT); s("pins"); m.fine(E.K2, 2); m.fine(E.K1, 4); m.fine(E.K3, 1); m.fine(E.K4, -20); m.fine(E.K2, 5); m.fine(E.K1, -1); m.fine(E.K3, 1); s("pins-mod"); m.press(B.HOME); s("home-mod"); m.key(60, 1); m.press(B.ENV); s("func-mod"); m.key(60, 0);  m.press(B.GLO); s("glo"); m.press(B.GLO); s("out"); m.press(B.GLO); s("tempo");
m.press(B.ARP); m.key(60, 1); m.key(64, 1); m.key(67, 1); s("arp"); m.key(60, 0); m.key(64, 0); m.key(67, 0);
m.press(B.SEQ); m.press(B.PLAY); s("seq"); m.press(B.SEQ); s("seq2"); m.press(B.PLAY);
m.press(B.FX); s("fx"); m.hold(B.FX, 1); m.render(SR); s("keymap"); m.hold(B.FX, 0);
m.press(B.HOME); m.press(B.SAVE); s("save"); m.press(B.SEL);
for (let p = 1; p < 16; p++) { m.turn(E.PRESETS, 1); m.render(SR); m.key(60, 1); s("p" + (p + 1)); m.key(60, 0); }
