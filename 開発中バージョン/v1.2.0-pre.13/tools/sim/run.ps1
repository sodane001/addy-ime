param([string]$tag = "cur", [switch]$NoMsIme, [switch]$SkipBuild, [string]$in = "input.tsv", [string]$hold = "holdout,holdout2,holdout3")
$ErrorActionPreference = "Stop"
$s = $PSScriptRoot
$v = "D:\自作ソフト\Addy IME\開発中バージョン\v1.2.0-pre.13"
$env:Path = [System.Environment]::GetEnvironmentVariable("Path","Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path","User")
if (-not $SkipBuild) {
    python -I "$v\dict\src\build_v120pre13_lm.py" "D:\自作ソフト\Addy IME\開発中バージョン\v1.2.0-pre.12\dict\addy_lm.bin" "$v\dict\addy_lm.bin" "$v\dict\src\lm_verbs_v120pre13.tsv" "$v\dict\src\lm_extra_v120pre13.tsv"
    & x86_64-w64-mingw32-g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -municode -static -I "$v\src\ime_core" "$s\sim.cpp" -o "$s\sim_cur.exe" -lole32 -loleaut32 -luuid -luser32 -ladvapi32 -lshell32
    if ($LASTEXITCODE -ne 0) { throw "build failed" }
}
& "$s\sim_cur.exe" "$v\dict" "$s\$in" "$s\out_$tag.tsv" 1
python -I "$s\score.py" "$s\$in" "$s\out_$tag.tsv" "$s\report_$tag.txt" $hold
if ($NoMsIme) {
    & "$s\sim_cur.exe" "$v\dict" "$s\$in" "$s\out_${tag}_nomsime.tsv" 0
    python -I "$s\score.py" "$s\$in" "$s\out_${tag}_nomsime.tsv" "$s\report_${tag}_nomsime.txt" $hold
}
