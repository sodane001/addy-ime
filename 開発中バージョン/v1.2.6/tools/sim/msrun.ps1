# Addy IME v1.2.1: 1 コーパスを 1 設定で実走して採点する（設定比較・最終確認を並列に流すための 1 プロセス分）。
#   powershell -ExecutionPolicy Bypass -File msrun.ps1 -file input.tsv -tag r30_c1_ms -hold "holdout,holdout2,holdout3" -sim sim_r40.exe -ms 1 -extra "0_0_-_32768"
#   -ms     1 = MS-IME 併用、0 = MS-IME なし
#   -extra  sim の 5 番目以降の引数を「_」区切りで（msMode noStat overrideMargin flags overrideMarginAddy filterBypass swapExtra
#           collocationTopic lockContextWords singleWordPolicy triMarginAgree triMarginOwn triUnreachable triFilters triTrustContext）
# 出力: out_<tag>.tsv / report_<tag>.txt / msrun_<tag>.log（最後の行が done）
param($file, $tag, $hold, $sim = "sim_r40.exe", $ms = 1, $extra = "")
$v = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent; $s = $PSScriptRoot
$more = @(); if ($extra -ne "") { $more = $extra -split "_" }
& "$s\$sim" "$v\dict" "$s\$file" "$s\out_$tag.tsv" $ms @more | Out-Null
python -I -X utf8 "$s\score.py" "$s\$file" "$s\out_$tag.tsv" "$s\report_$tag.txt" $hold "--show-holdout" | Select-Object -First 3 | ForEach-Object { "$tag $_" } | Out-File -Encoding utf8 "$s\msrun_$tag.log"
"done" | Out-File -Encoding utf8 -Append "$s\msrun_$tag.log"