# Addy IME v1.2.1 - virtual typing simulation (build the simulator, convert a corpus, score it).
#   .\run.ps1                       corpus 1, MS-IME 併用 ON
#   .\run.ps1 -Corpus 3 -NoMsIme    corpus 3, MS-IME OFF (Addy's own engines only)
#   .\run.ps1 -Corpus all -Both     every corpus, both modes
#   .\run.ps1 -NoStat               without addy_stat.bin (= v1.2.0 behaviour, for comparison)
param(
    [string]$tag = "cur",
    [string]$Corpus = "1",          # 1 | 2 | 3 | 4 | all
    [switch]$NoMsIme,
    [switch]$Both,
    [switch]$NoStat,
    [switch]$SkipBuild
)
$ErrorActionPreference = "Stop"
$s = $PSScriptRoot
$v = Split-Path (Split-Path $s -Parent) -Parent
$env:Path = [System.Environment]::GetEnvironmentVariable("Path","Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path","User")
if (-not $SkipBuild) {
    & x86_64-w64-mingw32-g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -municode -static -I "$v\src\ime_core" "$s\sim.cpp" -o "$s\sim_cur.exe" -lole32 -loleaut32 -luuid -luser32 -ladvapi32 -lshell32
    if ($LASTEXITCODE -ne 0) { throw "build failed" }
}
# corpus -> input file, holdout categories (never used for tuning)
$sets = [ordered]@{
    "1" = @("input.tsv",  "holdout,holdout2,holdout3")
    "2" = @("input2.tsv", "holdout4")
    "3" = @("input3.tsv", "holdout5")
    "4" = @("input4.tsv", "fresh_chat,fresh_work,fresh_family,fresh_health,fresh_admin,fresh_hobby,fresh_news,fresh_opinion")
}
$which = if ($Corpus -eq "all") { $sets.Keys } else { @($Corpus) }
$modes = if ($Both) { @(1, 0) } elseif ($NoMsIme) { @(0) } else { @(1) }
$noStat = if ($NoStat) { "1" } else { "0" }
foreach ($c in $which) {
    $in = $sets[$c][0]; $hold = $sets[$c][1]
    foreach ($m in $modes) {
        $name = "${tag}_c$c" + $(if ($m -eq 0) { "_nomsime" } else { "" })
        "=== corpus $c  MS-IME=$m  -> out_$name.tsv ==="
        & "$s\sim_cur.exe" "$v\dict" "$s\$in" "$s\out_$name.tsv" $m 0 $noStat
        python -I -X utf8 "$s\score.py" "$s\$in" "$s\out_$name.tsv" "$s\report_$name.txt" $hold "--show-holdout"
    }
}
