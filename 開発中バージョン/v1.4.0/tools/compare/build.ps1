$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).ProviderPath
$release = Join-Path $root 'build\compare'
$dict = Join-Path $root 'build\bin'
if (-not (Test-Path -LiteralPath "$dict\addy_glyph.bin")) { throw 'Build v1.3.8 before the comparison tool.' }
New-Item -ItemType Directory -Force -Path $release | Out-Null
foreach ($tag in '137','138') {
    $core = if ($tag -eq '137') { Join-Path $root '..\v1.3.7\src\ime_core' } else { Join-Path $root '..\v1.3.8\src\ime_core' }
    if (-not (Test-Path -LiteralPath "$core\Dictionary.h")) { throw "Missing $core" }
    x86_64-w64-mingw32-g++ -std=c++17 -O3 -DUNICODE -D_UNICODE -municode -static "-DADDY_COMPARE_VERSION=$tag" -I $core -I "$root\tools" "$PSScriptRoot\worker.cpp" -o "$release\Convert$tag.exe" -lole32 -loleaut32 -luuid -luser32 -ladvapi32 -lshell32
    if ($LASTEXITCODE) { throw "Failed to compile v$tag" }
    Write-Output "Built Convert$tag.exe"
}
dotnet publish "$PSScriptRoot\Compare.csproj" -c Release -r win-x64 --self-contained false -o $release -p:NuGetAudit=false
if ($LASTEXITCODE) { throw 'Failed to publish comparison window' }
$check = Start-Process -FilePath "$release\AddyIME.Compare.exe" -ArgumentList '--check' -WindowStyle Hidden -PassThru -Wait
if ($check.ExitCode) { throw "Comparison check failed with code $($check.ExitCode)" }
Write-Output "Verified $release\AddyIME.Compare.exe"
