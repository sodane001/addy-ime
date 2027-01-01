# Addy IME v1.4.0

Windows 用の日本語入力ソフトです。内蔵の日本語変換エンジン **Addy** が、**Addy 辞書** と前後の言葉を使って変換候補を選びます。2027年1月1日正式版。

[変換の仕組み](../../開発ガイド/変換の仕組み.md) ・ [仕様](../../仕様/v1.4.0/仕様.md) ・ [動作検査](tools/quality/results/summary.md) ・ [開発メモ](../../メモ/66_v1.4.0開発メモ.md)

今回の v1.4.0 は、開発版 v1.3.9 でまとめた Addy と Addy 辞書を引き継ぎます。変換方式と個人データの形式は共通です。

## 使い方

[セットアップ](https://github.com/sodane001/addy-ime/releases/download/v1.4.0/AddyIME_Setup_v1.4.0.exe) ・ [SHA-256](https://github.com/sodane001/addy-ime/releases/download/v1.4.0/AddyIME_Setup_v1.4.0.exe.sha256)

従来どおり Addy IME だけをインストールします。エンジンと辞書は同梱されます。Windows 10 / 11 x64 と、設定アプリ用の .NET デスクトップ ランタイム 10 x64 が必要です。未署名の配布版で、インストールには管理者権限が必要です。使用中のアプリを閉じる処理があるため、作業中の文書を先に保存してください。

- 「きのはしをわたってはしをかった」と入力すると、前半は「木の橋を」、後半は「箸を」と変換します。
- 「銀行の」を確定して「こうざ」を入力すると「口座」、「英語の」の後では「講座」が最初に表示されます。
- 候補は個人の設定や学習、Microsoft IME の併用で変わります。自動表示のまま確定するには Enter を押します。

## 実装をたどる

- [入力サービス](src/ime_core/TextService.cpp) がキー、入力欄、選択中の文節、確定と取り消しを管理します。
- [Addy の変換処理](src/ime_core/Addy/Conversion.h) が自動表示とスペース変換の経路を選び、[Addy::Engine](src/ime_core/Dictionary.h) が分割、候補生成、予測、学習を行います。
- [Addy::Dictionary](src/ime_core/Addy/Dictionary.h) は従来の4辞書と10個のモデル・用例ファイルを読み取り専用で管理します。エンジンは `GetDictionary()` で参照します。個人辞書は `%LOCALAPPDATA%\AddyIME\user_dict.tsv` に保存されます。
- [常駐プロセス](src/ime_core/EngineServer.cpp) と [入力 DLL の代替処理](src/ime_core/EngineClient.h) が同一の文節変換処理を使います。起動ファイル名、通信名、設定パスを維持しました。
- [設定アプリ](src/ui_app/) ・ [セットアップ定義](installer/AddyIME.iss) ・ [第三者の権利表示](THIRD_PARTY.txt)

## ビルドと検査

このフォルダーを作業場所にし、LLVM-MinGW UCRT（x64 と x86）、.NET 10 SDK、Inno Setup 6 または 7、Python 3.12 を用意します。通常ビルドには `dict/` の14個の `.bin` が必要です。大容量のため Git の対象外です。

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
if ($LASTEXITCODE) { throw 'Build failed' }
python -I -B -X utf8 tools/quality/verify_release.py
if ($LASTEXITCODE) { throw 'Release check failed' }
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/regress/run_unit.ps1
if ($LASTEXITCODE) { throw 'Unit tests failed' }
python -I -B -X utf8 tools/input/input.py preview
if ($LASTEXITCODE) { throw 'Preview failed' }
python -I -B -X utf8 tools/input/input.py server
if ($LASTEXITCODE) { throw 'Server failed' }
```

[v1.3.8 との比較手順](tools/quality/README.md)は v1.3.8 を隣に置いて実行します。ビルドと検査では Windows に IME を登録しません。セットアップの実行や既存環境への上書きは検査対象外です。
