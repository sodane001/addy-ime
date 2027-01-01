from pathlib import Path as P
import csv,json,collections
data=json.loads(P('stats.json').read_text('utf8'))
rows=list(csv.reader(P('details.tsv').read_text('utf-8-sig').splitlines(),delimiter='\t'))[1:]
assert len(rows)==len(set((r[0],r[1]) for r in rows))==1099
base='https://github.com/Capitata-dev/ime-benchmark-system'
rev='8f090228dc45e43ff7456a489544da1457d12e40'
ref=base+'/blob/'+rev+'/'
a=[]
w=a.append
w(f'''# 日本語変換の測定結果一覧 ｜ Addy IME v1.4.0 と Microsoft IME

2027年1月1日集計 ・ [比較画像](IME-1099.png) ・ [全件TSV](details.tsv) ・ [集計JSON](stats.json)

日本語1,099問で、Addy IME は **1,082問（98.45%）**、Microsoft IME は **1,000問（90.99%）** が正解。差は82問、7.46ポイントだった。

> **測定条件に違いがあります。** Addy は空の個人データでキー入力を再現。Microsoft は学習オフの公開測定値を使用し、開始時の学習履歴が空だったかは未確認です。両方を同一PCの初期状態で測定した結果としては扱えません。

![通常文と難しい文の正解率](IME-1099.png)

[測定条件と採点](#methods) ・ [正誤が分かれた問題と両方の誤り](#diff) ・ [JA-A](#jaA) ・ [JA-B](#jaB) ・ [JA-C](#jaC) ・ [POST-JA](#postsja)

## 区分別の正解率

| 区分 | 問題数 | Addy IME | Microsoft IME | 差（ポイント） |
| --- | ---: | ---: | ---: | ---: |''')
names={'jaA':'JA-A　紛れが少ない文','jaB':'JA-B　紛れが中程度の文','postsja':'POST-JA　投稿文','jaC':'JA-C　名前・専門用語・数字の多い文'}
for k,n in [*names.items(),('ordinary','横軸　ふつうの文（JA-A ＋ JA-B ＋ POST-JA）'),('total','**全体（横軸 ＋ JA-C）**')]:
 x,y=[data[m][k] for m in ('addy','msime')]
 w(f"| {n} | {x['n']:,} | {x['good']:,}問（{x['percent']:.2f}%） | {y['good']:,}問（{y['percent']:.2f}%） | {x['percent']-y['percent']:+.2f} |")
w('''
差は丸める前の率から算出。POST-JA は100投稿を203文に分け、各文を1問とした。誤打、前文付き、英語混在の問題は含めていない。

| IME | 正規化後の完全一致 | A 表記違い | B 別の言葉 | C 誤変換 |
| --- | ---: | ---: | ---: | ---: |''')
for m,t in [('addy','Addy IME'),('msime','Microsoft IME')]:
 c=data[m]['total']['counts']
 w(f"| {t} | {c['exact']} | {c['A']} | {c['B']} | {c['C']} |")
ok=lambda x:x in ('exact','A')
ct=collections.Counter((ok(r[7]),ok(r[5])) for r in rows)
w(f'''
両方正解は{ct[1,1]:,}問、Addy のみ正解は{ct[1,0]}問、Microsoft のみ正解は{ct[0,1]}問、両方不正解は{ct[0,0]}問。

<a id="methods"></a>

## 測定条件と採点

- **問題と出典**　Capitata [IME Benchmark system]({base}/tree/{rev}) の [c3 問題集]({base}/tree/{rev}/sets)、[公開結果]({base}/tree/{rev}/results/20261212-081920-real)、[判定データ]({ref}labels.tsv) は [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。対象4セットを抽出し、Addy の出力、追加判定、集計、図を加えた独自比較。公式ランキングへの掲載結果ではない。
- **Addy IME v1.4.0**　[キー入力テスト](../../../input/dispatch138.cpp)で問題集のローマ字を1文字ずつ処理し、直後に Space → Enter で確定した結果を使用した。各問で前文をクリア。個人データは空、学習と Microsoft IME 補助はオフ。テスト後に個人ファイルの書き込みがないことを確認した。自動表示後の Enter でも全問同じ結果だった。製品版と同じ14辞書を使用。実アプリで公式測定ソフトの待ち時間を含めて動作させた試験ではない。
- **Microsoft IME 10.0.26100.9818**　[2026年12月12日の実機測定記録]({ref}results/20261212-081920-real/meta.json) で learning は off。4出力と測定情報を配布元のハッシュで確認した。手元の環境では個人辞書を遮断すると変換機能を起動できず、ローカルの試行値は採用していない。
- **採点**　[公式スクリプト]({ref}tools/bench.py) の文単位の fair を使用。幅、大小文字、空白、数字などの正規化後に一致した文と、同じ言葉の表記違い A を正解とした。自然な別の言葉 B と明らかな誤り C は正解に含めない。1か所の誤りでも1文全体が不正解になる。
- **追加判定**　Addy の未登録17件は [判定指針]({ref}JUDGE.md) を参照して今回のAIが分類した。A が10件、B が3件、C が4件。公式の盲検判定は受けていない。[追加判定一覧](extra.tsv) の各行は正規化後の正解例、出力、判定。両製品とも未判定は0件。
- **再集計**　このフォルダーから [score.py](score.py) に上記コミットのリポジトリのパスを渡して実行する。Addy の4出力は [run_addy.py](run_addy.py) にリポジトリと v1.4.0 フォルダーのパスを順に渡して再作成できる。Windows、Python 3.11 以降、LLVM-MinGW が必要。

<a id="diff"></a>

## 片方または両方が不正解だった問題（{1099-ct[1,1]}問）

ID を選ぶと対応する区分に移動します。判定の「一致」と A が正解です。
''')
def fmt(s):return s.replace('|','&#124;').replace('<','&lt;')
def verdict(s):return {'exact':'一致','A':'A','B':'**B**','C':'**C**'}[s]
def table(only):
 w('| ID | 正解例'+('' if only else '・入力キー')+' | Addy IME | 判定 | Microsoft IME | 判定 |')
 w('| --- | --- | --- | :---: | --- | :---: |')
 for k,i,key,g,m,mv,ad,av in rows:
  if (not only and ok(mv) and ok(av)) or (only and k!=only):continue
  idx=i if only else f'[{i}](#{k})'
  s=fmt(g) if not only else fmt(g)+'<br><code>'+fmt(key)+'</code>'
  w(f'| {idx} | {s} | {fmt(ad)} | {verdict(av)} | {fmt(m)} | {verdict(mv)} |')
table('')
for k,t in names.items():
 w(f'\n<a id="{k}"></a>\n\n## {t}（{data["addy"][k]["n"]}問）\n\n[測定条件へ](#methods) ・ [誤りの一覧へ](#diff)\n')
 table(k)
s='\n'.join(a)+'\n'
assert s.count('<code>')==1099 and '?' not in set(r[5] for r in rows)
P('測定結果一覧.md').write_text(s,'utf8',newline='\n')
print(ct,len(s))
