# Addy IME v1.2.1 legacy regression run.
#
#   powershell -ExecutionPolicy Bypass -File run_regress.ps1                 # build + run every set (stat on / off)
#   powershell -ExecutionPolicy Bypass -File run_regress.ps1 -Sets set77     # only some sets
#   powershell -ExecutionPolicy Bypass -File run_regress.ps1 -NoBuild        # reuse regress.exe
#   powershell -ExecutionPolicy Bypass -File run_regress.ps1 -Rebaseline     # regenerate baseline_*.tsv from v1.2.0
#
# For every set it runs regress.exe (built from v1.2.1\src\ime_core) against v1.2.1\dict twice:
#   stat=1  with addy_stat.bin   -> out_stat1_<set>.tsv, differences from the baseline in diff_<set>.txt
#   stat=0  without addy_stat.bin -> out_stat0_<set>.tsv, MUST be identical to the baseline (v1.2.0 behaviour);
#                                    any difference is written to diff_<set>_stat0.txt and the script exits 1.
# baseline_<set>.tsv = the same harness built against the untouched v1.2.0 tree (v1.2.0\src\ime_core + v1.2.0\dict).
# The table is also written to summary.txt (UTF-8). This file is ASCII on purpose (Windows PowerShell 5.1).
param(
    [switch]$Rebaseline,
    [switch]$NoBuild,
    [int]$Reps = 3,
    [string[]]$Sets
)

