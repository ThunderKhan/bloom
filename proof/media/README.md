# T001 media experiments

These are disposable feasibility probes. Only synthetic pixels reach the writers. The final device gate remains open until a physical trial demonstrates **content** alignment through the Windows stack. Counts, nominal timestamps or FFmpeg success alone cannot clear it. Do not package these tools.

## Synthetic control on Linux or Windows

Use Python 3.12 and FFmpeg/ffprobe 7.1 with libx264 and native AAC available on PATH. Use a trusted installation. No downloads, device reads or network needed.

~~~sh
python3 proof/media/check.py
~~~

On Windows use python in place of python3. The control generates two small CPU-encoded tracks in a temporary directory. It checks encoder discovery including a missing encoder, decodes each of 12 five-second files independently and checks the first keyframe, each presentation timestamp within 1 ms, the 10-bit frame number and a source marker in decoded pixels. Expected ticks run from 0 to 899 per source. It concatenates the screen clips and muxes AAC with pulses expected at 2, 7, 12, 17, 22 and 27 seconds. The 10 ms detector checks absolute offset against the decoded flashes with an 80 ms ceiling. Last, it kills a single-file and a segmented FFmpeg writer after supplying 375 frames each and requires the first two completed groups to decode. An ordinary interrupted MP4 can lack its final index. Its probe status is reported as a comparison only.

## Windows synthetic writers

Use an x64 Visual Studio 2022 Developer PowerShell with Windows SDK 10.0.26100.0, C++/WinRT headers and Media Foundation. From the repository root, run each experiment in a fresh local temp directory. Compilation failures and missing Windows media components are explicit blockers.

~~~powershell
$src = (Resolve-Path proof/media).Path
$work = New-Item -ItemType Directory (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
Push-Location $work
cl /nologo /std:c++20 /EHsc /W4 /Febloom-media.exe "$src/probe.cpp"
if ($LASTEXITCODE) { throw 'Build failed' }
.\bloom-media.exe synthetic
if ($LASTEXITCODE) { throw 'Synthetic writers failed' }
python "$src/check.py" --native bloom-media-output
if ($LASTEXITCODE) { throw 'Independent decode failed' }
Pop-Location
~~~

A bogus codec must fail negotiation before input devices open. Two real writer instances must encode and finalize a test pair. Then separate 1080p and 720p NV12 streams run on a common 30 Hz schedule with independent H.264 writers. Inspect wall times at each boundary for growing backlog. Native hardware transforms are requested, never assumed. Independent decode uses the same checks as Linux with actual Media Foundation clips. AAC mux and interrupted comparisons in check.py always use FFmpeg. Repeat the native run in another clean directory, manually terminating the synthetic process after two sealed groups. Inspect groups 0 and 1 with ffprobe and independently decode each with ffmpeg -v error -xerror -i FILE -f null -. Preserve all failures in the report.

## Attended device probe only

Use a dedicated offline Windows 11 x64 test computer with one SDR primary display, one test camera, a default test microphone and a default playback device. Prepare a moving synthetic video and continuous test sound. No personal material, remote desktops or CI capture. Confirm consent for everyone present. Run in a **new** directory using the same setup as above.

~~~powershell
cl /nologo /std:c++20 /EHsc /W4 /DBLOOM_ATTENDED /Feattended.exe "$src/probe.cpp"
if ($LASTEXITCODE) { throw 'Build failed' }
.\attended.exe attended
~~~

Read the prompt and type YES only after checking all four input sources. This separate build drains WGC, a Media Foundation Source Reader and both WASAPI endpoints during synthetic encoding. It reports counts and timestamp spans. It discards input content immediately. Use Ctrl+C to abort if a driver stalls or a source changes. Close the process before reviewing and removing the temporary output directory. Never publish raw device data or local paths.

## Decision and next evidence

Record the sanitized OS build, CPU, RAM, GPU and driver, SSD, display format, SDK and compiler, encoder path, invocation, revision and observations. The native prototype does **not** yet correlate a physical flash and tone or feed measured live inputs to the encoders. Before signoff, instrument a synchronized synthetic rig, calibrate camera time against the performance counter, and measure the decoded offset across all six groups including boundary delays. Confirm Media Foundation AAC compatibility and repeat forced interruption with native sinks. Report FAIL for any duplicate, missing tick, lost committed group or offset over 80 ms. Missing data means INCONCLUSIVE. Do not promote T002.

[OBS guidance](https://obsproject.com/tools/analyzer) motivates comparing MKV recovery with unfinalized MP4. Rolling files limit damage to the current group but incur repeated encoder startup. MKV may simplify interruption recovery but requires a separate tested writer, remux path and distribution review. Run that alternative if the native gate shows gaps, backlog or failed recovery.

Platform references include the [Sink Writer sample](https://learn.microsoft.com/en-us/windows/win32/medfound/tutorial--using-the-sink-writer-to-encode-video), [WGC interop](https://learn.microsoft.com/en-us/windows/win32/api/windows.graphics.capture.interop/nf-windows-graphics-capture-interop-igraphicscaptureiteminterop-createformonitor), [camera source](https://learn.microsoft.com/en-us/windows/win32/medfound/audio-video-capture-in-media-foundation) and [WASAPI packet times](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiocaptureclient-getbuffer).
