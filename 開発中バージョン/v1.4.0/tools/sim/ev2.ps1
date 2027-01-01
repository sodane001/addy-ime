# Addy IME v1.2.7 (v1.2.8: sets d7, c11, d8, d9 added; v1.2.9: d10, d11, c12; v1.2.10: d12, c13, p2): like ev.ps1, but the simulator and the outputs live in a separate work folder
# (so several people can measure at the same time). Inputs are always read from this folder (tools\sim).
#   powershell -ExecutionPolicy Bypass -File ev2.ps1 -sim C:\work\a\sim_a1.exe -outdir C:\work\a -tag a1 -ms 0 -sets "d2,d3,d4,d5,dn,full1,full2,full3" [-base v126] [-tune "key=1"]
# -base: a tag whose outputs are in -outdir, or in this folder (v126 = v1.2.6 MS-IME off, v126ms = v1.2.6 MS-IME on).
# Output line: "tag  d2 a/b(+fixed/-broken) ...  total". ASCII on purpose (Windows PowerShell 5.1).
param($sim, $outdir, $tag = "t", $tune = "", $ms = 0, $sets = "d2,d3,d4,d5,dn", $base = "")
$s = $PSScriptRoot
$v = Split-Path (Split-Path $s -Parent) -Parent
$files = @{ "d2"="input5.tsv"; "ds1"="devsample_input.tsv"; "ds2"="devsample_input2.tsv"; "ds3"="devsample_input3.tsv";
  "full1"="input.tsv"; "full2"="input2.tsv"; "full3"="input3.tsv"; "c4"="input4.tsv"; "c6"="input6.tsv"; "d3"="input7.tsv";
  "c7"="input8.tsv"; "dn"="input_num.tsv"; "d4"="input9.tsv"; "c8"="input10.tsv"; "d5"="input11.tsv"; "c9"="input12.tsv";
  "d6"="input13.tsv"; "c10"="input14.tsv"; "d7"="input15.tsv"; "c11"="input16.tsv"; "d8"="input17.tsv"; "d9"="input18.tsv";
  "d10"="input19.tsv"; "d11"="input20.tsv"; "c12"="input21.tsv"; "d12"="input22.tsv"; "c13"="input23.tsv"; "p2"="input_blind_p2.tsv" }
New-Item -ItemType Directory -Force $outdir | Out-Null
$env:ADDY_TUNE = $tune
$names = $sets -split ","
$procs = @()
foreach ($n in $names) {
    $in = Join-Path $s $files[$n]
    $out = Join-Path $outdir ("out_ev_" + $tag + "_" + $n + ".tsv")
    $argline = '"' + (Join-Path $v "dict") + '" "' + $in + '" "' + $out + '" ' + $ms
    $procs += Start-Process -FilePath $sim -ArgumentList $argline -WindowStyle Hidden -PassThru
}
foreach ($p in $procs) { $p.WaitForExit() }
$env:ADDY_TUNE = $null
$line = "{0,-14}" -f $tag
$tot = 0
foreach ($n in $names) {
    $in = Join-Path $s $files[$n]
    $out = Join-Path $outdir ("out_ev_" + $tag + "_" + $n + ".tsv")
    $rep = Join-Path $outdir ("report_ev_" + $tag + "_" + $n + ".txt")
    $r = python -I -X utf8 (Join-Path $s "score.py") $in $out $rep | Select-Object -First 1
    if ($r -match "ALL (\d+)/(\d+)") { $line += "  $n $($Matches[1])/$($Matches[2])"; $tot += [int]$Matches[1] }
    if ($base -ne "") {
        $bout = Join-Path $outdir ("out_ev_" + $base + "_" + $n + ".tsv")
        if (-not (Test-Path $bout)) { $bout = Join-Path $s ("out_ev_" + $base + "_" + $n + ".tsv") }
        $d = python -I -X utf8 (Join-Path $s "cmp.py") $in $bout $out
        $line += "($d)"
    }
}
"$line  total $tot"
