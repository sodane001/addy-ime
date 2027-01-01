# Addy IME v1.4.0 Full Build Script (Client DLLs + Dedicated Engine Server + WPF App + Installer)
$ErrorActionPreference = "Stop"

$env:Path = $env:Path + ";" + [System.Environment]::GetEnvironmentVariable("Path","Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path","User")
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
$dictContextBin = Join-Path $root "dict\addy_ctx.bin"
$dictShortBin = Join-Path $root "dict\addy_short.bin"
$dictCuesBin = Join-Path $root "dict\addy_cues.bin"
$dictExamplesBin = Join-Path $root "dict\addy_examples.bin"
if (-not (Test-Path -LiteralPath $dictExamplesBin -PathType Leaf)) { throw "Missing example index" }
$dictSpanBin = Join-Path $root "dict\addy_span.bin"
$dictGlyphBin = Join-Path $root "dict\addy_glyph.bin"
$dictSemanticBin = Join-Path $root "dict\addy_semantic.bin"
$rankHeader = Get-Content -LiteralPath "$srcCore\Rank138.inc" -TotalCount 12 -Encoding UTF8
foreach ($model in @($dictGlyphBin, $dictSemanticBin)) {
    $stream = [IO.File]::OpenRead($model)
    try {
        $isGlyph = $model -eq $dictGlyphBin
        $bytes = if ($isGlyph) { 40 } else { 32 }
        $meta = New-Object byte[] $bytes
        if ($stream.Read($meta, 0, $bytes) -ne $bytes -or
            [BitConverter]::ToUInt32($meta, $bytes-8) + $bytes -ne $stream.Length) {
            throw "Incomplete v1.3.8 model $model"
        }
        $magic = [Text.Encoding]::ASCII.GetString($meta, 0, 4)
        $format = [BitConverter]::ToUInt32($meta, 4)
        $table = if ($isGlyph) { 'Glyph' } else { 'Semantic' }
        $expected = 'inline constexpr uint32_t {0}Crc = 0x{1:X8}u;' -f $table, [BitConverter]::ToUInt32($meta, $bytes - 4)
        if ($rankHeader -cnotcontains $expected) { throw "Rank138.inc was trained with a different $table file" }
        $count = [BitConverter]::ToUInt32($meta, 8)
        $dim = [BitConverter]::ToUInt32($meta, 12)
        if ($isGlyph) {
            if ($magic -ne 'ADGL' -or $format -ne 1 -or $count -ne 160 -or $dim -ne 128 -or
                [BitConverter]::ToUInt32($meta, 24) + 4 -ne [BitConverter]::ToUInt32($meta, 16) -or
                [BitConverter]::ToUInt32($meta, 28) -ne 0) { throw "Incompatible model $model" }
        } elseif ($magic -ne 'ADSV' -or $format -ne 2 -or $count -lt 1 -or $count -gt 500000 -or
                  $dim -lt 16 -or $dim -gt 300 -or $dim % 4 -or
                  32 + 65537 * 4 + (18 + $dim / 2) * $count -ne $stream.Length) {
            throw "Incompatible model $model"
        }
    } finally {
        $stream.Dispose()
    }
}
$spanStream = [IO.File]::OpenRead($dictSpanBin)
try {
    $meta = New-Object byte[] 40
    if ($spanStream.Read($meta, 0, 40) -ne 40 -or [Text.Encoding]::ASCII.GetString($meta, 0, 4) -ne "ADNG" -or
        [BitConverter]::ToUInt32($meta, 4) -ne 1 -or [BitConverter]::ToUInt32($meta, 8) -ne 160 -or
        [BitConverter]::ToUInt32($meta, 12) -ne 128 -or [BitConverter]::ToUInt32($meta, 24) -lt 1 -or
        [BitConverter]::ToUInt32($meta, 28) -ne 0 -or [BitConverter]::ToUInt32($meta, 32) + 40 -ne $spanStream.Length) {
        throw "Incompatible or incomplete dict\addy_span.bin"
    }
} finally {
    $spanStream.Dispose()
}
$cueStream = [IO.File]::OpenRead($dictCuesBin)
try {
    $meta = New-Object byte[] 24
    if ($cueStream.Read($meta, 0, 24) -ne 24 -or [Text.Encoding]::ASCII.GetString($meta, 0, 4) -ne "ADSC" -or
        [BitConverter]::ToUInt32($meta, 4) -ne 1 -or [BitConverter]::ToUInt32($meta, 8) -lt 1 -or
        [BitConverter]::ToUInt32($meta, 16) + 24 -ne $cueStream.Length) {
        throw "Incompatible or incomplete dict\addy_cues.bin"
    }
} finally {
    $cueStream.Dispose()
}
$shortStream = [IO.File]::OpenRead($dictShortBin)
try {
    $meta = New-Object byte[] 24
    if ($shortStream.Read($meta, 0, 24) -ne 24 -or [Text.Encoding]::ASCII.GetString($meta, 0, 4) -ne "ADSP" -or
        [BitConverter]::ToUInt32($meta, 4) -ne 1 -or [BitConverter]::ToUInt32($meta, 8) -lt 1 -or
        [BitConverter]::ToUInt32($meta, 16) + 24 -ne $shortStream.Length) {
        throw "Incompatible or incomplete dict\addy_short.bin"
    }
} finally {
    $shortStream.Dispose()
}
if (-not (Test-Path -LiteralPath $dictContextBin -PathType Leaf)) { throw "Missing dict\addy_ctx.bin" }
$stream = [IO.File]::OpenRead($dictContextBin)
try {
    $header = New-Object byte[] 40
    if ($stream.Read($header, 0, 40) -ne 40 -or [Text.Encoding]::ASCII.GetString($header, 0, 4) -ne "ADCT" -or
        [BitConverter]::ToUInt32($header, 4) -notin @(3,4) -or
        [BitConverter]::ToUInt32($header, 32) + 40 -ne $stream.Length) {
        throw "Incompatible or incomplete dict\addy_ctx.bin"
    }
} finally {
    $stream.Dispose()
}

