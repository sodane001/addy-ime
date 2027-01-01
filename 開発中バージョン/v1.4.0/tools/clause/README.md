# 文節ごとの変換・単語だけの変換の測定（v1.2.10 で追加）

v1.3.8 の[比較手順](../quality/README.md)では、両版に同じ文節を使うため `clause.py prepare` に `--units` で切り分け用の実行ファイルを渡す。`clause.py run` と `words.py run` は `--dict` で評価する版の辞書フォルダーを指定できる。比較した[文節と単語の集計](../quality/results/checks.txt)には、文脈を付けずに1語だけ入力した場合も含めている。

`tools/sim` は「1 文をまとめて打って Space を 1 回押す」場面だけを測ります。実際には、文節ごとに区切って変換したり、単語だけを変換したりすることのほうが多いので、同じ評価文を使ってその場面も測ります。

| ファイル | 内容 |
|---|---|
| `clause.py` | 評価文を文節と名詞に切り分け、変換して数える（使い方はファイルの先頭） |
| `words.py` | 単語・地名・人名・ネットの名前だけを打ったときの変換を数える（使い方はファイルの先頭） |
| `cuts.py` | 2 つの版の、文節の切れ目の数を比べる（三｜か月 のような切れすぎは、文の点数には出ません） |
| `units.cpp` | 評価文の読みと正解の表記から、文節の境目を求める |
| `clausesim.cpp` | 1 行 1 文節を変換する。前に確定した文（`leftText`）も渡せる |
| `words/*.tsv` | `words.py` の一覧（読み・表記） |

## 使い方（MS-IME 併用なし。1 万文節で数十秒）

```powershell
cd tools\clause
python -I -X utf8 clause.py build
python -I -X utf8 clause.py build ..\..\..\v1.2.9\src\ime_core clausesim_v129.exe
python -I -X utf8 clause.py prepare d12,p2
python -I -X utf8 clause.py run clausesim_v129.exe v129 left d12,p2
python -I -X utf8 clause.py run clausesim.exe v1210 left d12,p2
python -I -X utf8 clause.py score v129 v1210 left d12,p2
```

- `left` は前の文節を確定してある場合、`alone` は前に何もない場合、`noun` は名詞だけの場合、`cut` は Shift＋矢印キーで文節を区切り直した場合です。
- コンパイルには `build.ps1` と同じ MinGW（`x86_64-w64-mingw32-g++`）を使います。
- 結果は `work\` に出ます（環境変数 `ADDY_CLAUSE_WORK` で変えられます）。

## 気をつけること

- **調整用の組（d2〜d11）は、出荷用の用例の表で測らないでください。** 表がその文を知っているので、良く出すぎます。`..\sim\loso.ps1` で「その組を抜いた表」を作り、`--tables` で渡します。
- d12・p2・c4〜c13 は件数だけを見ます。`clause.py score --list` は、これらの組では動きません。
- `--ms 1`（MS-IME 併用）は 1 秒に 20〜26 文節です。同時に 2 つ走らせないでください（MS-IME は 1 つずつしか変換しません）。
- `words/dictionary.tsv` は、ほとんどがめったに使わない語です。よく使う語を優先すると少し下がるので、点数でなく「大きく壊れていないか」を見るために使います。
- `words/net.tsv` で「壊れた」と数える中には、わざと変えたものがあります（SONY → ソニー、すいーとほーむ → スイートホーム、せいゆ → 精油 など）。
