# Addy IME v1.2.10: rebuilds dict\addy_use.bin from the texts in this folder (a few minutes; the shipped file, byte for byte).
#   powershell -ExecutionPolicy Bypass -File build.ps1 [-out other.bin]
# ASCII on purpose (Windows PowerShell 5.1).
param($out = "")
$here = $PSScriptRoot
if (-not $out) { $out = Join-Path (Split-Path (Split-Path $here)) "addy_use.bin" }
$texts = "t", "n", "u", "v", "w" | ForEach-Object { Join-Path $here "text\$($_)*.txt" }
python -I -X utf8 (Join-Path $here "build_v1210_usage.py") $out --readings (Join-Path $here "rare_readings.tsv") --sets d2,d3,d4,d5,d6,d7,d8,d9,d10,d11,full1,full2,full3 --text @texts
(Get-FileHash $out).Hash
