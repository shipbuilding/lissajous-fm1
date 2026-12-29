# LISSAJOUS

![LISSAJOUS](docs/card.png)

**A complex oscillator for the M-VAVE FM-1.** Two oscillators, A and B, bend each other, and the screen draws what they do
to one another: the maths of sound, and its uncertainty, made visible.

A bends B through FM, AM and TIMBRE; B bends A back. Two functions of time and a source of chance move the rest, through
up to 32 pins. B sounds through a low-pass gate. 16 sounds, an arpeggiator, a 16-step sequencer and nine effects.

Inspired by Buchla's complex oscillators. It is not a copy or an emulation of any instrument, and it is not affiliated
with or endorsed by Buchla.

By **oasi instruments**. Made with [foma](https://github.com/konsumer/foma) on Felucca's platform. GPL-3.0-only.

- **Try it in your browser**: <https://shipbuilding.github.io/lissajous-fm1/> (the same firmware, compiled to WebAssembly)
- **Install it**: from [The Firmware Hub](https://thefirmwarehub.com/firmware/lissajous/), or from the page above, in Chrome or Edge
- **Japanese manual**: [README_ja.md](README_ja.md)
- **Cheat sheet** (one A4 page): [PDF](docs/cheatsheet.pdf) · [PNG](docs/cheatsheet.png) · Japanese: [PDF](docs/cheatsheet_ja.pdf) · [PNG](docs/cheatsheet_ja.png)
- **Watch the demo**: [LISSAJOUS on YouTube](https://www.youtube.com/watch?v=e0TOLYV7T4E)

Version **1.0**. Installing firmware is at your own risk.

> **Before you save:** saving in LISSAJOUS erases what **N** has saved, and N erases what LISSAJOUS has saved. PRISM and
> PASCAL keep theirs elsewhere. See [Saved data](#installing-leaving-rescue).

## First sounds

1. Play a key. HOME shows A, B and what each does to the other.
2. Turn `KNOB2` (A>B) and `KNOB3` (B>A): the figure and the sound bend together.
3. Turn `KNOB1` slowly: A's pitch stops at simple ratios to B. Two more detents go on.
4. Press `HOME` again for SCOPE: A across, B up, the wave below.
5. Hold `SEL` and press `LFO`: a throw of the dice for the page you are on.
6. `PRESETS` picks another sound. KRELL (4) plays on by itself after one key; DRONE (15) sounds with none.

Colours say what moves a thing: blue is A, orange is B, green the functions, yellow chance. White is the value now.

## The pages

The same button again goes to its next page.

| Button     | Page      | KNOB1  | KNOB2   | KNOB3  | KNOB4  |
| ---------- | --------- | ------ | ------- | ------ | ------ |
| HOME       | HOME      | A FREQ | A>B     | B>A    | B FREQ |
| HOME ×2    | SCOPE     | A FREQ | A>B     | B>A    | B FREQ |
| HOME ×3    | WAVE A    | WAVE   | TIMBRE  | TO     | SKEW   |
| HOME ×4    | WAVE B    | WAVE   | TIMBRE  | TO     | SKEW   |
| HOME ×5    | GATE      | MODE   | RING    | GATE   | DEPTH  |
| ENV        | FUNC 1    | RISE   | FALL    | CURVE  | MODE   |
| ENV ×2     | FUNC 2    | RISE   | FALL    | CURVE  | MODE   |
| ENV ×3     | LOGIC     | AMT 1  | AMT 2   | TRIG 2 |        |
| LFO        | RANDOM    | RATE   | STEPS   | SPREAD | CLOCK  |
| LFO ×2     | RANDOMIZE | WHAT   | AMOUNT  | ROLL   |        |
| EDIT       | PINS      | FROM   | TO      | PIN    | DEPTH  |
| EDIT ×6    | ALL PINS  | FACE   | PINS    | ROLL   | CLEAR  |
| GLO        | GLO       | VOICES | GLIDE   | DRIVE  | HOLD   |
| GLO ×2     | SYSTEM    | OUTPUT | SYNC    |        |        |
| GLO ×3     | TEMPO     | LOW    | HIGH    | BY     | EVERY  |
| FX (a tap) | FX        | TYPE   | (effect) | (effect) | MIX |
| ARP        | ARP       | MODE   | RATE    | OCTAVE | GATE   |
| SEQ        | SEQ       | TEMPO  | LENGTH  | GATE   | DIR    |
| SEQ ×2     | SEQ 2     | CHANCE | ROTATE  | RATCHET | OCTAVE |
| SEQ ×3     | SEQ 3     | RAND   |         |        |        |

`SELECT` picks how A bends B: FM, AM, TIMBRE or any sum of them. `ALGORITHM` picks how B bends A, in the same way. On GATE,
`SELECT` picks the source whose DEPTH `KNOB4` sets. With `SEL` held, a knob moves finely.

- **WAVE A, WAVE B**: a wave to start from (SIN, TRI, SAW, SQU), and TIMBRE, which bends it towards TO: FOLD, FLD2, SAW or
  SQU. SKEW makes it lopsided (not SAW).
- **GATE**: LPG (loudness and brightness together), VCA or LPF. RING is how long it rings. GATE holds it open by itself: a
  drone.
- **FUNC 1, FUNC 2**: a rise and a fall, 1 ms to 6.6 s each. ONCE, HOLD (while the key is down) or CYCLE.
- **LOGIC**: the SUM and the MAX of the two functions. TRIG 2 starts the second by the KEY, at the end of the first's rise
  (EOR) or at the end of its cycle (EOC).
- **RANDOM**: three kinds of chance at once. FLUX drifts, STEP takes one of 2 to 16 steps, BELL stays mostly near the
  middle. CLOCK is KEY, BEAT, 16TH, EOC or FREE.

## Pins: what moves what

12 sources (A, B, FN1, FN2, SUM, MAX, FLUX, STEP, BELL, VELO, WHEEL, AFTER) meet 31 destinations on five faces: SOUND, MOD,
SHAPE, SEQ and FX. Up to 32 pins. A and B themselves go only to FM, AM and TIMBRE.

- **From any page**: hold `EDIT` and turn a knob to choose what moves that knob; `PRESETS` sets the DEPTH, 0 takes it out.
- **By keys**: hold `EDIT` and press two keys, one in the lower half (from) and one in the upper (to). The last white key
  goes to the next face.
- **ALL PINS**: ROLL throws a face's pins again, CLEAR empties it.

## Randomize

WHAT is ALL, CROSS, WAVE, FUNC, RND or DEPTH; AMOUNT is how far it may go. Turn ROLL right for the next throw, left for the
one before, back to 0 for the sound as it was. `SEL` + `LFO` throws only the page you are on.

It leaves pitch, the gate and the effect alone, and throws again when the result is too loud or off pitch.

## Arpeggiator, sequencer, tempo

- **ARP**: UP, DOWN, UPDN, RAND, ORDER; 1/4 to 1/32 with triplets; 1–4 octaves. `SEL` + `ARP` is LATCH, `SEL` + `KNOB2` the
  tempo.
- **SEQ**: 16 patterns of up to 16 steps; on its pages `PRESETS` picks the pattern. `PLAY` starts and stops. A key held while
  it plays transposes it from C4. DIR is FWD, REV, PING or WALK.
- **REC**, when stopped: each key is a step, `SEL` alone a rest, `REC` again ends.
- The step sounding is yellow; one that CHANCE left out is faint.
- **ARP or SEQ**, never both: the one started last plays.
- **TEMPO**: with BY at WALK, the tempo drifts between LOW and HIGH. SYNC EXT follows the MIDI clock.

## FX

Tap `FX` for the page. One effect at a time: DELAY, TAPE, REVERB, SHIMMER, CRUSH, PHASER, CHORUS, FLANGER or PAN.

Hold `FX` and press a key: the 16 white keys pick the sounds, the black ones patterns 1–8 (9–16 while one of those plays),
then POLY, ARP and LATCH.

## Saving

`SAVE` asks where: `PRESETS` picks the place, `SAVE` again is yes, `SEL` is no. It is written at once, and the sound stops for
about 0.1 s. SAVED appears only after it has been read back; if it could not be written, it says NOT SAVED.

The octave, the patterns and other settings are saved by themselves, but only after the playing has stopped. **Wait about
five seconds in silence before you switch off.**

| With SEL held | Does                                |
| ------------- | ----------------------------------- |
| SAVE          | load this place's factory sound     |
| PRESETS (SEQ) | copy the pattern to another         |
| REC           | empty the pattern                   |
| ARP           | LATCH on or off                     |
| LFO           | a throw for the page you are on     |

## The sounds

1 THREE TWO · 2 BONGO · 3 GLASS · 4 KRELL · 5 FOLD BASS · 6 CROSS FM · 7 SLOW FIGURE · 8 RING CLOCK · 9 SQUARE MIND ·
10 BIRDS · 11 WOOD · 12 SAW BRASS · 13 SUB HARMONY · 14 NOISE FIELD · 15 DRONE · 16 TWO SINES

## Output, MIDI

- **OUTPUT** (`GLO` twice): LINE, or MOD for a modular rig (+12 dB into a limiter). The FM-1's own output stage sets the
  voltage either way.
- `OCT−` / `OCT+`: ±2 octaves.
- **MIDI in** over USB and the TRS jack: notes, pitch bend (±2), CC 74 (B's TIMBRE), CC 71 (A>B), and velocity, mod wheel and
  channel pressure as pin sources. Notes go out over USB.

## Installing, leaving, rescue

- **Install**: from the page above (Chrome or Edge, USB), or `./fm1 flash` from a computer.
- **Leave it**: install any other firmware, or M-VAVE's V15 (the page's Rescue tab), from LISSAJOUS.
- **Rescue**: hold `OCT−` while switching on, then install from the page.
- **Saved data**: LISSAJOUS keeps its sounds, patterns and settings in the last 4 KB of the settings area of Felucca's flash
  layout. **N uses the whole area, so saving in one erases what the other has saved.** PRISM and PASCAL use the beginning of
  the area. Other firmwares may use the same place too: back up what you want to keep before you switch.

## Building

Only Docker is needed (on Apple Silicon, turn on Docker Desktop's Rosetta for x86_64/amd64 emulation):

```sh
./fm1 dev     # http://localhost:8000: the emulator, the installer, the rescue; rebuilds on every save
./fm1 build   # build/web/ and build/lissajous-VERSION.fwsc
./fm1 flash   # install the build over USB (python3 on the computer)
```

The firmware is `src/`; what it can call is `platform/fm1.h`. See [docs/foma.md](docs/foma.md) for the platform. The tests in
`tests/` play the emulator build through its panel, in Node: `node tests/ui_test.js`, `node tests/sound_test.js`.

## License and credits

GPL-3.0-only (`LICENSE`); the parts and their authors are in [LICENSING.md](LICENSING.md). LISSAJOUS stands on foma
(konsumer), Felucca's platform (Leo Kuroshita, Hügelton Instruments), SLOOP (isod89) and Dinghy (zvenson). Its player, effects
and patterns come from [PRISM](https://github.com/shipbuilding/prism-fm1), by the same author. Every sound is computed; there
are no sound files.

"Buchla", "M-VAVE" and "FM-1" belong to their owners. This project is not made or endorsed by them.
