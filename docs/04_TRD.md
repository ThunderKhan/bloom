# Technical requirements and system architecture

Read [decisions](10_ARCHITECTURE_DECISION.md), [interface contract](contract.md), [storage](STORAGE.md) and [verification](06_VERIFICATION.md) together. Modules are ownership boundaries within one process. They do not imply frameworks, daemons or independent packages.

~~~mermaid
flowchart TD
  UI["Native controls"] --> Session["Blood session"]
  Session --> Devices["Windows adapters"]
  Devices --> Writer["Clock and track writers"]
  Writer --> Project["Project folder"]
  Project --> Plan["Blood frame plan"]
  UI --> Plan
  Plan --> Preview["Preview"]
  Plan --> Export["Local MP4"]
~~~

## Frontend

The host message loop owns windows, focus and the capture picker. Controls submit typed intentions and show the last acknowledged snapshot. Ignore stale responses by session and generation. Never change an active badge on a pending request. Bind canvas handles and numeric fields to the same edit. Scrubs cancel earlier preview requests. Render only the newest completed frame. A paused overlay shows elapsed media time and device status even if preview is unavailable. No blocking encode, disk scan, device enumeration or export on the UI thread. Detailed interaction states live in [UI](05_UI_UX.md).

## Local backend

One Blood session serializes actions. Native adapters own COM apartments, device lifetimes, input consent, frame pools, encoder handles and Windows messages. Blood polls a bounded event interface. Native buffers stay on their owning side. Boundary values are fixed-width scalars, opaque IDs and pointer-length views borrowed for one call. Copy metadata before returning. No exceptions, allocator ownership or managed object references cross the ABI. Every open has one idempotent close. Cancel callbacks and drain borrowed frames before closing the device. No event after close can affect a new generation.

1. Preflight the exact selected devices, format, free space and destination. Ask for the display through the OS picker. Capture one SDR source up to 1920×1080 at 30 output frames/s, camera up to 1280×720 at 30. Support landscape inputs within those bounds, letterbox smaller aspect ratios. Reject higher modes with recovery advice. Check transforms using generated samples.
2. Each native producer timestamps samples against the same monotonic counter. Convert endpoint positions to that domain. Calibrate camera timestamps against the session origin and measure drift. Never align separate streams by callback count. See [clock rules](contract.md#time).
3. Start with three retained video frames per source and 250 ms buffered audio per endpoint. Keep native GPU surfaces where possible. Release stale video first, count losses and hold the preceding frame for missing output ticks. Never conceal audio loss. Stop and salvage on audio overflow, uncalibrated clocks, writer backlog beyond one segment or sustained video loss above 5% for five active seconds. Count late processing separately from unchanged screen content.
4. One writer coordinates boundaries across per-track encoders. Keep a five-second segment cadence, force independent decode at each start, and publish only complete groups. Pause closes a shortened group. Stop drains the accepted interval, finalizes, releases and opens review. A fatal failure stops every producer. Offer only verified common duration. No automatic device substitution.
5. During review, read sealed media only. The planner maps project time and revision to source rectangles, masks, opacity and audio gains. Preview may downscale the result. Export pins a saved revision, iterates the same plans, composites via D3D and encodes locally. No editing during export. Cancellation returns to the same edit.

## Delivery contract

One 1920×1080, 30 fps, square-pixel SDR Rec.709 MP4 with H.264 video and optional 48 kHz stereo AAC. Normalize negotiated input colors before composition. Target 8 Mb/s video and 160 kb/s audio. Downmix stereo inputs at unity, duplicate mono to both channels, apply per-source gain then clamp the sum to full scale and flag clipping. Omit audio if no tracks remain enabled. Test channel order, limited-range conversion, decoder priming and terminal padding. Only final rendered pixels and mix leave the project. Never include source paths, raw click data, hidden streams or device names.

Use a fresh sibling temporary file at the chosen destination outside the project. Check free space with a margin, handle actual write failures, finalize, reopen, validate streams and decode first and last frames. Publish under an unused name without replacing existing files. Cancel discards only Bloom's own temporary export. A failed cleanup lists the local temporary artifact for the user. No recursive deletion.

## Risk review

| Failure | Detection and containment | Proof owner |
| --- | --- | --- |
| Compiler or device incompatibility | Pin and test ABI, transforms and rollover. Block unsupported hosts early. | T000–T001 |
| Camera clock drift or overload | Measure flash and tone, count drops and stop on loss. | Clock and endurance owners |
| Capture recursion or disclosure | Check excluded overlay and active source text, hide overlay on failure, inspect decoded result. | Overlay and privacy owners |
| Disk exhaustion or process termination | Reserve space, retain earlier commit groups, reconcile without writing originals. | Storage and recovery owners |
| Preview differs from exported crop | Compare geometry and decoded fixture landmarks across transitions. | Composition and integration owners |
| Driver crash in process | Recover sealed media. Keep known driver failures in release notes. | Release owner |
