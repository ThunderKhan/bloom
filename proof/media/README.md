# T001 media experiments

These are disposable feasibility probes. Only synthetic pixels reach the writers. The final device gate remains open until a physical trial demonstrates **content** alignment through the Windows stack. Counts, nominal timestamps or FFmpeg success alone cannot clear it. Do not package these tools.

## Synthetic control on Linux or Windows

Use Python 3.12 and FFmpeg/ffprobe 7.1 with libx264 and native AAC available on PATH. Use a trusted installation. No downloads, device reads or network needed.

~~~sh
python3 proof/media/check.py
~~~

On Windows use python in place of python3. The control generates two small CPU-encoded tracks in a temporary directory. It checks encoder discovery including a missing encoder, decodes each of 12 five-second files independently and checks the first keyframe, each presentation timestamp within 1 ms, the 10-bit frame number and a source marker in decoded pixels. Expected ticks run from 0 to 899 per source. It concatenates the screen clips and muxes AAC with pulses expected at 2, 7, 12, 17, 22 and 27 seconds. The 10 ms detector checks absolute offset against the decoded flashes with an 80 ms ceiling. Last, it kills a single-file and a segmented FFmpeg writer after supplying 375 frames each and requires the first two completed groups to decode. An ordinary interrupted MP4 can lack its final index. Its probe status is reported as a comparison only.

## Windows synthetic writers

Use Windows x64 with PowerShell 7, Git, Python 3.12, Visual Studio C++ x64 build tools, Windows SDK 10.0.26100.0, C++/WinRT headers and Media Foundation. Before going offline, save the [FFmpeg 9.1 essentials ZIP](https://github.com/GyanD/codexffmpeg/releases/download/9.1/ffmpeg-9.1-essentials_build.zip) outside the checkout. The runner verifies the archive digest before extracting it. Run from a clean media checkout at the repository root.

~~~powershell
./proof/media/run.ps1 -FFmpegZip C:\Tools\ffmpeg-9.1-essentials_build.zip
~~~

This command builds both probes, runs the marker tests and launches **only synthetic inputs** by default. Each run uses a fresh temporary directory and prints the location of receipt.json. The receipt lists the Git revision, Windows build, SDK, FFmpeg, gate states and allowlisted numerical observations. It omits device IDs, usernames, paths and raw logs. Results appear in execution order with synthetic measurements first. Review the receipt before sharing it. No media or receipts are uploaded. Remove the generated temporary directory after review.

A bogus codec must fail negotiation before input devices open. Two real writer instances must encode and finalize a test pair. Then separate 1080p and 720p NV12 streams run on a common 30 Hz schedule with independent H.264 writers. Inspect wall times at each boundary for growing backlog. Native hardware transforms are requested, never assumed. Independent decode uses the same checks as Linux with actual Media Foundation clips. Media Foundation encodes the stereo tone into tone.mp4 at 48 kHz. FFmpeg only remuxes that track with the screen groups before independent decoding. The timing check includes any priming the decoder exposes. The --kill-test option runs the supplied local executable in synthetic mode in the temporary directory, kills it immediately after group 1 is reported sealed, then decodes both completed pairs. Only supply the trusted binary just built. Preserve failures in the report.

On GitHub the isolated windows-2025 job compiles both variants but only launches the synthetic binary. It uses a digest-pinned [FFmpeg 9.1 test distribution](https://github.com/GyanD/codexffmpeg/releases/tag/9.1) on a disposable runner. No FFmpeg executable, media or development dependencies ship with Bloom.

## Attended device probe only

Use a dedicated offline Windows 11 x64 test computer with one SDR primary display, one test camera, a default test microphone and a default playback device. Prepare a moving synthetic video and continuous test sound. No personal material, remote desktops or CI capture. Confirm consent for everyone present. After confirming the physical setup, run in an interactive local PowerShell session. The runner rejects attended mode in CI or with redirected console input.

~~~powershell
./proof/media/run.ps1 -FFmpegZip C:\Tools\ffmpeg-9.1-essentials_build.zip -Attended
~~~

The runner first repeats the synthetic control, then generates stimulus.mp4 and prints its local path. It contains a central white square for 200 ms and a 100 ms audible tone every five seconds, beginning at second 2. Use comfortable volume, a quiet room and a display safe for participants. Keep the pointer and player controls away from the center. Aim the test camera at the center of this display, with the test microphone close to the speaker. Use ordinary local playback with audio effects off. Cue the stimulus paused at zero. Declining consent leaves the physical status at NOT_RUN.

Type YES only after checking all four input sources. On the start prompt play the movie full screen within four seconds. The 36 s device probe runs alongside the synthetic writers. It samples center green levels and first-channel audio threshold crossings, keeping only event times. Camera RGB32 must be tightly packed and both endpoint mixes float32. Unsupported formats, absent [QPC camera time](https://learn.microsoft.com/en-us/windows/win32/medfound/mfsampleextension-devicetimestamp), wrong pulse count or timing faults prevent approval. Initial dark and quiet samples arm the detectors. The script compares six actual onsets, preserving initial latency. Review all six pairwise peak offsets. Do not compensate away an offset. Noise, player A/V delay, monitor latency or automatic camera exposure can affect these measurements. Repeat any doubtful trial with a calibrated source. Ctrl+C aborts a stalled probe. Close before removing the temporary output directory. Never publish raw device data or local paths.

## Decision and next evidence

Record the sanitized OS build, CPU, RAM, GPU and driver, SSD, display format, SDK and compiler, encoder path, invocation, revision and observations. The timing probe correlates live onsets in memory. The writers receive synthetic markers only. Before signoff verify live QPC correlation on physical hardware and compare it with the independently decoded synthetic results across all six groups. These separate checks cannot certify an integrated capture-to-export pipeline. Repeat the native synthetic control on the same desktop and retain the offset and interruption results. Report FAIL for any duplicate, missing tick, lost committed group or offset over 80 ms. Missing data means INCONCLUSIVE. This attended gate must pass before T018 signoff.

[OBS guidance](https://obsproject.com/tools/analyzer) motivates comparing MKV recovery with unfinalized MP4. Rolling files limit damage to the current group but incur repeated encoder startup. MKV may simplify interruption recovery but requires a separate tested writer, remux path and distribution review. Run that alternative if the native gate shows gaps, backlog or failed recovery.

Platform references include the [Sink Writer sample](https://learn.microsoft.com/en-us/windows/win32/medfound/tutorial--using-the-sink-writer-to-encode-video), [WGC interop](https://learn.microsoft.com/en-us/windows/win32/api/windows.graphics.capture.interop/nf-windows-graphics-capture-interop-igraphicscaptureiteminterop-createformonitor), [camera source](https://learn.microsoft.com/en-us/windows/win32/medfound/audio-video-capture-in-media-foundation) and [WASAPI packet times](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiocaptureclient-getbuffer).
