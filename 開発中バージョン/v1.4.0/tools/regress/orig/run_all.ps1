$ErrorActionPreference = "Stop"
$h = $PSScriptRoot
$r = "D:\自作ソフト\Addy IME\開発中バージョン"
$s = "$r\v1.2.0-pre.13\dict\src"
$utf8 = New-Object System.Text.UTF8Encoding $false
python -I "$s\build_v120pre13_lm.py" "$r\v1.2.0-pre.12\dict\addy_lm.bin" "$r\v1.2.0-pre.13\dict\addy_lm.bin" "$s\lm_verbs_v120pre13.tsv" "$s\lm_extra_v120pre13.tsv"
& "$h\bench_pre13.exe" "$r\v1.2.0-pre.13\dict" "$h\corpus.txt" "$h\out_pre13.tsv" 5
& "$h\bench_pre13.exe" "$r\v1.2.0-pre.13\dict" "$h\regress_in.txt" "$h\reg13.tsv" 1 | Out-Null
& "$h\bench_pre13.exe" "$r\v1.2.0-pre.13\dict" "$h\corpus_long.txt" "$h\long_pre13.tsv" 2

$o = @()
# corpus diff vs pre.12
$a = [IO.File]::ReadAllLines("$h\out_pre12.tsv", $utf8); $b = [IO.File]::ReadAllLines("$h\out_pre13.tsv", $utf8)
$o += "=== corpus diff vs pre.12 (span column) ==="
for ($i = 0; $i -lt $a.Count; $i++) { $x = ($a[$i] -split "`t"); $y = ($b[$i] -split "`t"); if ($x[1] -ne $y[1] -or ($x[2].Split(' / ')[0]) -ne ($y[2].Split(' / ')[0])) { $o += "  $($x[0]): [$($x[1]) | $($x[2].Split(' / ')[0])] -> [$($y[1]) | $($y[2].Split(' / ')[0])]" } }
# regress
$rows = [IO.File]::ReadAllLines("$h\regress.tsv", $utf8) | Where-Object { $_ }
$b = [IO.File]::ReadAllLines("$h\reg13.tsv", $utf8); $a = [IO.File]::ReadAllLines("$h\reg12.tsv", $utf8)
$p12 = 0; $p13 = 0
$o += "=== regress NG ==="
for ($i = 0; $i -lt $rows.Count; $i++) { $exp = ($rows[$i] -split "`t")[1]; $s12 = ($a[$i] -split "`t")[1]; $s13 = ($b[$i] -split "`t")[1]; if ($s12 -eq $exp) { $p12++ }; if ($s13 -eq $exp) { $p13++ } else { $o += "  exp=$exp pre12=$s12 pre13=$s13" }; if ($s12 -eq $exp -and $s13 -ne $exp) { $o += "  !!! REGRESSION: $exp" } }
$o += "regress span PASS pre12=$p12 pre13=$p13 / $($rows.Count)"
# long diff count
$a = [IO.File]::ReadAllLines("$h\long_pre12.tsv", $utf8); $b = [IO.File]::ReadAllLines("$h\long_pre13.tsv", $utf8)
$n = 0; $o += "=== long corpus changed lines (first 25) ==="
for ($i = 0; $i -lt $a.Count; $i++) { $x = ($a[$i] -split "`t")[1]; $y = ($b[$i] -split "`t")[1]; if ($x -ne $y) { $n++; if ($n -le 25) { $o += "  - $x"; $o += "  + $y" } } }
$o += "long changed: $n / $($a.Count)"
[IO.File]::WriteAllLines("$h\report.txt", $o, $utf8)
