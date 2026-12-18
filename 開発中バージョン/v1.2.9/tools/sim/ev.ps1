# Addy IME v1.2.3 / v1.2.4: run one setting on the tuning corpora and print the pass counts on one line.
# (ASCII on purpose: Windows PowerShell 5.1 reads a BOM-less file as ANSI.)
#   powershell -ExecutionPolicy Bypass -File ev.ps1 -sim sim_r42.exe -tag t1 [-tune "colloc.lemma=0;overrideMarginAddy=300"] [-ms 1] [-sets "d2,ds1,ds2,ds3"] [-base tag0]
#   d2 = new hand-written tuning sentences (input5.tsv), ds1..ds3 = 1-in-4 sample of the DEV part of the 30,000,
#   full1..full3 = the 30,000, c4 / c6 = confirm-only sets (look at the counts only).
# Output: out_ev_<tag>_<set>.tsv and one line "tag  d2 a/b  ds1 a/b ...  total".
param($sim = "sim_cur.exe", $tag = "t", $tune = "", $ms = 0, $sets = "d2,ds1,ds2,ds3", $base = "")
$s = $PSScriptRoot
$v = Split-Path (Split-Path $s -Parent) -Parent
$files = @{}
$files["d2"] = "input5.tsv"
$files["ds1"] = "devsample_input.tsv"
$files["ds2"] = "devsample_input2.tsv"
$files["ds3"] = "devsample_input3.tsv"
$files["full1"] = "input.tsv"
$files["full2"] = "input2.tsv"
$files["full3"] = "input3.tsv"
$files["c4"] = "input4.tsv"
$files["c6"] = "input6.tsv"
$files["d3"] = "input7.tsv"
$files["c7"] = "input8.tsv"
$files["dn"] = "input_num.tsv"
$files["d4"] = "input9.tsv"
$files["c8"] = "input10.tsv"
$files["d5"] = "input11.tsv"
$files["c9"] = "input12.tsv"
$env:ADDY_TUNE = $tune
$names = $sets -split ","
$procs = @()
foreach ($n in $names) {
    $in = Join-Path $s $files[$n]
    $out = Join-Path $s ("out_ev_" + $tag + "_" + $n + ".tsv")
    $dict = Join-Path $v "dict"
    $argline = '"' + $dict + '" "' + $in + '" "' + $out + '" ' + $ms
    $procs += Start-Process -FilePath (Join-Path $s $sim) -ArgumentList $argline -WindowStyle Hidden -PassThru
}
foreach ($p in $procs) { $p.WaitForExit() }
$env:ADDY_TUNE = $null
$line = "{0,-14}" -f $tag
$tot = 0
foreach ($n in $names) {
    $in = Join-Path $s $files[$n]
    $out = Join-Path $s ("out_ev_" + $tag + "_" + $n + ".tsv")
    $rep = Join-Path $s ("report_ev_" + $tag + "_" + $n + ".txt")
    $r = python -I -X utf8 (Join-Path $s "score.py") $in $out $rep | Select-Object -First 1
    if ($r -match "ALL (\d+)/(\d+)") { $line += "  $n $($Matches[1])/$($Matches[2])"; $tot += [int]$Matches[1] }
    if ($base -ne "") {
        $bout = Join-Path $s ("out_ev_" + $base + "_" + $n + ".tsv")
        $d = python -I -X utf8 (Join-Path $s "cmp.py") $in $bout $out
        $line += "($d)"
    }
}
"$line  total $tot"
