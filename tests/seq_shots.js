// SEQ with CHANCE, as it plays:  node tests/seq_shots.js out-dir
const { machine, BTN: B, ENC: E, SR } = require("../tools/panel.js");
const out = process.argv[2] || "/tmp/s", m = machine(__dirname + "/../build/web/firmware.wasm");
m.press(B.SEQ); m.shot(`${out}/0.png`); m.press(B.SEQ); m.fine(E.K1, -40); m.press(B.SEQ); m.press(B.SEQ); m.press(B.PLAY); m.render(SR * 3);
for (let i = 1; i < 6; i++) { m.render(SR * 0.29); m.shot(`${out}/${i}.png`); }
m.press(B.PLAY); m.render(SR); m.shot(`${out}/6.png`);
