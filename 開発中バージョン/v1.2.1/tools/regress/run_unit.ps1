# Builds stat_unit.cpp against v1.2.1\src\ime_core and runs it on v1.2.1\dict.
#   powershell -ExecutionPolicy Bypass -File run_unit.ps1
# The full report is stat_unit_report.txt (UTF-8). Exit code: 0 = every check passed, 1 = a check failed,
# 2 = build failed, 3 = the test program crashed. ASCII on purpose (Windows PowerShell 5.1).
$env:Path = [System.Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path", "User")
$here = $PSScriptRoot
$v121 = (Resolve-Path (Join-Path $here "..\..")).Path
& x86_64-w64-mingw32-g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -municode -static -I (Join-Path $v121 "src\ime_core") (Join-Path $here "stat_unit.cpp") -o (Join-Path $here "stat_unit.exe") -lole32 -loleaut32 -luuid -luser32 -ladvapi32 -lshell32
if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED"; exit 2 }
$report = Join-Path $here "stat_unit_report.txt"
& (Join-Path $here "stat_unit.exe") (Join-Path $v121 "dict") $report
$code = $LASTEXITCODE
$utf8 = New-Object System.Text.UTF8Encoding $false
$lines = [IO.File]::ReadAllLines($report, $utf8)
$fails = @($lines | Where-Object { $_.StartsWith("FAIL") })
Write-Host ("checks failed: {0}   (details: {1})" -f $fails.Count, $report)
exit $code