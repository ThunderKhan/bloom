# Product and platform evidence

Desk research, 29 December 2026. These links describe vendor claims and documented APIs. No usability sessions, product benchmarks, compatibility trials or market-size estimates have been conducted. Recheck moving docs against the release pinned during feasibility. Prices and plan limits are context only. No competitor code or assets are required.

## What the user is trying to do

A presenter alternates between explaining a decision and showing where to click. The expensive failure is noticing late that a face covered the decisive control, or that a transition happened ten seconds too early. A second take costs time and may be impossible for a live demonstration. The hypothesis is that replaying one section and adjusting a few cues will be faster to learn than a general editor. A second, conflicting need is certainty about what was actually captured. An editable hidden track creates privacy risk even if the exported frame looks safe.

| Evidence | Useful precedent | Bloom response |
| --- | --- | --- |
| [Loom Starter](https://www.loom.com/pricing) lists a five-minute screen recording limit | A clear reason to trial a longer local walkthrough | Test beyond five minutes on a disconnected machine. Accept disk and hardware constraints. Users share a file themselves. |
| [Recordly](https://recordly.dev/) and [feature reference](https://github.com/webadderallorg/Recordly#all-features) document automatic and manual zoom, movable circular camera, editable projects and cursor effects | Much of the proposed feature list already exists. Source and packaged distribution terms differ. | Show how to fix a presenter cut in one action. Independently design the editor and preserve an explicit off switch for interaction data. No reuse of AGPL implementation under the root MIT license. |
| [Cap Studio](https://cap.so/open-source-screen-recorder) describes local separate camera and screen tracks alongside a sharing workflow | Independent tracks are established practice | Test recovery and portability without an account, hosted viewer or network library. |
| [Screen Studio](https://screen.studio/create/screen-recorder-with-automatic-zoom) describes click-driven zoom, manual adjustment and webcam avoidance | Automatic motion can help readability, yet users need control | Keep zoom opt-in and editable. Avoid autonomous bubble movement in v1. |
| [OBS recording guidance](https://obsproject.com/tools/analyzer) warns about interrupted ordinary MP4 and recommends remuxing recoverable formats | Recording and delivery need different failure semantics | Evaluate the tradeoffs of short independently finalized files against MKV in feasibility. Expose recoverable duration before opening a partial take. |

### Validation plan

Give a teacher, a support engineer and a product presenter synthetic tasks without coaching. Ask each to predict what survives a camera-only scene, find a safe way to stop capturing, correct a covered button, then share only the rendered clip. Record task success, intervention count, time to first usable export and mistaken privacy assumptions, with consent and no real customer data. A single mistaken capture assumption warrants revising the labels and retesting. Three sessions identify problems, not population estimates. Compare time and correction attempts with each participant's familiar tool before claiming an advantage.

## Platform evidence and implications

| Source | Constraint and engineering consequence |
| --- | --- |
| [Anomaly Blood](https://github.com/anomalyco/blood) and [Windows bootstrap matrix](https://github.com/anomalyco/blood/blob/dev/docs/windows-bootstrap.md) | Native x64 compiler work is documented. Desktop and ABI evidence covers an older compiler revision. Pin an actual build, test the boundary twice on clean hosts and retain a stop decision. No performance advantage assumed. |
| [Windows Graphics Capture](https://learn.microsoft.com/en-us/windows/uwp/audio-video-camera/screen-capture) | User-selected item, D3D frame pool and changing content size require lifecycle handling. HDR can clip SDR values. Restrict v1 to one SDR display and stop on format changes. |
| [Window affinity](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowdisplayaffinity) | Capture exclusion has platform limits and offers no confidentiality guarantee. Hide controls on failure and inspect a real output for double overlays. |
| [Media Foundation Source Reader](https://learn.microsoft.com/en-us/windows/desktop/medfound/source-reader), [Sink Writer](https://learn.microsoft.com/en-us/windows/win32/medfound/using-the-sink-writer) | Devices can supply raw frames. Encoding depends on compatible installed transforms. Test actual sample formats, concurrent encoders, segment rollover and decode before promising support. |
| [Audio capture](https://learn.microsoft.com/en-us/windows/win32/coreaudio/capturing-a-stream), [loopback](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording), [audio clock](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclock-getposition) | Shared-mode loopback can include unrelated apps. Require separate consent. Correlate endpoint sample positions with performance-counter time and detect discontinuities. |
| [File replacement](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilew) | Replacement can fail. Keep a previous valid revision and reconcile media on restart. Do not assume an atomic multi-file transaction. |
| [FFmpeg licensing](https://ffmpeg.org/legal.html) | Build flags and components affect redistribution obligations. Prefer installed OS media facilities. Require a separate review of any proposed fallback binary, sources, notices and codec rights. |
| [WCAG 2.2 reference](https://www.w3.org/WAI/WCAG22/quickref/) | Adapt contrast, focus, keyboard and motion criteria for native desktop review. Verify with Windows Narrator and high contrast. No compliance certification implied. |

## Repository practice

Trace main at [d1f3033](https://github.com/ThunderKhan/trace/tree/d1f303376587315f7f5e95c31d3fb66ea7a13cae) supplies the numbered specifications, scope-first engineering rules, state ledger, local vertical tickets, independent review and portable skill snapshot. Clout's foundation branch also separates client and engine work through fixtures with a single integration owner. Dua Studio's main branch emphasizes interaction matrices, visual regression, motion verification, documented limitations and release evidence. Apply those checks to synchronized video frames and keyboard use. Its framework-specific agent bootstrap and web deployment configuration do not apply here. Keep private project contents out of this public repository.
