# Addy IME v1.2.10 Full Build Script (Client DLLs + Dedicated Engine Server + WPF App + Installer)
$ErrorActionPreference = "Stop"

$env:Path = [System.Environment]::GetEnvironmentVariable("Path","Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path","User")
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$srcCore = Join-Path $root "src\ime_core"
$srcUi = Join-Path $root "src\ui_app"
$outBin = Join-Path $root "build\bin"
$outInst = Join-Path $root "build\installer"
$issPath = Join-Path $root "installer\AddyIME.iss"
$dictJpBin = Join-Path $root "dict\addy_dict.bin"
$dictEnBin = Join-Path $root "dict\addy_en.bin"
$dictNetBin = Join-Path $root "dict\addy_net.bin"
$dictExtraBin = Join-Path $root "dict\addy_extra.bin"
$dictLmBin = Join-Path $root "dict\addy_lm.bin"
$dictStatBin = Join-Path $root "dict\addy_stat.bin"
$dictUseBin = Join-Path $root "dict\addy_use.bin"

New-Item -ItemType Directory -Force -Path $outBin, $outInst | Out-Null

Write-Host "[1/5] Building AddyIME.Engine.exe (x64 Dedicated Conversion Server)..." -ForegroundColor Cyan
& x86_64-w64-mingw32-windres "$srcCore\Resource.rc" -O coff -o "$outBin\Resource_x64.o"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& x86_64-w64-mingw32-g++ -std=c++17 -O3 -DUNICODE -D_UNICODE -mwindows -municode -static -static-libgcc -static-libstdc++ `
    "$srcCore\EngineServer.cpp" "$outBin\Resource_x64.o" `
    -o "$outBin\AddyIME.Engine.exe" `
    -lole32 -loleaut32 -luuid -luser32 -ladvapi32 -lshell32
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[2/5] Building AddyIME.dll (x64 Thin IPC Client)..." -ForegroundColor Cyan
& x86_64-w64-mingw32-g++ -std=c++17 -O3 -DUNICODE -D_UNICODE -shared -static -static-libgcc -static-libstdc++ `
    "$srcCore\DllMain.cpp" "$srcCore\TextService.cpp" "$outBin\Resource_x64.o" "$srcCore\AddyIME.def" `
    -o "$outBin\AddyIME.dll" `
    -lole32 -loleaut32 -luuid -luser32 -lgdi32 -ladvapi32 -lshell32 "-Wl,--enable-stdcall-fixup"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[3/5] Building AddyIME32.dll (x86 Thin IPC Client)..." -ForegroundColor Cyan
& i686-w64-mingw32-windres "$srcCore\Resource.rc" -O coff -o "$outBin\Resource_x86.o"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& i686-w64-mingw32-g++ -std=c++17 -O3 -DUNICODE -D_UNICODE -shared -static -static-libgcc -static-libstdc++ `
    "$srcCore\DllMain.cpp" "$srcCore\TextService.cpp" "$outBin\Resource_x86.o" "$srcCore\AddyIME.def" `
    -o "$outBin\AddyIME32.dll" `
    -lole32 -loleaut32 -luuid -luser32 -lgdi32 -ladvapi32 -lshell32 "-Wl,--enable-stdcall-fixup"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Remove-Item "$outBin\Resource_x64.o","$outBin\Resource_x86.o" -Force

Copy-Item "$dictJpBin" "$outBin\addy_dict.bin" -Force
Copy-Item "$dictEnBin" "$outBin\addy_en.bin" -Force
Copy-Item "$dictNetBin" "$outBin\addy_net.bin" -Force
Copy-Item "$dictExtraBin" "$outBin\addy_extra.bin" -Force
Copy-Item "$dictLmBin" "$outBin\addy_lm.bin" -Force
Copy-Item "$dictStatBin" "$outBin\addy_stat.bin" -Force
Copy-Item "$dictUseBin" "$outBin\addy_use.bin" -Force

Write-Host "[4/5] Publishing AddyIME.App.exe (.NET 10 WPF)..." -ForegroundColor Cyan
dotnet publish "$srcUi\AddyIME.App.csproj" `
    -c Release -r win-x64 --self-contained false `
    -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:DebugType=None -p:DebugSymbols=false `
    -o "$outBin"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[5/5] Compiling Inno Setup Installer (v1.2.10)..." -ForegroundColor Cyan
$iscc = @(
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe",
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe"
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw "ISCC.exe (Inno Setup 6) not found." }

$tmpOut = Join-Path $env:TEMP "AddyIME_InstallerBuild_v1210"
New-Item -ItemType Directory -Force -Path $tmpOut | Out-Null
& $iscc "/O$tmpOut" "$issPath"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Copy-Item "$tmpOut\AddyIME_Setup_v1.2.10.exe" "$outInst\AddyIME_Setup_v1.2.10.exe" -Force
Remove-Item $tmpOut -Recurse -Force

Write-Host "Build v1.2.10 completed successfully!" -ForegroundColor Green
Get-Item "$outBin\*","$outInst\*" | Select-Object Name, Length
