# Addy IME v1.2.1: 1 コーパスを MS-IME 併用で全件実走して採点する（4 コーパスを並列に流すための 1 プロセス分）。
#   powershell -ExecutionPolicy Bypass -File msfinal.ps1 -file input.tsv -tag c1 -hold "holdout,holdout2,holdout3" [-sim sim_r40.exe]
# 出力: out_r40_<tag>_ms.tsv / report_r40_<tag>_ms.txt / msfinal_<tag>.log
param($file, $tag, $hold, $sim = "sim_r40.exe")
$v = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent; $s = $PSScriptRoot
& "$s\$sim" "$v\dict" "$s\$file" "$s\out_r40_${tag}_ms.tsv" 1 | Out-Null
python -I -X utf8 "$s\score.py" "$s\$file" "$s\out_r40_${tag}_ms.tsv" "$s\report_r40_${tag}_ms.txt" $hold "--show-holdout" | Select-Object -First 3 | ForEach-Object { "$tag $_" } | Out-File -Encoding utf8 "$s\msfinal_${tag}.log"
"done" | Out-File -Encoding utf8 -Append "$s\msfinal_${tag}.log"