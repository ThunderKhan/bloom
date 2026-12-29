# T001 media experiments

These are disposable feasibility probes. Only synthetic pixels reach the writers. The final device gate remains open until a physical trial demonstrates **content** alignment through the Windows stack. Counts, nominal timestamps or FFmpeg success alone cannot clear it. Do not package these tools.

## Synthetic control on Linux or Windows

Use Python 3.12 and FFmpeg/ffprobe 7.1 with libx264 and native AAC available on PATH. Use a trusted installation. No downloads, device reads or network needed.

~~~sh
python3 proof/media/check.py
~~~

On Windows use python in place of python3. The control generates two small CPU-encoded tracks in a temporary directory. It checks encoder discovery including a missing encoder, decodes each of 12 five-second files independently and checks the first keyframe, each presentation timestamp within 1 ms, the 10-bit frame number and a source marker in decoded pixels. Expected ticks run from 0 to 899 per source. It concatenates the screen clips and muxes AAC with pulses expected at 2, 7, 12, 17, 22 and 27 seconds. The 10 ms detector checks absolute offset against the decoded flashes with an 80 ms ceiling. Last, it kills a single-file and a segmented FFmpeg writer after supplying 375 frames each and requires the first two completed groups to decode. An ordinary interrupted MP4 can lack its final index. Its probe status is reported as a comparison only.

## Windows synthetic writers

Use an x64 Visual Studio Developer PowerShell with Windows SDK 10.0.26100.0, C++/WinRT headers and Media Foundation. From the repository root, run each experiment in a fresh local temp directory. Compilation failures and missing Windows media components are explicit blockers.

~~~powershell
$src = (Resolve-Path proof/media).Path
$work = New-Item -ItemType Directory (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
Push-Location $work
cl /nologo /std:c++20 /EHsc /W4 /Febloom-media.exe "$src/probe.cpp"
if ($LASTEXITCODE) { throw 'Build failed' }
.\bloom-media.exe synthetic
if ($LASTEXITCODE) { throw 'Synthetic writers failed' }
python "$src/check.py" --native bloom-media-output --kill-test .\bloom-media.exe
if ($LASTEXITCODE) { throw 'Independent decode failed' }
Pop-Location
~~~

A bogus codec must fail negotiation before input devices open. Two real writer instances must encode and finalize a test pair. Then separate 1080p and 720p NV12 streams run on a common 30 Hz schedule with independent H.264 writers. Inspect wall times at each boundary for growing backlog. Native hardware transforms are requested, never assumed. Independent decode uses the same checks as Linux with actual Media Foundation clips. Media Foundation encodes the stereo tone into tone.mp4 at 48 kHz. FFmpeg only remuxes that track with the screen groups before independent decoding. The timing check includes any priming the decoder exposes. The --kill-test option runs the supplied local executable in synthetic mode in the temporary directory, kills it immediately after group 1 is reported sealed, then decodes both completed pairs. Only supply the trusted binary just built. Preserve failures in the report.

On GitHub the isolated windows-2025 job compiles both variants but only launches the synthetic binary. It uses a digest-pinned [FFmpeg 9.1 test distribution](https://github.com/GyanD/codexffmpeg/releases/tag/9.1) on a disposable runner. No FFmpeg executable, media or development dependencies ship with Bloom.

## Attended device probe only

Use a dedicated offline Windows 11 x64 test computer with one SDR primary display, one test camera, a default test microphone and a default playback device. Prepare a moving synthetic video and continuous test sound. No personal material, remote desktops or CI capture. Confirm consent for everyone present. Run in a **new** directory using the same setup as above.

~~~powershell
cl /nologo /std:c++20 /EHsc /W4 /DBLOOM_ATTENDED /Feattended.exe "$src/probe.cpp"
if ($LASTEXITCODE) { throw 'Build failed' }
.\attended.exe attended
~~~

Prepare this 30 s synthetic stimulus before starting. It contains a central white square for 200 ms and a 100 ms audible tone every five seconds, beginning at second 2. Use comfortable volume, a quiet room and a display safe for participants. Keep the pointer and player controls away from the center. Aim the test camera at the center of this display, with the test microphone close to the speaker. Use ordinary local playback with audio effects off.

~~~powershell
ffmpeg -f lavfi -i "color=black:size=1280x720:rate=30:duration=30,drawbox=x=320:y=180:w=640:h=360:color=white:t=fill:enable='lt(mod(t+3,5),0.2)'" -f lavfi -i "aevalsrc=if(lt(mod(t+3\,5)\,0.1)\,0.2*sin(2*PI*1000*t)\,0):s=48000:d=30" -c:v libx264 -c:a aac stimulus.mp4
~~~

Type YES only after checking all four input sources. On the start prompt play the movie full screen within four seconds. The 36 s device probe runs alongside the synthetic writers. It samples center green levels and first-channel audio threshold crossings, keeping only event times. Camera RGB32 must be tightly packed and both endpoint mixes float32. Unsupported formats, absent [QPC camera time](https://learn.microsoft.com/en-us/windows/win32/medfound/mfsampleextension-devicetimestamp), wrong pulse count or timing faults prevent approval. Initial dark and quiet samples arm the detectors. The script compares six actual onsets, preserving initial latency. Review the four worst absolute offsets, screen/mix, camera/mic, screen/camera and screen/mic. Do not compensate away an offset. Noise, player A/V delay, monitor latency or automatic camera exposure can affect these measurements. Repeat any doubtful trial with a calibrated source. Ctrl+C aborts a stalled probe. Close before removing the temporary output directory. Never publish raw device data or local paths.

## Decision and next evidence

Record the sanitized OS build, CPU, RAM, GPU and driver, SSD, display format, SDK and compiler, encoder path, invocation, revision and observations. The timing probe correlates live onsets in memory. The writers receive synthetic markers only. Before signoff verify live QPC correlation on physical hardware and compare it with the independently decoded synthetic results across all six groups. These separate checks cannot certify an integrated capture-to-export pipeline. Repeat the native synthetic control on the same desktop and retain the offset and interruption results. Report FAIL for any duplicate, missing tick, lost committed group or offset over 80 ms. Missing data means INCONCLUSIVE. Do not promote T002.

[OBS guidance](https://obsproject.com/tools/analyzer) motivates comparing MKV recovery with unfinalized MP4. Rolling files limit damage to the current group but incur repeated encoder startup. MKV may simplify interruption recovery but requires a separate tested writer, remux path and distribution review. Run that alternative if the native gate shows gaps, backlog or failed recovery.

Platform references include the [Sink Writer sample](https://learn.microsoft.com/en-us/windows/win32/medfound/tutorial--using-the-sink-writer-to-encode-video), [WGC interop](https://learn.microsoft.com/en-us/windows/win32/api/windows.graphics.capture.interop/nf-windows-graphics-capture-interop-igraphicscaptureiteminterop-createformonitor), [camera source](https://learn.microsoft.com/en-us/windows/win32/medfound/audio-video-capture-in-media-foundation) and [WASAPI packet times](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiocaptureclient-getbuffer).
