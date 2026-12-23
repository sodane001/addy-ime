param([string]$tag = "cur", [string]$core = "")
# builds the sentence simulator from the v1.2.11 source -> cs_<tag>.exe (words and clauses) in this folder
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$N = $PSScriptRoot
$V = (Get-ChildItem "D:\" -Directory | ForEach-Object { Join-Path $_.FullName "Addy IME" } | Where-Object { Test-Path $_ } | Select-Object -First 1)
$V = (Get-ChildItem $V -Directory | ForEach-Object { Join-Path $_.FullName "v1.2.11" } | Where-Object { Test-Path "$_\src\ime_core" } | Select-Object -First 1)
if (-not $core) { $core = "$V\src\ime_core" }
$env:Path = [System.Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path", "User")
$o = "$N\cs_$tag.exe"; if (Test-Path $o) { Remove-Item $o -Force }
$t0 = Get-Date
$ErrorActionPreference = "Continue"
$a = @("-std=c++17", "-O2", "-DUNICODE", "-D_UNICODE", "-municode", "-static", "-include", "`"$N\mscache.h`"", "-DHAS_LEFT", "-DHAS_PIECES", "-I", "`"$core`"", "`"$V\tools\clause\clausesim.cpp`"", "-o", "`"$o`"", "-lole32", "-loleaut32", "-luuid", "-luser32", "-ladvapi32", "-lshell32")
$p = Start-Process -NoNewWindow -PassThru -Wait -RedirectStandardError "$N\c11_$tag.log" x86_64-w64-mingw32-g++ -ArgumentList $a
if (Test-Path $o) { "ok $tag $([math]::Round(((Get-Date)-$t0).TotalSeconds)) s" } else { "FAIL"; Get-Content "$N\c11_$tag.log" | Select-String "error" | Select-Object -First 10 | ForEach-Object { $_.Line }; exit 1 }
