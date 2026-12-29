# Contract v1

Shared v1 seam. See the [executable examples](../shared/README.md) and keep changes coordinated. All messages are local values. Session IDs are fresh per take. Revisions increase monotonically. No HTTP layer.

## Commands

| Request | Accepted state | Result |
| --- | --- | --- |
| Configure(display, initialScene, optional camera, mic, mix, clickOptIn, folder) | Idle | Validated selection or field-level refusal. No persistent device permissions inferred. |
| Start(selection) | Idle with confirmed selection | Arming with cancellable countdown, then Recording after all starts succeed. Denial closes all opened resources and returns Idle. |
| Scene(kind, rectangle), Mark(x,y) | Recording | Time-stamped replacement cue or focus anchor. Missing camera rejects camera layouts. Mark requires a visible screen. |
| Pause / Resume | Recording / Paused | Quiesce all producers and seal / restart selected devices at the same project position. No persistence of paused samples. |
| Stop | Recording or Paused | Finalizing then Review for nonempty duration. Empty take returns Idle with explanation. Duplicate Stop shares the pending result. |
| Open(folder) / Recover(folder) | Idle | Validate and enter Review or offer a read-only salvage summary. Recovery requires explicit confirmation. |
| Edit(baseRevision, change) / Undo / Redo | Review | New draft with reversible edits. Reject stale base. Save publishes a new validated revision. |
| Export(revision, path) / CancelExport | Review with saved revision / Exporting | Progress and completion or cancellation back to Review. |
| Close | Review or Idle | Prompt on dirty edits, preserve committed media and release lock. Closing while recording requests Stop confirmation. |

Snapshot fields include id, generation, state, pending command, active source flags, visible scene, elapsedUs, sealedUs, dropped count, revision, dirty flag, progress and optional fault. Pending commands disable incompatible actions. Invalid transitions return InvalidState with no write. Classify faults as Permission, Unsupported, DeviceLost, DiskLow, Busy, InvalidProject, Stale, Overload or Encode. Report a safe action and last sealed duration. Device loss, display geometry change or session lock while recording forces stop. On resume recheck before accepting samples. Never auto-resume on unlock. Requests from obsolete generations are discarded.

## Time

Signed 64-bit integer microseconds. Set zero at the confirmed start barrier. Convert source clock deltas with checked arithmetic. Subtract completed pauses, reject preroll and late samples outside their active interval. Sample at floor(n × 1000000 / 30) for each global video tick n and floor(n × 1000000 / 48000) for audio sample n. Do not reset phase on segment boundaries. Use the latest eligible image, black before the first frame. Map device positions to session time and resample audio to absorb measured rate error. Surface timestamp discontinuity as a fault if alignment cannot be proven. Stop and trim endpoints are exclusive.

Fixture **F1** uses a numbered 16:9 checkerboard, a camera color patch and a 48 kHz tone synchronized to a flash. Start at wall second 10, pause at 12, resume at 15, stop at 19. Six active seconds yield 180 video ticks and 288000 samples per channel. A mark at wall 16 maps to project second 3. Nothing in [12,15) survives. Adjacent groups created by pause contain 2 s then 4 s.

## Frame plan

Source time = trimIn + output time. Apply the last cue at or before source time, including cues before trimIn. One scene per time, later explicit edit wins. Scene endpoints are screen fit, camera fit, screen plus circular camera, or equal-width screen-left and camera-right panes. Preserve aspect ratio with matte, center crop only inside the bubble. Default bubble diameter 22% of canvas height, bottom right with 4% height inset. Allow 12–40%, clamped inside the canvas. Interpolate layouts by crossfading the two composed endpoints over 200 ms beginning at the cue. Initial layout and reduced motion use cuts. Coalesce adjacent live changes less than 200 ms apart to the last. Reject overlapping manual transitions with a clear hint. Trim preserves the original phase.

Focus affects the screen pane only. Use normalized source coordinates after DPI and display-origin conversion. For a manual mark start at scale 1, ease to 1.5 over 200 ms using 3u² − 2u³, hold 1 s and ease back over 200 ms. Clamp center on both axes to [0.5/scale, 1−0.5/scale]. Truncate at end. Reduced motion disables zoom. For opted-in displayed-screen clicks, propose the same envelope after stop. Skip clicks within an accepted envelope. Manual marks displace overlapping suggestions. Reject overlapping manual envelopes. Removing a suggestion persists across reopen. No click capture on other displays, over recorder controls, during pause or in presenter-only scenes.

Fixture **F2** uses F1, bubble opening, split at 2 s and a manual center mark at 3 s. Trim [1,5) yields 120 frames, split halfway through its fade at output 1.1 s, scale 1.5 at output 2.2 s and identity at 3.4 s. Screen-only export must have no camera patch. A cue at trimOut is never rendered.
