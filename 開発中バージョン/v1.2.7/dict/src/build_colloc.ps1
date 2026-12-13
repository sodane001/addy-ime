# Addy IME v1.2.3: rebuild the collocation tables of the engine from every source file.
#   powershell -ExecutionPolicy Bypass -File build_colloc.ps1
# Reads colloc_v121_*.tsv (v1.2.1 rows) and colloc_v123_*.tsv (v1.2.3 rows) next to this script and writes
# src\ime_core\CollocationData.inc (prefix rows) and CollocationLemmaData.inc (lemma rows).
# The engine must be recompiled afterwards (build.ps1, or tools\sim\sim.cpp for the simulator).
# ASCII on purpose (Windows PowerShell 5.1).
$here = $PSScriptRoot
$v = Split-Path (Split-Path $here -Parent) -Parent
$files = @(Get-ChildItem $here -Filter "colloc_v121_*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
$files += @(Get-ChildItem $here -Filter "colloc_v123_*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
$files += @(Get-ChildItem $here -Filter "colloc_v124_*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
$files += @(Get-ChildItem $here -Filter "colloc_v125_*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
$files += @(Get-ChildItem $here -Filter "colloc_v126_*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
$files += @(Get-ChildItem $here -Filter "colloc_v127_*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
python -I -X utf8 (Join-Path $here "build_v123_colloc.py") build (Join-Path $v "src\ime_core") @files
exit $LASTEXITCODE
