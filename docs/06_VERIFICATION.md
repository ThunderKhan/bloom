# Verification contract

Targets below are proposals. No pass or timing is implied. Log hardware model, core count, RAM, display scaling, GPU/driver, storage, OS build, encoder path, commit, toolchain and input revision. Nominal baseline is a Windows 11 x64 four-core machine with 16 GB RAM, SSD, D3D11 and working H.264 hardware encoding. T018 must name an actual reproducible reference machine. Test unsupported transforms separately.

## Test pyramid

- Pure tests compare F1 and F2 against hand-calculated times, boundaries, event ordering, edit revisions, clipping and excluded samples. Include long integer offsets, equivalent cue orders, invalid commands and double stop. Never use the function under test as an oracle.
- Adapter tests use synthetic sources with delayed, repeated and dropped packets, device closure and explicit fake clock advances. Repeat on real camera, mic, endpoint and display. Keep private samples off shared infrastructure.
- Persistence tests inject failures before and after each rename, journal append and edit replacement. Kill a disposable capture mid-write. Validate all surviving tracks with a separate decoder. Compare source hashes before and after editing.
- Integrated tests exercise [A–D](WORKFLOWS.md) offline. For F2 compare five timestamps around each cue and trim boundary. Match masks and landmarks within two output pixels on synthetic renders. Allow compression variation in colors. Independently decode final MP4, inspect stream count, duration within one video frame and absence of a hidden camera patch in screen-only output.
- Interaction tests traverse by keyboard alone, Narrator, high contrast and 100/150/200% scaling. Verify focus return, live state announcements, reduced motion, minimum 4.5:1 normal text and 3:1 controls against adjacent backgrounds. Use sanitized screenshots and frame evidence only.

## Release budgets

| Gate | Protocol | Pass criterion |
| --- | --- | --- |
| Continuity | 60 active minutes with moving numbered screen 1080p30, 720p camera, both audio sources and three pauses. Replay markers every five minutes. | No imposed limit, no unreported audio gaps, ≤1% late or dropped video ticks per moving track, absolute flash/tone offset ≤80 ms at every marker including resume. |
| Resources | Sample private bytes every 10 s after five warm-up minutes. Compare last five-minute median to first stable five-minute median. | Peak private bytes ≤1.5 GiB during capture, median growth ≤128 MiB. Report GPU memory and CPU alongside, without implying limits. |
| Interaction | Timestamp 50 scene commands to visible acknowledgement during capture. Sort delays, use rank 48. | p95 ≤150 ms, no lost Stop command. Finalization progress visible within one second. |
| Durability | Terminate at 13 s with verified groups ending at 5 and 10. Also simulate failure while the next group seals. | Recover exactly 10 s in the first case. In all cases retain every contiguous valid committed group and no invalid tail. Never claim a fixed maximum outage during disk stalls. |
| Offline | Fresh user, network disabled, then repeat with process-attributed connection monitoring on an isolated test network. | Install through export succeeds offline. Zero Bloom outbound attempts or listening sockets. No hidden files containing unapproved data. |
| User comprehension | Run the three roles in research with synthetic screens. | All distinguish hidden from paused and export the clip without sharing project files. Any confusion requires correction and repeat. |

## Evidence

For each check record expected, observed, command or manual sequence, scope, sanitized artifact reference, verdict and limitation. Include environment and failing seed. PASS requires the real gate. Skipped hardware or missing evidence is INCONCLUSIVE. A failure needs a minimal reproduction, a regression check and a rerun on the corrected head. Separate repeatable synthetic CI from attended device certification.
