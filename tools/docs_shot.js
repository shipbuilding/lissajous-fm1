// The pictures in docs/: card.png (SCOPE, a 2:3 figure that bends itself) and home.png.
//   node tools/docs_shot.js docs [firmware.wasm]
const { machine, BTN: B, ENC: E, SR } = require("./panel.js");
const out = process.argv[2] || "docs", wasm = process.argv[3] || __dirname + "/../build/web/firmware.wasm";
const times = (n, f) => { for (let i = 0; i < n; i++) f(); };
{ // sound 16, TWO SINES: A:B 2:3, A>B 5 through FM and AM, B>A 60, B's SKEW 70
  const m = machine(wasm);
  m.press(B.ENV); m.press(B.HOME);
  m.hold(B.FX, 1); m.keyRaw(26, 1); m.keyRaw(26, 0); m.hold(B.FX, 0); m.render(SR);
  times(3, () => m.turn(E.SELECT, 1));
  m.fine(E.K1, -1); m.fine(E.K1, 1); // off 2:1, then down to 2:3 (SEL held: 1/128 of a semitone a detent)
  m.fine(E.K1, -Math.round((3072 + 1797) / 2));
  m.fine(E.K2, 5); m.fine(E.K3, 60);
  times(3, () => m.press(B.HOME)); m.fine(E.K4, 70);
  times(3, () => m.press(B.HOME)); m.render(SR * 0.5);
  m.shot(`${out}/card.png`);
}
{
  const m = machine(wasm);
  m.press(B.ENV); m.press(B.HOME); m.key(60, 1); m.render(SR * 0.25);
  m.shot(`${out}/home.png`);
}
