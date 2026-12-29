#requires -Version 7.0
param(
    [Parameter(Mandatory)][string]$FFmpegZip,
    [switch]$Attended
)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Run this probe on Windows x64.' }
if ($Attended -and ($env:CI -or $env:GITHUB_ACTIONS -or [Console]::IsInputRedirected)) {
    throw 'Attended runs require a local, interactive console outside CI.'
}

$zip = (Resolve-Path -LiteralPath $FFmpegZip).Path
$sha256 = 'b9bbbb3acece000cbeec994f856649354e52c773807841e78908374b24d658fd'
if ((Get-FileHash -LiteralPath $zip).Hash -ne $sha256) { throw 'Unexpected FFmpeg 9.1 digest' }
$revision = git -C $PSScriptRoot rev-parse HEAD
if ($LASTEXITCODE -or $revision -notmatch '^[0-9a-f]{40}$') { throw 'Expected a Git checkout' }
if (git -C $PSScriptRoot status --porcelain -- .) { throw 'Commit media probe edits before verification' }
if ($LASTEXITCODE) { throw 'Cannot check media sources' }

$work = New-Item -ItemType Directory (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
$previousPath = $env:Path
$receipt = [ordered]@{
    revision = $revision
    osBuild = [Environment]::OSVersion.Version.Build
    sdk = '10.0.26100.0'
    ffmpeg = '9.1'
    synthetic = 'INCOMPLETE'
    physical = 'NOT_RUN'
    measurements = @()
}
function Show-Measurement {
    process {
        Write-Host $_
        # No raw stdout, stderr, environment values or file paths in the receipt.
        if ($_ -cmatch '^(Sealed group [0-5] at [0-9.]+ s|AAC pulse offset [0-9.]+ ms \(10 ms bins\)|Interrupted single MP4 probe exit -?\d+|(screen|camera|mic)/(camera|mic|mix) absolute peak ms=[0-9.]+|(WGC|Source Reader|WASAPI mic|WASAPI mix) count=\d+ source_span_ms=[0-9.]+)$') {
            $receipt.measurements += $_
        }
    }
}

Push-Location $work.FullName
try {
    Expand-Archive -LiteralPath $zip -DestinationPath tools
    $env:Path = "$(Resolve-Path tools/*/bin);$previousPath"
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw 'Install Visual Studio x64 C++ build tools' }
    Copy-Item -Path "$PSScriptRoot\*.cpp", "$PSScriptRoot\*.h" -Destination .
    $build = @(
        "call `"$vs\VC\Auxiliary\Build\vcvarsall.bat`" x64 10.0.26100.0"
        'cl /nologo /std:c++20 /EHsc /W4 markers_test.cpp'
        'markers_test.exe'
        'cl /nologo /std:c++20 /EHsc /W4 /DBLOOM_ATTENDED /Feattended.exe probe.cpp'
        'cl /nologo /std:c++20 /EHsc /W4 /Febloom-media.exe probe.cpp'
    )
    $build | ForEach-Object { "$_ || exit /b 1" } | Set-Content -Encoding ascii build.cmd
    cmd.exe /d /c build.cmd
    if ($LASTEXITCODE) { throw 'Build or marker tests failed' }

    .\bloom-media.exe synthetic | Show-Measurement
    if ($LASTEXITCODE) { throw 'Synthetic writer failed' }
    python "$PSScriptRoot/check.py" --native bloom-media-output --kill-test .\bloom-media.exe | Show-Measurement
    if ($LASTEXITCODE) { throw 'Independent decode or interruption check failed' }
    $receipt.synthetic = 'PASS'

    if ($Attended) {
        $video = "color=black:size=1280x720:rate=30:duration=30,drawbox=x=320:y=180:w=640:h=360:color=white:t=fill:enable='lt(mod(t+3,5),0.2)'"
        $tone = 'aevalsrc=if(lt(mod(t+3\,5)\,0.1)\,0.2*sin(2*PI*1000*t)\,0):s=48000:d=30'
        ffmpeg -v error -nostdin -f lavfi -i $video -f lavfi -i $tone -c:v libx264 -c:a aac stimulus.mp4
        if ($LASTEXITCODE) { throw 'Could not generate stimulus' }
        Write-Host "Cue $work\stimulus.mp4 at 0 s, paused. Play full screen on the start prompt."
        $consent = Read-Host 'Read primary display, sole camera, default microphone and playback mix for this trial? Type YES'
        if ($consent -cne 'YES') { throw 'Consent declined. No devices opened.' }
        $receipt.physical = 'INCOMPLETE'
        $null = New-Item -ItemType Directory trial
        Set-Location trial
        $consent | ..\attended.exe attended | Show-Measurement
        if ($LASTEXITCODE) { throw 'Attended probe failed' }
        python "$PSScriptRoot/check.py" --native bloom-media-output | Show-Measurement
        if ($LASTEXITCODE) { throw 'Attended writer decode failed' }
        $receipt.physical = 'AWAITING_REVIEW'
    }
} finally {
    Pop-Location
    $env:Path = $previousPath
    $receipt | ConvertTo-Json | Set-Content -LiteralPath "$work\receipt.json"
    Write-Host "Review $work\receipt.json locally."
}
