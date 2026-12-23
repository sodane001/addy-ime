param([int]$reps = 5, [string]$sim, [string]$tab)
# speed11.ps1 : whole sentences, CPU time per sentence: v1.2.10 against <sim> with <tab> (nothing else may run)
$N = $PSScriptRoot; $V = "D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10"; $S = "$V\tools\sim"; New-Item -ItemType Directory -Force "$N\speed" | Out-Null
$one = "$N\speed\one.tsv"; [System.IO.File]::WriteAllText($one, ([System.IO.File]::ReadAllLines("$S\input19.tsv")[0] + "`n")); $cnt = [System.IO.File]::ReadAllLines("$S\input19.tsv").Count
function Measure-Run($exe, $dict, $in) {
    $sw = [System.Diagnostics.Stopwatch]::StartNew(); $p = Start-Process -FilePath $exe -ArgumentList "`"$dict`" `"$in`" `"$N\speed\o.tsv`" 0" -WindowStyle Hidden -PassThru; $h = $p.Handle
    $p.WaitForExit(); $sw.Stop(); return @($p.TotalProcessorTime.TotalMilliseconds, $sw.Elapsed.TotalMilliseconds, ($p.PeakWorkingSet64 / 1MB)) }
$x = @(@("v1.2.10", "$S\sim_v1210.exe", "$V\dict"), @("new", $sim, $tab)); $r = @{}
foreach ($k in 1..$reps) { foreach ($e in $x) { foreach ($q in @(@("one", $one), @("d10", "$S\input19.tsv"))) { $m = Measure-Run $e[1] $e[2] $q[1]; $key = "$($e[0]) $($q[0])"; if (-not $r[$key]) { $r[$key] = @() }; $r[$key] += ,$m } } }
foreach ($e in $x) {
    $a = @($r["$($e[0]) one"] | ForEach-Object { $_[0] } | Sort-Object); $b = @($r["$($e[0]) d10"] | ForEach-Object { $_[0] } | Sort-Object); $w1 = @($r["$($e[0]) one"] | ForEach-Object { $_[1] } | Sort-Object); $ws = $r["$($e[0]) d10"][0][2]; $mid = [math]::Floor($reps / 2)
    "{0,-8} start-up CPU {1:N0} ms wall {2:N0} ms | per sentence CPU min {3:N3} median {4:N3} max {5:N3} ms | working set {6:N0} MB" -f $e[0], $a[$mid], $w1[$mid], (($b[0] - $a[$mid]) / $cnt), (($b[$mid] - $a[$mid]) / $cnt), (($b[-1] - $a[$mid]) / $cnt), $ws }
