# Selected endpoint capture

Use one Capture<> on a dedicated COM-initialized worker. Pass exact IMMDevice IDs from this take or nullptr for unchecked inputs. Start during arming with a common future QPC barrier in microseconds and the current active offset from Blood. Abort on missed start. Poll frequently (e.g. every 2 ms), draining queued packets promptly. At pause or stop pass the exclusive wall cutoff to poll and join before acknowledging. Resume with fresh clients and the same confirmed IDs. close discards pending data on cancellation. Serialize all calls and fence stale generations in the host.

The synchronous sink receives track, absolute 48 kHz frame index, borrowed PCM16 and channel count. Copy before returning. Return false on backpressure. Check continuity and coverage against the requested interval before sealing. No default fallback or invented padding for idle loopback or late startup. Stop and salvage on missing coverage or any fault. Map discontinuity to DeviceLost and overflow to Overload. Report no device IDs or samples.

Shared mode accepts mono/stereo float32 or PCM16 at 8–192 kHz. A 250 ms engine buffer is requested. One previous packet per endpoint supplies interpolation taps. Preserve 100 ns precision through interpolation and exclusive cutoff checks. Successive device frame and QPC anchors determine the measured rate. Reject position gaps, timing errors or rate departures over 2% plus timestamp rounding. A first discontinuity flag alone establishes a new baseline. The last packet extrapolates the last measured rate or nominal rate for a single packet. Linear interpolation lacks anti-alias filtering. Evaluate quality and driver timing at T018.

In an x64 VS tools prompt with SDK 10.0.26100.0 run in windows/audio

~~~cmd
cl /nologo /std:c++20 /EHsc /W4 test.cpp ole32.lib uuid.lib ksuser.lib
test.exe
~~~

CI links native code and uses generated packets only. Expect 288000 frames per enabled F1 track, zero for unchecked tracks and 480048 frames for the 10.001 s trace. T018 must repeat with consent on Windows 11, including loopback, idle playback, revocation and independent flash/tone measurement.
