# 用例の表（v1.2.11）の材料とスクリプト

`dict/addy_use.bin`（バージョン 6、48,598,280 バイト）を作るのに使ったものです。v1.2.10 の材料（`../usage_v1210/`）も一緒に使います。

| フォルダー | 中身 |
|---|---|
| `text/` | 用例文 189,342 文（7 回分。x・y・z・v・a・b・c で始まるファイル）。`clean.py` と `drop.py` を通したあとのもの |
| `assoc/` | 語どうしの関係の一覧（3,750 語） |
| `classes/` | 内容語の種類（`cats.tsv`、31,912 語）と、分け方の説明（`bunrui.md`） |
| `guides/` | 用例文・一覧を書くときの手引き |
| `misread/` | まちがえやすい読みの表（`src/ime_core/MisreadData.inc`）を作るもの |
| `scripts/` | 表を作る・重みを学習する・測るスクリプト |

## 手順
作業用のフォルダー（スクリプトの中の `N`）に全部置いて動かしました。**パスは作業したときのまま** なので、もう一度使うときは直してください。

1. `clean.py`、`drop.py`：用例文の書き方をそろえる → `text/`
2. `pipe3.ps1`：次をまとめて行う
   1. `txprep2.py`・`txchunk.py`・`mkalone.py`・`mknoun.py`・`mkwords.py`：材料を 10 個に分け、文の一部・1 文節・名詞・辞書の語も作る（読みは `reader.cpp` で付ける）
   2. `mkunits.py`（`reader3.cpp`）：文ごとの内容語
   3. `mkall.py`（`build_use7.py`）：その組を抜いた表 20 個と、全部を使った表 1 個（1 つに約 1.8 GB のメモリーを使う。同時に作る数は環境変数 `MKPAR`。32 GB のパソコンで 7）
   4. `rankdata.py`（`nbest16.cpp` から作った `nbest17.exe`）：候補の文と特徴
   5. `ranktrain5.cpp`：重みの学習（12 スレッドで 5〜7 分、メモリー約 7 GB）
   6. `addrank.py`：重みを表に入れる
3. `okexact.py`：最後の学習で使った。1 字ずつ同じ候補だけを正解にして、4 の結果から正解の印を付け直す（このあと 5・6）
4. 規則の点数（`src/ime_core/RuleTrust.inc`）：`sweep.py` に `passLog=1;statArbLog=1` を渡して記録を取り、`evs.py` → `trust.py`
5. MS-IME と Addy の比べ方（`MsTrust.inc`）：`triLog=1` の記録から `tri.py`

## 測るとき
- 用例文を材料にした表で、その用例文を測ってはいけません。`sweep.py` は組ごとに「その組を抜いた表」を使います。
- `mscache.h`：MS-IME の答えをファイルに残し、2 回目から使います（測るときだけ。製品には入りません）。
- `evalall.ps1` で、文・文節・語の一覧をまとめて測れます。`spot.py` は、ふだんの言い回し（`spot.tsv`）とまちがえやすい読み（`spot2.tsv`）です。
