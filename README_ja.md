# LISSAJOUS（リサージュ）

![LISSAJOUS](docs/card.png)

**M-VAVE FM-1用のコンプレックスオシレーターです。** 2つのオシレーターAとBが互いを変調し、その様子を画面が図形で描きます。テーマは「響きの数学、不確実性を視覚的に表現」です。

Buchlaのコンプレックスオシレーターにインスパイアされています。特定の楽器の複製や再現ではなく、Buchlaとは関係ありません。

制作：**oasi instruments**。土台は[foma](https://github.com/konsumer/foma)とFeluccaのプラットフォーム、ライセンスはGPL-3.0-onlyです。

- **ブラウザで試す**：<https://shipbuilding.github.io/lissajous-fm1/>
- **書き込む**：[The Firmware Hub](https://thefirmwarehub.com/firmware/lissajous/)か、上のページから（ChromeかEdge）
- **詳しい説明（英語）**：[README.md](README.md)
- **チートシート**（A4・1枚）：[PDF](docs/cheatsheet_ja.pdf)・[PNG](docs/cheatsheet_ja.png)（英語版：[PDF](docs/cheatsheet.pdf)・[PNG](docs/cheatsheet.png)）
- **デモ動画**：[YouTubeで見る](https://www.youtube.com/watch?v=e0TOLYV7T4E)

バージョン**1.0**。書き込みは自己責任でお願いします。

> **保存する前に：** LISSAJOUSで保存すると、**Nの保存データは消えます**（Nで保存すると、LISSAJOUSの保存データが消えます）。PRISMとPASCALは別の場所を使います。ほかのファームウェアも同じ場所を使うことがあるので、残したいデータは切り替える前に控えてください。

## まず鳴らす

1. 鍵盤を弾きます。HOMEに、AとB、互いへのかかり方が出ます。
2. `KNOB2`（A>B）と`KNOB3`（B>A）を回すと、図形と音が一緒に変わります。
3. `KNOB1`をゆっくり回すと、AとBが単純な比になる所で止まります。さらに2目盛りで先へ進みます。
4. もう一度`HOME`を押すとSCOPEです。横がA、縦がB、下が波形です。
5. `SEL`を押しながら`LFO`で、いまの画面の値をランダムに振ります。
6. `PRESETS`で音色を選びます。KRELL（4）は一度弾くと鳴り続け、DRONE（15）は弾かなくても鳴ります。

色は、何が動かしているかを表します。青はA、橙はB、緑はFUNC、黄はRANDOM、白はいまの値です。

## 画面

同じボタンをもう一度押すと、次の画面に進みます。

| ボタン | 画面 | 内容 |
|---|---|---|
| HOME | HOME → SCOPE → WAVE A → WAVE B → GATE | 2つの音程と変調、波形、ローパスゲート |
| ENV | FUNC 1 → FUNC 2 → LOGIC | 上がって下がる2つの動きと、その和（SUM）と大きいほう（MAX） |
| LFO | RANDOM → RANDOMIZE | 3種類の偶然（FLUX、STEP、BELL）と、音色を振る画面 |
| EDIT | PINS（5面）→ ALL PINS | 何が何を動かすか。32本まで |
| GLO | GLO → SYSTEM → TEMPO | 声の数、GLIDE、DRIVE、出力、同期、テンポの揺れ |
| FX（短く押す） | FX | 9種類のエフェクトから1つ |
| ARP | ARP | アルペジエーター |
| SEQ | SEQ（3画面） | 16ステップ、16パターン |

- `SELECT`でAからBへ、`ALGORITHM`でBからAへのかけ方（FM、AM、TIMBREとその組み合わせ）を選びます。
- どの画面でも、`EDIT`を押しながらノブを回すと、そのノブを動かすものを選べます。深さは`PRESETS`で、0にすると外れます。
- RANDOMIZEのROLLは、右で次、左で1つ前、0で元の音です。音程、ゲート、エフェクトは変えません。
- `FX`を押しながら白鍵で音色、黒鍵でパターン、POLY、ARP、LATCHを選びます。
- `SEL`を押しながらノブを回すと、細かく動きます。`SEL`＋`ARP`はLATCHです。
- `PLAY`でシーケンサーが動きます。止めて`REC`を押すと、弾いた鍵が順にステップになります。`SEL`だけを押すと休符です。

## 保存

`SAVE`を押し、`PRESETS`で場所を選び、もう一度`SAVE`で保存します（`SEL`で中止）。すぐに書き込み、音が約0.1秒途切れます。読み返して正しいときだけSAVED、書けなかったときはNOT SAVEDと出ます。`SEL`＋`SAVE`で工場出荷の音に戻します。

オクターブやパターンなどは自動で保存されますが、演奏が止まってからです。**電源を切る前に、音を止めて5秒ほど待ってください。**

## 戻す、起動しないとき

- ほかのファームウェアやM-VAVE公式のV15（ページのRescueタブ）は、LISSAJOUSからそのまま書き込めます。
- 起動しないときは、`OCT−`を押しながら電源を入れ、ページから書き込みます。

## ライセンス

GPL-3.0-onlyです。各部分の作者は[LICENSING.md](LICENSING.md)にあります。演奏部分、エフェクト、パターンは、同じ作者の[PRISM](https://github.com/shipbuilding/prism-fm1)から来ています。Buchla、M-VAVE、FM-1は各権利者のものです。このプロジェクトは、それらの会社が作ったものでも、認めたものでもありません。
