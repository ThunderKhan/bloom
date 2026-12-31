param([string]$OutputDirectory, [switch]$CheckOnly)

$ErrorActionPreference = 'Stop'
if ($PSVersionTable.PSVersion -lt [version]'7.4') {
    throw 'Use PowerShell 7.4 or newer (pwsh.exe) for the recorder build.'
}
if (!$IsWindows -or ![Environment]::Is64BitProcess) { throw 'Use Windows x64 with 64-bit PowerShell.' }
$PSNativeCommandUseErrorActionPreference = $true
if ($OutputDirectory) {
    # Resolve before entering the source tree so relative paths follow the caller.
    $OutputDirectory = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory)
    if (Test-Path -LiteralPath $OutputDirectory) { throw 'Choose a new output folder. The requested path already exists.' }
}

$sdk = '10.0.26100.0'
$issues = @()
$compiler = "$env:ProgramFiles\LLVM\bin\clang.exe"
if (!(Test-Path -LiteralPath $compiler -PathType Leaf)) {
    $compiler = (Get-Command clang.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
}
try {
    if (!$compiler) { throw 'clang.exe was not found' }
    $clang = @(& $compiler --version)
    if ($clang[0] -notmatch 'clang version 20\.1\.8\b') { throw "Found $($clang[0]) at $compiler" }
} catch { $issues += "Install LLVM 20.1.8 x64. $_" }

try {
    $python = (Get-Command python.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
    & $python -c 'import json, pathlib, struct, sys, wave; compile(pathlib.Path(sys.argv[1]).read_bytes(), sys.argv[1], "exec"); sys.exit(sys.version_info.major != 3)' "$PSScriptRoot\check.py"
} catch { $issues += 'Install Python 3 with the standard library and put python.exe on PATH.' }

$finder = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
try {
    if (!(Test-Path -LiteralPath $finder)) { throw 'Visual Studio Installer was not found.' }
    $vs = & $finder -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'No x64 C++ desktop tools were found.' }
    $vars = "$vs\VC\Auxiliary\Build\vcvarsall.bat"
    $settings = cmd.exe /d /c "call `"$vars`" x64 $sdk >nul && set"
    if ($settings -notcontains "WindowsSDKVersion=$sdk\") { throw "Expected Windows SDK $sdk." }
} catch { $issues += "Install Visual Studio x64 C++ desktop tools and Windows SDK $sdk. $_" }
if ($issues.Count) { throw ($issues -join [Environment]::NewLine) }
Write-Host "Recorder prerequisites found. SDK $sdk, $($clang[0]), Python at $python"
if ($CheckOnly) { return }

$dir = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid()))
Push-Location $PSScriptRoot
try {
    foreach ($line in $settings) {
        if ($line -match '^(Path|INCLUDE|LIB|LIBPATH|WindowsSdkDir|WindowsSDKVersion|VCToolsInstallDir)=(.*)$') {
            Set-Item "Env:$($Matches[1])" $Matches[2]
        }
    }
    $env:PATH = "$(Split-Path -Parent $compiler);$env:PATH"
    if ($env:WindowsSDKVersion.TrimEnd('\') -ne $sdk) { throw 'SDK mismatch' }
    Write-Host "SDK $sdk, $($clang[0]), OS $([Environment]::OSVersion.Version)"
    & $python -B -O test_check.py -v
    $zip = "$dir\blood.zip"
    Invoke-WebRequest 'https://github.com/anomalyco/blood/releases/download/v0.0.26/blood-0.0.26-windows-x86_64.zip' -OutFile $zip
    if ((Get-FileHash $zip).Hash -ne '99ce754484151e748bb0a02d67c5e2889c25ba56f1b1a805a28bc4d96d3f3cbb') {
        throw 'Unexpected compiler digest'
    }
    Expand-Archive $zip -DestinationPath "$dir\tools"
    $tool = @(Get-ChildItem "$dir\tools" -Recurse -File -Filter blood.exe)
    if ($tool.Count -ne 1) { throw 'Expected exactly one Blood compiler' }
    $blood = $tool[0].FullName
    $env:BLOOD_CC = $compiler
    & $blood --version
    foreach ($part in 'session','clock','focus') {
        $symbol = @{session='record_command';clock='record_time';focus='record_point'}[$part]
        $src = New-Item -ItemType Directory "$dir\$part\src" -Force
        Copy-Item "..\..\core\$part\$part.blood" $src
        Copy-Item "$part-bridge.blood" "$src\bridge.blood"
        "Package { name: ""bloom_$part"", src: ""src"", caps: [], ffi: Ffi { symbols: [""$symbol""] } }" | Set-Content "$dir\$part\package.blood"
        Push-Location "$dir\$part"
        try {
            & $blood check
            & $blood lint
            & $blood build "bloom_$part" --offline --emit cdylib --emit-header "$dir\record_$part.h" -o "$dir\record_$part.dll"
        } finally { Pop-Location }
    }
    & rc.exe /nologo /fo "$dir\start.res" ..\..\ui\start\start.rc
    & cl.exe /nologo /std:c++20 /EHsc /W4 /O2 /DUNICODE /D_UNICODE "/I$dir" main.cpp "$dir\start.res" "$dir\record_session.lib" "$dir\record_clock.lib" "$dir\record_focus.lib" d3d11.lib user32.lib gdi32.lib shell32.lib uuid.lib dxgi.lib ksuser.lib propsys.lib wtsapi32.lib mf.lib mfplat.lib mfreadwrite.lib mfuuid.lib ole32.lib oleaut32.lib windowsapp.lib "/Fo$dir\main.obj" "/Fe$dir\BloomRecord.exe"
    & cl.exe /nologo /std:c++20 /EHsc /W4 /O2 /DUNICODE /D_UNICODE "/I$dir" test.cpp "$dir\record_session.lib" "$dir\record_clock.lib" "$dir\record_focus.lib" d3d11.lib user32.lib gdi32.lib shell32.lib uuid.lib dxgi.lib ksuser.lib propsys.lib wtsapi32.lib mf.lib mfplat.lib mfreadwrite.lib mfuuid.lib ole32.lib oleaut32.lib windowsapp.lib "/Fo$dir\test.obj" "/Fe$dir\host.exe"
    & "$dir\host.exe" $dir.FullName
    & $python check.py $dir.FullName
    if ($OutputDirectory) {
        $out = New-Item -ItemType Directory -Path $OutputDirectory
        Copy-Item "..\..\ui\start\tween-LICENSE.txt" -Destination $out
        foreach ($name in 'BloomRecord.exe','record_clock.dll','record_focus.dll','record_session.dll') {
            Copy-Item -LiteralPath "$dir\$name" -Destination $out
        }
    }
} finally {
    Pop-Location
    Remove-Item -Recurse -Force -LiteralPath $dir.FullName
}


