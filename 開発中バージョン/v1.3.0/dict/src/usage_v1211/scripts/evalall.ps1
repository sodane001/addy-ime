param([string]$sim, [string]$tab, [string]$tag, [string]$tune = "", [string]$base = "", [string]$tx = "", [switch]$words, [string]$sets = "d12,p2,d13")
# evalall.ps1 -sim r15 -tab w6er -tag x [-base older tag] [-tx tx4] [-words] : whole sentences (dev, d13 and with -tx also the usage texts and the tuning sets), documents, pieces, clauses, word lists
[Console]::OutputEncoding=[System.Text.Encoding]::UTF8; $N = $PSScriptRoot; Push-Location $N; $env:SHOW="0"; $env:PAR="6"; if ($tx) { $env:TXDIR="$N\$tx"; $sets="tx,d12,p2,d13,d2,d3,d4,d5,d6,d7,d8,d9,d10,d11" }
$first = if ($tune) { $tune } else { "useGroups=1" }
python -X utf8 sweep.py "$N\sim_$sim.exe" --sets $sets --tab "$N\tb\$tab" --keep "$N\pn_$tag" $first | ForEach-Object { ($_ -split " \| f0")[0] }
$pieces = "$N\tx4"; foreach ($s in "$N\md\f0.tsv", "$pieces\gd12.tsv", "$pieces\gd13.tsv") { $k = [IO.Path]::GetFileNameWithoutExtension($s); python -X utf8 mdrun.py $s "${tag}_$k=$N\sim_$sim.exe|$N\tb\$tab\ship|$tune" }
& "$N\cltest.ps1" -exe "cs_$sim.exe" -tab $tab -tag $tag -base $base -tune $tune | Where-Object { $_ -notmatch "^fixed 0, broken 0" }
if ($words) { $a = @("$N\cs_$sim.exe", "$N\tb\$tab\ship", $tag); if ($tune) { $a += $tune }; if ($base) { $a += "--base", $base }; python -X utf8 wordst.py @a }
Pop-Location; Get-Date -Format HH:mm:ss
