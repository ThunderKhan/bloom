param([string]$OutputDirectory)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$dir = New-Item -Type Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid()))
Push-Location $PSScriptRoot
try {
    $sdk = '10.0.26100.0'
    $llvm = "$env:ProgramFiles\LLVM\bin"
    $env:PATH = "$llvm;$env:PATH"
    $clang = & clang.exe --version
    if ($clang[0] -notmatch 'clang version 20\.1\.8\b') { throw "Expected LLVM 20.1.8, got $clang" }
    $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Install the x64 C++ desktop tools' }
    $vars = "$vs\VC\Auxiliary\Build\vcvarsall.bat"
    $settings = cmd.exe /d /c "call `"$vars`" x64 $sdk >nul && set"
    foreach ($line in $settings) {
        if ($line -match '^(Path|INCLUDE|LIB|LIBPATH|WindowsSdkDir|WindowsSDKVersion|VCToolsInstallDir)=(.*)$') {
            Set-Item "Env:$($Matches[1])" $Matches[2]
        }
    }
    if ($env:WindowsSDKVersion.TrimEnd('\') -ne $sdk) { throw 'SDK mismatch' }
    Write-Host "SDK $sdk, $($clang[0]), OS $([Environment]::OSVersion.Version)"
    $zip = "$dir\blood.zip"
    Invoke-WebRequest 'https://github.com/anomalyco/blood/releases/download/v0.0.26/blood-0.0.26-windows-x86_64.zip' -OutFile $zip
    if ((Get-FileHash $zip).Hash -ne '99ce754484151e748bb0a02d67c5e2889c25ba56f1b1a805a28bc4d96d3f3cbb') {
        throw 'Unexpected compiler digest'
    }
    Expand-Archive $zip -DestinationPath "$dir\tools"
    $tool = @(Get-ChildItem "$dir\tools" -Recurse -File -Filter blood.exe)
    if ($tool.Count -ne 1) { throw 'Expected exactly one Blood compiler' }
    $blood = $tool[0].FullName
    $env:BLOOD_CC = "$llvm\clang.exe"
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
    python check.py $dir.FullName
    if ($OutputDirectory) {
        $out = New-Item -ItemType Directory -Path $OutputDirectory
        Copy-Item "..\..\ui\start\tween-LICENSE.txt" -Destination $out
        Copy-Item "$dir\BloomRecord.exe", "$dir\record_*.dll" -Destination $out
    }
} finally {
    Pop-Location
    Remove-Item -Recurse -Force -LiteralPath $dir.FullName
}