New-Item -ItemType Directory -Force -Path $outBin, $outInst | Out-Null

Write-Host "[1/5] Building AddyIME.Engine.exe (x64 Dedicated Conversion Server)..." -ForegroundColor Cyan
& x86_64-w64-mingw32-windres -DADDY_ENGINE "$srcCore\Resource.rc" -O coff -o "$outBin\Resource_engine.o"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& x86_64-w64-mingw32-g++ -std=c++17 -O3 -DUNICODE -D_UNICODE -mwindows -municode -static -static-libgcc -static-libstdc++ `
    "$srcCore\EngineServer.cpp" "$outBin\Resource_engine.o" `
    -o "$outBin\AddyIME.Engine.exe" `
    -lole32 -loleaut32 -luuid -luser32 -ladvapi32 -lshell32
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[2/5] Building AddyIME.dll (x64 Thin IPC Client)..." -ForegroundColor Cyan
& x86_64-w64-mingw32-windres "$srcCore\Resource.rc" -O coff -o "$outBin\Resource_x64.o"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& x86_64-w64-mingw32-g++ -std=c++17 -O3 -DUNICODE -D_UNICODE -shared -static -static-libgcc -static-libstdc++ `
    "$srcCore\DllMain.cpp" "$srcCore\TextService.cpp" "$outBin\Resource_x64.o" "$srcCore\AddyIME.def" `
    -o "$outBin\AddyIME.dll" `
    -lole32 -loleaut32 -luuid -luser32 -lgdi32 -ladvapi32 -lshell32 "-Wl,--enable-stdcall-fixup"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[3/5] Building AddyIME32.dll (x86 Thin IPC Client)..." -ForegroundColor Cyan
