# Builds the unit tests against src\ime_core of this version and runs them on its dict folder.
#   powershell -ExecutionPolicy Bypass -File run_unit.ps1 [-Only stat_unit|typing_unit|short_inflection_unit|short_pair_unit]
#   stat_unit.cpp    the word model, the rules and the tables of the engine
#   typing_unit.cpp  (v1.2.10) what the text service asks for: digits, English words, the text before the sentence, clauses cut
#                    anew, the candidate list, personal learning (in a temporary folder, never the files of this PC), and texts
#                    typed key by key
#   short_inflection_unit.cpp and short_pair_unit.cpp  short verb forms and omitted particles
# The full reports are <name>_report.txt (UTF-8). Exit code: 0 = every check passed, 1 = a check failed,
# 2 = build failed, other = the test program crashed. ASCII on purpose (Windows PowerShell 5.1).
param([string]$Only = "")
$env:Path = $env:Path + ";" + [System.Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path", "User")
$here = $PSScriptRoot
$root = (Resolve-Path (Join-Path $here "..\..")).Path
$utf8 = New-Object System.Text.UTF8Encoding $false
$worst = 0
foreach ($name in "stat_unit", "typing_unit", "short_inflection_unit", "short_pair_unit") {
    if ($Only -and $Only -ne $name) { continue }
    $exe = Join-Path $here "$name.exe"
    & x86_64-w64-mingw32-g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -municode -static -I (Join-Path $root "src\ime_core") (Join-Path $here "$name.cpp") -o $exe -lole32 -loleaut32 -luuid -luser32 -ladvapi32 -lshell32
    if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED: $name"; exit 2 }
    $report = Join-Path $here "$($name)_report.txt"
    if ($name -eq "short_inflection_unit" -or $name -eq "short_pair_unit") {
        $file = if ($name -eq "short_inflection_unit") { "addy_short.bin" } else { "addy_stat.bin" }
        $summary = & $exe (Join-Path (Join-Path $root "dict") $file)
        $code = $LASTEXITCODE
        [IO.File]::WriteAllText($report, ($summary -join [Environment]::NewLine) + [Environment]::NewLine, $utf8)
        Write-Host $summary
        if ($code -ne 0) { $worst = $code }
        continue
    }
    if ($name -eq "typing_unit" -or $name -eq "stat_unit") {
        $temp = (Resolve-Path -LiteralPath ([IO.Path]::GetTempPath())).Path.TrimEnd('\')
        $work = Join-Path $temp ("addy_unit_" + [guid]::NewGuid().ToString("N"))
        New-Item -ItemType Directory -Path $work | Out-Null
        try {
            if ($name -eq "stat_unit") {
                # The model tests mutate private copies beside the executable.
                # Avoid random writes on the source drive and consecutive run collisions.
                $localExe = Join-Path $work "stat_unit.exe"
                Copy-Item -LiteralPath $exe -Destination $localExe -ErrorAction Stop
                & $localExe (Join-Path $root "dict") $report
            } else {
                & $exe (Join-Path $root "dict") $work $report
            }
            $code = $LASTEXITCODE
        } finally {
            $resolved = (Resolve-Path -LiteralPath $work).Path
            if ($resolved -eq $work -and [IO.Path]::GetDirectoryName($resolved) -eq $temp) {
                Remove-Item -LiteralPath $resolved -Recurse -Force
            }
        }
    } else {
        & $exe (Join-Path $root "dict") $report
        $code = $LASTEXITCODE
    }
    $lines = [IO.File]::ReadAllLines($report, $utf8)
    $fails = @($lines | Where-Object { $_.StartsWith("FAIL") })
    Write-Host ("{0}: exit code {1}, checks failed: {2}   (details: {3})" -f $name, $code, $fails.Count, $report)
    if ($code -ne 0) { $worst = $code }
}
exit $worst
