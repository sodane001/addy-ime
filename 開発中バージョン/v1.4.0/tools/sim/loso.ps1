# Addy IME v1.2.10: leave-one-set-out measurement. The usage table (dict\addy_use.bin) is made from the sentences of the tuning
# sets, so with the shipped table their score says nothing. Here every set is converted with a table built without that set.
#   powershell -ExecutionPolicy Bypass -File loso.ps1 -sim C:\work\sim_x.exe -work C:\work\loso -tag x [-ms 1] [-sets "d10,d11"]
#       [-base v129] [-tune "key=1;..."] [-outdir C:\work\out] [-rebuild]
# -work: a folder for the tables (one per set, about 13 MB each, plus one copy of the other dictionaries, 450 MB). They are
#        built when they are missing (about half a minute each) or with -rebuild (after the texts or the builder changed).
# With -ms 1 the sets run one after the other: MS-IME serves one conversion at a time.
# d12, p2 and c4 - c13 are not in the shipped table: measure them with ev2.ps1. ASCII on purpose (Windows PowerShell 5.1).
param($sim, $work, $tag = "t", $tune = "", $ms = 0, $sets = "d2,d3,d4,d5,d6,d7,d8,d9,d10,d11", $base = "", $outdir = "", [switch]$rebuild)
$s = $PSScriptRoot
$v = Split-Path (Split-Path $s)
$use = Join-Path $v "dict\src\usage_v1210"
$files = @{ d2="input5"; d3="input7"; d4="input9"; d5="input11"; d6="input13"; d7="input15"; d8="input17"; d9="input18"; d10="input19"; d11="input20"; full1="input"; full2="input2"; full3="input3" }
$all = "d2","d3","d4","d5","d6","d7","d8","d9","d10","d11","full1","full2","full3"
if (-not $outdir) { $outdir = $work }
New-Item -ItemType Directory -Force $work, $outdir, "$work\_bins" | Out-Null
foreach ($b in "addy_dict.bin", "addy_en.bin", "addy_net.bin", "addy_extra.bin", "addy_lm.bin", "addy_stat.bin") {
    if (-not (Test-Path "$work\_bins\$b")) { Copy-Item "$v\dict\$b" "$work\_bins\$b" }
}
$names = $sets -split ","
$jobs = @()
foreach ($n in $names) {
    $d = "$work\$n"
    if (-not (Test-Path $d)) {
        New-Item -ItemType Directory $d | Out-Null
        Get-ChildItem "$work\_bins\*.bin" | ForEach-Object { New-Item -ItemType HardLink -Path "$d\$($_.Name)" -Target $_.FullName | Out-Null }
    }
    if ($rebuild -or -not (Test-Path "$d\addy_use.bin")) {
        $rest = ($all | Where-Object { $_ -ne $n }) -join ","
        $texts = ("t", "n", "u", "v", "w" | ForEach-Object { "`"$use\text\$($_)*.txt`"" }) -join " "
        $jobs += Start-Process python -NoNewWindow -PassThru -RedirectStandardOutput "$d\build.txt" -ArgumentList "-I -X utf8 `"$use\build_v1210_usage.py`" `"$d\addy_use.bin`" --readings `"$use\rare_readings.tsv`" --sets $rest --text $texts"
    }
}
foreach ($p in $jobs) { $p.WaitForExit() }
$env:ADDY_TUNE = $tune
$procs = @()
foreach ($n in $names) {
    $p = Start-Process -FilePath $sim -WindowStyle Hidden -PassThru -ArgumentList "`"$work\$n`" `"$s\$($files[$n]).tsv`" `"$outdir\out_ev_$($tag)_$n.tsv`" $ms"
    if ("$ms" -eq "1") { $p.WaitForExit() } else { $procs += $p }
}
foreach ($p in $procs) { $p.WaitForExit() }
$env:ADDY_TUNE = $null
$line = "{0,-12}" -f $tag; $tot = 0; $win = 0; $lose = 0
foreach ($n in $names) {
    $in = "$s\$($files[$n]).tsv"; $out = "$outdir\out_ev_$($tag)_$n.tsv"
    $r = python -I -X utf8 "$s\score.py" $in $out "$outdir\report_ev_$($tag)_$n.txt" | Select-Object -First 1
    if ($r -match "ALL (\d+)/(\d+)") { $line += "  $n $($Matches[1])/$($Matches[2])"; $tot += [int]$Matches[1] }
    if ($base) {
        $bout = "$outdir\out_ev_$($base)_$n.tsv"; if (-not (Test-Path $bout)) { $bout = "$s\out_ev_$($base)_$n.tsv" }
        $c = python -I -X utf8 "$s\cmp.py" $in $bout $out
        $line += "($c)"; if ($c -match "\+(\d+)/-(\d+)") { $win += [int]$Matches[1]; $lose += [int]$Matches[2] }
    }
}
"$line  total $tot" + $(if ($base) { "  +$win/-$lose" } else { "" })
