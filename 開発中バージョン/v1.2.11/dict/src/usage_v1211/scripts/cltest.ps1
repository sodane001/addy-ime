# cltest.ps1 -exe cs_r13.exe -tab w6c -tag r13c [-kinds left,alone,noun] [-ms 0] [-base r12c] : clauses typed one by one, with the tables <tab>\ship for d12, p2, d13
param([string]$exe,[string]$tab,[string]$tag,[string]$kinds="left,alone,noun",[int]$ms=0,[string]$base="",[string]$tune="",[int]$list=0)
[Console]::OutputEncoding=[System.Text.Encoding]::UTF8; $N="$env:TEMP\claude\s\535154392345\scratchpad\v1211"; $V11="D:\自作ソフト\Addy IME\開発中バージョン\v1.2.11"
$env:ADDY_CLAUSE_WORK="$N\cl"; $env:ADDY_TUNE=$tune; $T="$N\tabs_$tab"
foreach($s in "d12","p2","d13"){ if(-not (Test-Path "$T\$s")){ New-Item -ItemType Directory -Force "$T\$s" | Out-Null; Get-ChildItem "$N\tb\$tab\ship\*.bin" | ForEach-Object { New-Item -ItemType HardLink -Path "$T\$s\$($_.Name)" -Target $_.FullName | Out-Null } } }
$jobs=@(); foreach($k in $kinds.Split(",")){ foreach($s in "d12","p2","d13"){ $jobs += Start-Process -NoNewWindow -PassThru -RedirectStandardOutput "$N\cl\log_${tag}_${k}_$s.txt" python -ArgumentList @("-I","-X","utf8","`"$V11\tools\clause\clause.py`"","run","`"$N\$exe`"",$tag,$k,$s,"--tables","`"$T`"","--ms",$ms) } }
$jobs | Wait-Process; $env:ADDY_TUNE=""
foreach($k in $kinds.Split(",")){ $a=@($(if($base){$base}else{$tag}),$tag); python -I -X utf8 "$V11\tools\clause\clause.py" score @a $k d12,p2 --list $list; python -I -X utf8 "$V11\tools\clause\clause.py" score @a $k d13 }