$env:Path = [System.Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path", "User")
$here = $PSScriptRoot
$v121 = (Resolve-Path (Join-Path $here "..\..")).Path
$v120 = Join-Path (Split-Path $v121 -Parent) "v1.2.0"
$utf8 = New-Object System.Text.UTF8Encoding $false
$allSets = "set77", "basic143", "long300", "trending263", "pre12_real60", "pre12_regress67", "pre12_stress118", "pre12_round2_57"
if (-not $Sets -or $Sets.Count -eq 0) { $Sets = $allSets }

function Invoke-Compile([string]$inc, [string]$outExe, [string[]]$defs) {
    $a = @("-std=c++17", "-O2", "-DUNICODE", "-D_UNICODE") + $defs + @("-municode", "-static", "-I", $inc,
        (Join-Path $here "regress.cpp"), "-o", $outExe, "-lole32", "-loleaut32", "-luuid", "-luser32", "-ladvapi32", "-lshell32")
    & x86_64-w64-mingw32-g++ @a
    return ($LASTEXITCODE -eq 0)
}

function Read-Summary([string]$line) {
    $h = @{}
    foreach ($m in [regex]::Matches($line, '(\w+)=(\S+)')) { $h[$m.Groups[1].Value] = $m.Groups[2].Value }
    return $h
}

if ($Rebaseline) {
    if (-not (Test-Path (Join-Path $v120 "src\ime_core\Dictionary.h"))) { Write-Host "v1.2.0 tree not found: $v120"; exit 2 }
    Write-Host "building the v1.2.0 baseline harness ..."
    if (-not (Invoke-Compile (Join-Path $v120 "src\ime_core") (Join-Path $here "regress_v120.exe") @("-DREGRESS_V120"))) { Write-Host "BASELINE BUILD FAILED"; exit 2 }
    $sum = @()
    foreach ($s in $allSets) {
        $o = & (Join-Path $here "regress_v120.exe") (Join-Path $v120 "dict") 0 (Join-Path $here "in_$s.tsv") (Join-Path $here "baseline_$s.tsv") $Reps
        if ($LASTEXITCODE -ne 0) { Write-Host "baseline run failed for $s"; exit 2 }
        $sum += "$s`t$o"
        Write-Host "baseline $s : $o"
    }
    [IO.File]::WriteAllLines((Join-Path $here "baseline_summary.txt"), $sum, $utf8)
}

if (-not $NoBuild) {
    Write-Host "building regress.exe against $v121\src\ime_core ..."
    if (-not (Invoke-Compile (Join-Path $v121 "src\ime_core") (Join-Path $here "regress.exe") @())) { Write-Host "BUILD FAILED"; exit 2 }
}
$exe = Join-Path $here "regress.exe"
if (-not (Test-Path $exe)) { Write-Host "regress.exe not found (run without -NoBuild)"; exit 2 }

$baseSum = @{}
$bsPath = Join-Path $here "baseline_summary.txt"
if (Test-Path $bsPath) {
    foreach ($l in [IO.File]::ReadAllLines($bsPath, $utf8)) { $p = $l -split "`t", 2; if ($p.Count -eq 2) { $baseSum[$p[0]] = Read-Summary $p[1] } }
}

# out.tsv columns
$C_READ = 0; $C_EXP = 1; $C_SPACE = 2; $C_SPACEHIT = 3; $C_PATH = 4; $C_CLAUSES = 5; $C_TOP3 = 6; $C_CONVHIT = 7; $C_SPAN = 8; $C_SPANHIT = 9

function Get-Mark([string]$b, [string]$a) {
    if ($b -eq "0" -and $a -eq "1") { return "  [FIXED]" }
    if ($b -eq "1" -and $a -eq "0") { return "  [BROKEN]" }
    return ""
}

$table = @()
$table += ("{0,-16} {1,4} {2,5}  {3,-13} {4,-13} {5,-13} {6,5} {7,5} {8,5} {9,5}  {10,8} {11,8}" -f `
    "set", "stat", "items", "space(base)", "convert(base)", "span(base)", "diff", "dSpc", "dTop3", "dSpan", "space_ms", "conv_ms")
$invariantBroken = $false

foreach ($s in $Sets) {
    $inFile = Join-Path $here "in_$s.tsv"
    $baseFile = Join-Path $here "baseline_$s.tsv"
    if (-not (Test-Path $inFile)) { Write-Host "missing input: $inFile"; continue }
    if (-not (Test-Path $baseFile)) { Write-Host "missing baseline: $baseFile (run with -Rebaseline)"; continue }
    $base = [IO.File]::ReadAllLines($baseFile, $utf8)
    foreach ($mode in 1, 0) {
        $outFile = Join-Path $here "out_stat${mode}_$s.tsv"
        $o = & $exe (Join-Path $v121 "dict") $mode $inFile $outFile $Reps
        if ($LASTEXITCODE -ne 0) { Write-Host "regress.exe failed: set=$s stat=$mode exit=$LASTEXITCODE (4 = personal data was loaded) $o"; $invariantBroken = $true; continue }
        $r = Read-Summary ([string]$o)
        $now = [IO.File]::ReadAllLines($outFile, $utf8)
        $diffFile = Join-Path $here ($(if ($mode -eq 1) { "diff_$s.txt" } else { "diff_${s}_stat0.txt" }))
        $d = New-Object System.Collections.Generic.List[string]
        $nDiff = 0; $nSpace = 0; $nTop3 = 0; $nSpan = 0; $fixed = 0; $broken = 0
        if ($now.Count -ne $base.Count) { $d.Add("LINE COUNT DIFFERS: baseline=$($base.Count) now=$($now.Count)"); $nDiff = [Math]::Abs($now.Count - $base.Count) }
        $n = [Math]::Min($now.Count, $base.Count)
        for ($i = 0; $i -lt $n; $i++) {
            if ($now[$i] -ceq $base[$i]) { continue }
            $nDiff++
            $b = $base[$i] -split "`t"; $a = $now[$i] -split "`t"
            $hdr = "#$($i + 1)  $($b[$C_READ])"
            if ($b[$C_EXP]) { $hdr += "    (expected: $($b[$C_EXP]))" }
            $d.Add($hdr)
            if ($b[$C_SPACE] -cne $a[$C_SPACE]) {
                $nSpace++
                $mk = Get-Mark $b[$C_SPACEHIT] $a[$C_SPACEHIT]
                if ($mk -eq "  [FIXED]") { $fixed++ } elseif ($mk -eq "  [BROKEN]") { $broken++ }
                $d.Add("    space  : $($b[$C_SPACE])  ->  $($a[$C_SPACE])$mk")
            }
            if ($b[$C_CLAUSES] -cne $a[$C_CLAUSES] -or $b[$C_PATH] -cne $a[$C_PATH]) { $d.Add("    clauses: [$($b[$C_PATH])] $($b[$C_CLAUSES])  ->  [$($a[$C_PATH])] $($a[$C_CLAUSES])") }
            if ($b[$C_TOP3] -cne $a[$C_TOP3]) { $nTop3++; $d.Add("    top3   : $($b[$C_TOP3])  ->  $($a[$C_TOP3])$(Get-Mark $b[$C_CONVHIT] $a[$C_CONVHIT])") }
            if ($b[$C_SPAN] -cne $a[$C_SPAN]) { $nSpan++; $d.Add("    span   : $($b[$C_SPAN])  ->  $($a[$C_SPAN])$(Get-Mark $b[$C_SPANHIT] $a[$C_SPANHIT])") }
        }
        if ($nDiff -gt 0) {
            $head = @("set=$s stat=$mode : $nDiff of $n lines differ from baseline_$s.tsv (space $nSpace, top3 $nTop3, span $nSpan; Space-key result fixed $fixed, broken $broken)", "before (v1.2.0)  ->  after (v1.2.1)", "")
            [IO.File]::WriteAllLines($diffFile, [string[]]($head + $d.ToArray()), $utf8)
        } elseif (Test-Path $diffFile) { Remove-Item $diffFile -Confirm:$false }
        if ($mode -eq 0 -and $nDiff -gt 0) { $invariantBroken = $true }

        $bs = $baseSum[$s]
        $fmt = { param($k) if ([int]$r["expected"] -gt 0) { $bv = "?"; if ($bs) { $bv = $bs[$k] }; "{0}/{1} ({2})" -f $r[$k], $r["expected"], $bv } else { "-" } }
        $table += ("{0,-16} {1,4} {2,5}  {3,-13} {4,-13} {5,-13} {6,5} {7,5} {8,5} {9,5}  {10,8} {11,8}" -f `
            $s, $mode, $r["items"], (& $fmt "pass_space"), (& $fmt "pass_convert"), (& $fmt "pass_span"), $nDiff, $nSpace, $nTop3, $nSpan, $r["avg_space_ms"], $r["avg_convert_ms"])
    }
}

$table += ""
$table += "space = Space key (sim.cpp path), convert = one Convert() call #1 (pre.12 criterion), span = ConvertJpSpanSmart (77-set criterion)"
$table += "(base) = v1.2.0 pass count. diff = lines differing from baseline; dSpc/dTop3/dSpan = lines whose column differs."
if ($invariantBroken) { $table += "RESULT: FAIL - stat=0 differs from the v1.2.0 baseline (see diff_<set>_stat0.txt) or a run failed" }
else { $table += "RESULT: OK - stat=0 is identical to the v1.2.0 baseline for every set" }
[IO.File]::WriteAllLines((Join-Path $here "summary.txt"), [string[]]$table, $utf8)
$table | ForEach-Object { Write-Host $_ }
if ($invariantBroken) { exit 1 }
exit 0
