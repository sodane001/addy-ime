# Addy IME v1.2.3 (v1.2.9: colloc_v129_*, TopicData129.inc; PriorData.inc is generated separately, see prior_v129\): rebuild the collocation tables of the engine from every source file.
#   powershell -ExecutionPolicy Bypass -File build_colloc.ps1
# Reads colloc_v121_*.tsv (v1.2.1 rows) and colloc_v123_*.tsv (v1.2.3 rows) next to this script and writes
# src\ime_core\CollocationData.inc (prefix rows) and CollocationLemmaData.inc (lemma rows).
# v1.2.8: also the topic table (topic_v128*.tsv -> TopicData.inc, build_topic.py) and the word list of the statistical
# model (vocab_v128_*.tsv -> VocabData.inc, mkvocab.py): this one script rebuilds every generated table of the engine.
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
$files += @(Get-ChildItem $here -Filter "colloc_v128_*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
$files += @(Get-ChildItem $here -Filter "colloc_v129_*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
python -I -X utf8 (Join-Path $here "build_v123_colloc.py") build (Join-Path $v "src\ime_core") @files
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$topic = @(Get-ChildItem $here -Filter "topic_v128*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
python -I -X utf8 (Join-Path $here "build_topic.py") (Join-Path $v "src\ime_core") @topic
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
# v1.2.9: the scene topic table (topic_v128 + topic_v129 with @scenes -> TopicData129.inc, build_topic129.py).
$topic129 = $topic + @(Get-ChildItem $here -Filter "topic_v129*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
python -I -X utf8 (Join-Path $here "build_topic129.py") (Join-Path $v "src\ime_core") "--out=TopicData129.inc" @topic129
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$vocab = @(Get-ChildItem $here -Filter "vocab_v128_*.tsv" | Sort-Object Name | ForEach-Object { $_.FullName })
python -I -X utf8 (Join-Path $here "mkvocab.py") (Join-Path $v "src\ime_core\VocabData.inc") @vocab
exit $LASTEXITCODE
