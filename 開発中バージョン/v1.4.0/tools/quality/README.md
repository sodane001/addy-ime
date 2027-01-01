# Addy IME v1.4.0 の検査

[検査結果](results/summary.md) ・ [開発版のビルドと再検査](../../README.md) ・ v1.3.8 の学習と評価（ローカル開発資料）

## v1.4.0 の確認

[本体のビルドとテスト](../../README.md)を実行した後、ビルド済みのファイルとセットアップ内のデータを次の手順で確認できます。インストールは行いません。

```powershell
python -I -B -X utf8 tools/quality/verify_release.py
if ($LASTEXITCODE) { throw 'Release check failed' }
python -I -B -X utf8 tools/quality/verify_payload140.py
if ($LASTEXITCODE) { throw 'Payload check failed' }
```

配布用に作成したビルドそのものを照合する場合は `verify_release.py` に `--manifest tools/quality/results/release.json` を付けます。再ビルドした場合は生成日時などでハッシュが異なることがあります。

## v1.3.8 と自動表示・スペース変換を比較する場合


v1.3.8 を隣に置き、v1.4.0 で次を実行します。両版のソースからテスト用の入力サービスをビルドし、空の個人データ用フォルダーと専用の通信名を使います。キーボードへの登録や実際の打鍵は行いません。

```powershell
New-Item -ItemType Directory -Force build,tools/quality/results | Out-Null
python -I -B -X utf8 tools/input/live138.py --suite short138,long138,senses138 --out tools/quality/results/live140.json
```

v1.3.8 で作成した短文1,321件、長文1,050件、同音語の対1,060件を使用します。末尾が「ん」で終わる一部の入力は n が1つの条件でも実行し、別に集計します。自動表示は入力末尾で1回呼び出し、スペース相当の変換は文節変換を新しく開始します。既に表示された候補をキーボードで次に送る動作とは分けています。

Microsoft IME の補助と個人学習はオフです。採点では従来の許容表記を使います。学習用や開発用と重なる例を含むため、結果を未知の文章全体に対する正解率とはみなしません。