& i686-w64-mingw32-windres -DADDY_X86 "$srcCore\Resource.rc" -O coff -o "$outBin\Resource_x86.o"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& i686-w64-mingw32-g++ -std=c++17 -O3 -DUNICODE -D_UNICODE -shared -static -static-libgcc -static-libstdc++ `
    "$srcCore\DllMain.cpp" "$srcCore\TextService.cpp" "$outBin\Resource_x86.o" "$srcCore\AddyIME.def" `
    -o "$outBin\AddyIME32.dll" `
    -lole32 -loleaut32 -luuid -luser32 -lgdi32 -ladvapi32 -lshell32 "-Wl,--enable-stdcall-fixup"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Remove-Item -LiteralPath "$outBin\Resource_engine.o","$outBin\Resource_x64.o","$outBin\Resource_x86.o" -Force

Copy-Item "$dictJpBin" "$outBin\addy_dict.bin" -Force
Copy-Item "$dictEnBin" "$outBin\addy_en.bin" -Force
Copy-Item "$dictNetBin" "$outBin\addy_net.bin" -Force
Copy-Item "$dictExtraBin" "$outBin\addy_extra.bin" -Force
Copy-Item "$dictLmBin" "$outBin\addy_lm.bin" -Force
Copy-Item "$dictStatBin" "$outBin\addy_stat.bin" -Force
Copy-Item "$dictUseBin" "$outBin\addy_use.bin" -Force
Copy-Item -LiteralPath $dictContextBin -Destination "$outBin\addy_ctx.bin" -Force
Copy-Item -LiteralPath $dictShortBin -Destination "$outBin\addy_short.bin" -Force
Copy-Item -LiteralPath $dictExamplesBin -Destination "$outBin\addy_examples.bin" -Force
Copy-Item -LiteralPath $dictSpanBin -Destination "$outBin\addy_span.bin" -Force
Copy-Item -LiteralPath $dictSemanticBin -Destination "$outBin\addy_semantic.bin" -Force
Copy-Item -LiteralPath $dictGlyphBin -Destination "$outBin\addy_glyph.bin" -Force
Copy-Item -LiteralPath "$root\TERMS.txt", "$root\THIRD_PARTY.txt" -Destination $outBin -Force
Copy-Item -LiteralPath $dictCuesBin -Destination "$outBin\addy_cues.bin" -Force

Write-Host "[4/5] Publishing AddyIME.App.exe (.NET 10 WPF)..." -ForegroundColor Cyan
dotnet publish "$srcUi\AddyIME.App.csproj" `
    -c Release -r win-x64 --self-contained false `
    -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:DebugType=None -p:DebugSymbols=false `
    -o "$outBin"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[5/5] Compiling Inno Setup Installer (v1.4.0)..." -ForegroundColor Cyan
$iscc = @(
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe",
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 7\ISCC.exe"
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw "ISCC.exe (Inno Setup 6/7) not found." }

$tmpOut = Join-Path $env:TEMP ("AddyIME_InstallerBuild_v140_" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $tmpOut | Out-Null
$installer = Join-Path $tmpOut "AddyIME_Setup_v1.4.0.exe"
try {
    & $iscc "/O$tmpOut" "$issPath"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Copy-Item -LiteralPath $installer -Destination $outInst -Force
    $digest = (Get-FileHash -LiteralPath $installer -Algorithm SHA256).Hash
    $setupName = [IO.Path]::GetFileName($installer)
    Set-Content -LiteralPath (Join-Path $outInst "$setupName.sha256") -Encoding ASCII -Value "$digest  $setupName"
} finally {
    if (Test-Path -LiteralPath $installer -PathType Leaf) { Remove-Item -LiteralPath $installer -Force }
    if (-not (Get-ChildItem -LiteralPath $tmpOut -Force)) { Remove-Item -LiteralPath $tmpOut }
}

Write-Host "Build v1.4.0 completed successfully!" -ForegroundColor Green
Get-Item "$outBin\*","$outInst\*" | Select-Object Name, Length
