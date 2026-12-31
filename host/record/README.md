# Recorder trial

Development build for [T018](../../docs/tickets/T018_RECORD.md). This writes separate local sources and a timed event log. The studio and Open Project flow are pending T020.

## Run the Windows trial without compiling

Open [PR 26](https://github.com/ThunderKhan/bloom/pull/26), select the recorder check for the commit you want to try and open its Actions run. Download the **Bloom-Windows-x64-trial** artifact while available (seven days). Extract the whole archive into a fresh folder and run `BloomRecord.exe` beside the three `record_*.dll` files. Keep the license with them. This path needs no build tools. A trial build still requires attended verification.

## Build and verify

Use Windows x64 with PowerShell 7.4+, Visual Studio x64 desktop C++ tools, SDK 10.0.26100.0, LLVM 20.1.8 and Python 3. Build while connected for the Blood 0.0.26 download. From the repository root on ticket/T018 use a fresh output directory.

Check the local tools first. This command does not download Blood, create a build folder, compile code or open recording devices. It checks the standard LLVM install first and falls back to PATH if absent. It checks the SDK environment selected by Visual Studio. Only a full build verifies linking and media output.

~~~powershell
pwsh -NoProfile -File host/record/windows.ps1 -CheckOnly
~~~

After the check passes, build from the same shell. Relative output paths start at your current directory. Existing paths are refused before the download.

~~~powershell
$out = Join-Path $env:TEMP ([guid]::NewGuid())
pwsh -NoProfile -File host/record/windows.ps1 -OutputDirectory $out
if ($LASTEXITCODE) { throw 'Recorder checks failed' }
~~~

The script builds the recorder and runs a generated test without opening devices. Expect two committed groups (2 s then 4 s), independent screen and camera files, 288000 stereo pairs per audio source, four scenes and two focus-related events. Keep the executable and three DLLs together.

## Attended acceptance

1. Disconnect the test machine. Follow the [device probe](../../proof/media/README.md#attended-device-probe-only) on a named Windows 11 x64 baseline with everyone's consent. Use test material only. Record clock calibration and six valid peak offsets, each at most 80 ms in magnitude. Stop on missing pulses, loss or failed recovery.
2. In the same PowerShell session run `& "$out\BloomRecord.exe"`. Choose an empty local destination, select the test display and confirm its number separately. Enable the test camera, microphone and playback capture. Hidden sources still record. Keep private windows and notifications off the display.
3. Choose Record and read the available controls. Within 30 seconds after dismissing the prompt, test Stop with Ctrl+Alt+S or double-click the tray icon. Use the tray if shortcuts conflict. This starts the countdown. Escape cancels the check. The floating strip stays hidden pending pixel exclusion evidence.
4. Record six active minutes. Use bubble, presenter, screen and split for 90 seconds each. Pause once for ten additional seconds halfway through and resume. Log the actual transitions. Stop using the tested route. Decode each group independently and compare both video tracks, both audio tracks, event times and committed duration with the schedule. Confirm absence of paused material and recorder controls.
5. In separate takes after a seal, test device removal, session lock and sustained overload. Verify release of every device and recovery through the last verified seal. Check high refresh rates specifically. The scheduler test expects correct selections with 20 and 42 ms extra lag at 90, 120 and 144 Hz. At 144 Hz with sustained 90 ms lag it expects overload at the five-second check. Compare the physical outcome and record any misclassified device loss.
6. Keep media local. Attach only sanitized hardware and timing results, revision, counters, decoded durations, fault outcomes and discrepancies to the ticket. Require independent review before closure.
