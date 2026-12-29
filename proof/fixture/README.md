# Synthetic source for F1 and F2

This standalone Blood tool emits **unfiltered input**, including a conspicuous three-second pause. It never reads a device or file. A downstream test can detect leakage without using personal media. This test-only stream is unrelated to the project storage format. No runtime, clock, decoder or editing feature is implemented here.

With [Blood 0.0.26](https://github.com/anomalyco/blood/releases/tag/v0.0.26), Clang 16+ and Python 3.12 on PATH, run from this folder on Linux:

~~~sh
out=$(mktemp -d)
blood check && blood lint && blood build --offline -o "$out/fixture" && python3 verify.py "$out/fixture"
~~~

On Windows use PowerShell 7.4+, x64 desktop build tools and the same compiler as [T000](../abi/README.md):

~~~powershell
$PSNativeCommandUseErrorActionPreference = $true
$dest = Join-Path $env:TEMP ([guid]::NewGuid().ToString() + '.exe')
blood check
blood lint
blood build --offline -o $dest
python verify.py $dest
~~~

Use a trusted build. The verifier runs the executable twice, comparing stdout as binary bytes. It checks every pixel and sample plus six corrupted inputs. Remove the generated executable after use. Never commit generated streams.

## Layout and independent expectations

The first byte represents wall time 10 s. Each of 270 consecutive records covers one 30 Hz interval and occupies 5,936 bytes. The raw stream has no headers or padding.

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 2304 | 64 × 36 grayscale checkerboard. Nine four-pixel cells across the first four rows encode wall tick 0–269, least significant bit first. |
| 2304 | 432 | 16 × 9 RGB24 camera patch, blue when live, red in the pause, white at flash |
| 2736 | 3200 | 1,600 mono signed little-endian PCM16 samples at 48 kHz |

Use the [F1 schedule](../../docs/contract.md#time). The tick ranges below are half-open. A future clock should yield these results.

| Wall ticks | Expected result |
| --- | --- |
| [0,60) | First group of 60 frames and 96,000 samples |
| [60,150) | Drop all 90 gray/red frames and all 144,000 samples with value 1234 |
| [150,270) | Second group of 120 frames and 192,000 samples |
| 180 | White flash and start of 100 ms, 1 kHz tone at active tick 90 and sample 144,000 |

For [F2](../../docs/contract.md#frame-plan), trim [1 s,5 s) of active time. Retained wall ticks are [30,60) and [150,240), 120 frames total. The flash lands at output tick 60 and sample 96,000. The scene fade and zoom are downstream expectations. This generator deliberately leaves both tracks uncomposited.
