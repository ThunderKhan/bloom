# Desktop interaction specification

## Hierarchy and visual direction

Keep the content largest. The recorder shows one display summary, optional sources, destination and a single primary Record button. Use sentence case and native typography (Segoe UI, 14 logical px body, 20 headings), 8 px spacing steps, minimum 32 px controls and 2 px visible focus. Proposed dark canvas #151519, foreground #FAFAFC, secondary #C7C7D1, accent #FF8799 with dark text. Use system colors in high contrast. Confirm contrast before accepting. Pair every colored dot with a text state. Reserve solid red and a square icon for Stop. No pulsing, decorative playback or remote fonts.

## Surfaces

| Surface | Primary action | Context and recovery |
| --- | --- | --- |
| Start | Use the system picker, confirm the numbered display, confirm Record | Choose the initial available layout. Explain that the entire confirmed monitor is recorded. Never preselect it. Cancel on dismissal and ask for a fresh selection if the picker and confirmation disagree. Show source number, resolution, camera preview on explicit enable, meters, destination, approximate capacity, optional click use and countdown. Denied input stays visibly unavailable. User can explicitly disable it. Open project is secondary. |
| Countdown | Cancel | Show target and active inputs, allow Escape, never persist test preview. Stop preview on cancel. |
| Live strip | Pause or Stop | Media elapsed, active source badges, layout, manual focus mark and distinct Paused text. Keep Stop reachable via tray and tested shortcut. Pending actions show progress. |
| Review | Play, correct, export | Left source summary, center canvas, right properties for selection. Bottom time ruler with trim handles, scene markers, zoom spans and audio lanes. At narrow widths collapse properties into a labeled drawer. |
| Recovery | Open verified copy | Show last playable duration and excluded remainder. Offer leave untouched. No silent repair. |
| Export | Choose destination | Show saved revision, duration, audio flags and capacity. Export progress, Cancel, then Open folder. On collision suggest another name. |

## Controls and accessibility

Tab order follows displayed groups. Space activates focused buttons or toggles play on the canvas. Arrow keys step a frame on the ruler. Provide numeric start, end, zoom anchor and bubble size/position inputs beside draggable controls. Delete removes a selected optional cue. Ctrl+Z/Y undo/redo, Ctrl+S saves. Escape cancels a countdown or closes a dialog, never discards a take. Restore invoking focus. Avoid shortcut interception in text fields. Announce state changes and failures once to Narrator. Timeline markers expose time, type, selection and editable values. No color-only status.

Offer session-only registered shortcuts Ctrl+Alt+1 through 4 for screen, bubble, presenter and split, Ctrl+Alt+P for pause/resume, Ctrl+Alt+Z for mark and Ctrl+Alt+S for stop. A conflict leaves the OS binding intact. Show unavailable bindings and tray alternatives. Release registrations on stop. Do not record keys. If strip exclusion is unavailable hide it before capture and require a tested tray or keyboard stop. Hide preview overlays too. Never rely on exclusion to protect secrets.

## Interaction matrix

| Event | Feedback | Required invariant |
| --- | --- | --- |
| Switch to presenter | Camera fills preview, “Screen still recording” remains visible in status | Source tracks unchanged |
| Switch to screen | Camera hidden, “Camera still recording” if enabled | No implied camera disable |
| Pause | Acknowledged paused text, frozen time, Resume | No samples or click events persisted |
| Drag bubble then undo | Outline, constrained position, numeric values | Other scene intervals unchanged |
| Select focus span | Preview before and after at playhead | Disable or delete without changing source |
| Lock, unplug or disk fault | Stop, reason, recovery action | No automatic restart |
| Export fails | Preserve review and show retry action | No prior file modified |

At 100%, 150% and 200% scale test 1280×720 and 1920×1080 physical desktops. Allow scrolling to controls and collapsed panels without losing Stop. Respect reduced motion for both interface and initial edit. The saved project motion choice governs preview and export identically. No automatic change on another host.
