# Addy IME v1.2.1: MS-IME 併用時に統計モデルで MS-IME を上書きする閾値の比較（仕様 §2.4 の表）。
# 4 コーパスから 4 件に 1 件ずつ抜いた標本 + 未見 400 文を、1 設定につき 1 プロセスで実走する。
#   powershell -ExecutionPolicy Bypass -File msgrid2.ps1 -tag B_600 -T 600 -swap 0 [-sim sim_r40.exe]
#   -T    overrideMargin（1073741824 = 上書きしない）   -swap  同じ品詞の入れ替えへの追加マージン（1000000000 = 除外）
# 結果は msgrid2_<tag>.log。標本 sample_input*.tsv がなければ作る。
param($tag, $T, $swap, $sim = "sim_r40.exe")
$v = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent; $s = $PSScriptRoot
foreach ($name in "input.tsv","input2.tsv","input3.tsv") {
  if (-not (Test-Path "$s\sample_$name")) {
    $rows = Get-Content "$s\$name" -Encoding utf8 | Where-Object { $_.Trim() -ne "" }
    $pick = for ($i = 0; $i -lt $rows.Count; $i += 4) { $rows[$i] }
    [System.IO.File]::WriteAllText("$s\sample_$name", ($pick -join "`n") + "`n", [System.Text.UTF8Encoding]::new($false))
  }
}
$sets = @(@("input4.tsv","c4","fresh_none"), @("sample_input.tsv","c1","holdout,holdout2,holdout3"), @("sample_input2.tsv","c2","holdout4"), @("sample_input3.tsv","c3","holdout5"))
foreach ($x in $sets) {
  & "$s\$sim" "$v\dict" "$s\$($x[0])" "$s\out_g2${tag}_$($x[1])_ms.tsv" 1 0 0 $T 0 - - $swap | Out-Null
  python -I -X utf8 "$s\score.py" "$s\$($x[0])" "$s\out_g2${tag}_$($x[1])_ms.tsv" "$s\report_g2${tag}_$($x[1])_ms.txt" $x[2] "--show-holdout" | ForEach-Object { "$tag $($x[1]) $_" } | Out-File -Encoding utf8 -Append "$s\msgrid2_${tag}.log"
}
"done" | Out-File -Encoding utf8 -Append "$s\msgrid2_${tag}.log"