param([string]$tag, [string]$tx, [string]$texts, [string]$exe = "nbest17.exe", [string]$train = "tw=8 ww=2 lr=0.1 epochs=4 loso=1 threads=12", [string]$from = "1", [string]$to = "7", [string]$classes = "cat\cats.tsv", [string]$bits = "2", [string]$out = "")
# pipe3.ps1 : texts -> 1 folds (whole sentences, pieces, single clauses, nouns), 2 units, 3 tables (with the classes of the content words), 4 dump, 5 weights, 6 tables with weights.  -texts: patterns with ; between them, relative to N
[Console]::OutputEncoding=[System.Text.Encoding]::UTF8
$N = $PSScriptRoot; Push-Location $N; $env:TXDIR = "$N\$tx"; $env:CLASSBITS = $bits; if (-not $out) { $out = $tag }
$p = $texts -split ";" | ForEach-Object { "$N\$_" }; $t = "tb\$tag"; $one = [int]$from; $two = [int]$to; $t0 = Get-Date
if ($one -le 1 -and $two -ge 1) { python -X utf8 txprep2.py "$N\$tx" $p; python -X utf8 txchunk.py "$N\$tx" | Out-Null; python -X utf8 mkalone.py "$N\$tx" | Out-Null; python -X utf8 mknoun.py "$N\$tx" | Out-Null; python -X utf8 mkwords.py "$N\$tx" | Out-Null; "pieces: $([int]((Get-Date)-$t0).TotalSeconds) s" }
if ($one -le 2 -and $two -ge 2) { python -X utf8 mkunits.py "$N\units_$tag.tsv" --assoc "$N\tb\q3\assoc.tsv" --text $p }
if ($one -le 3 -and $two -ge 3) { python -X utf8 mkall.py "$N\$t" --lists "$N\assoc\pa*.tsv" "$N\assoc\pb*.tsv" "$N\assoc\q*.tsv" --builder "$N\build_use7.py" --units "$N\units_$tag.tsv" --classes "$N\$classes" --class-bits $bits --tx "$N\$tx" --more $p; "tables: $([int]((Get-Date)-$t0).TotalSeconds) s" }
$Folds = @(); $Tune = @(); foreach ($j in 0..9) { $Folds += "f$j", "g$j", "h$j", "a$j", "n$j", "w$j" }; foreach ($i in 2..11) { $Tune += "d$i", "gd$i", "hd$i", "ad$i", "nd$i" }
$Eval = "d12", "p2", "gd12", "gp2", "hd12", "hp2", "ad12", "ap2", "nd12", "np2", "d13", "gd13", "hd13", "ad13", "nd13", "md", "tplaces", "tpeople"
if ($one -le 4 -and $two -ge 4) { python -X utf8 rankdata.py "$N\$t" "$N\rd_$tag" (($Folds + $Tune + $Eval) -join ",") --exe "$N\$exe" | Select-Object -Last 1 }
if ($one -le 5 -and $two -ge 5) { New-Item -ItemType Directory -Force "$N\rw_$out" | Out-Null; & "$N\ranktrain5.exe" "$N\rd_$tag" "$N\rw_$out" "eval=dev:d12+p2,d13:d13,gdev:gd12+gp2,hdev:hd12+hp2,adev:ad12+ap2,ndev:nd12+np2,gd13:gd13,hd13:hd13,ad13:ad13,nd13:nd13,md:md,places:tplaces,people:tpeople" ("train=" + (($Folds + $Tune) -join ",")) ($train -split " ") | Select-String "average|own|costs|weights|features" | ForEach-Object { $_.Line }; "weights: $([int]((Get-Date)-$t0).TotalSeconds) s" }
if ($one -le 6 -and $two -ge 6) { python -X utf8 addrank.py "$N\$t" "$N\rw_$out" "$N\tb\${out}r" --class-bits $bits }
Pop-Location; Get-Date -Format HH:mm:ss
