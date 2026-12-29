# Storage and data model

A project is a movable local folder ending in .bloom. Open by explicit selection. Use a new empty directory for every take. No global catalog, cloud identifier or database service. JSON is UTF-8, finite numbers only, exact integer time in microseconds. Validate structure before opening devices or allocating frames.

| Entity and file | Required fields | Relationships and constraints |
| --- | --- | --- |
| Project in project.json | version=1, projectId, createdUtc, canvas, source flags, clickOptIn, track descriptors | Unique local ID, immutable after arming. Exactly one screen, zero or one camera, mic and mix. No names, thumbnails or window titles. |
| Track descriptor | id, kind, codec, dimensions or rate and channels | Fixed per take. Screen and camera H.264 MP4, mic and mix PCM16 WAV at 48 kHz, mono or stereo. |
| Group in commits.jsonl | seq, startUs, endUs, files with trackId and byte count, event byte count | Increasing contiguous sequence from 0. One sealed chunk per enabled track, one events file. Intervals use active time. |
| Event in groups/seq/events.jsonl | tUs, order, kind, payload | Ordered by time then order. Initial scene at 0. Layout, manual focus or optional click only. Positions normalized to [0,1]. |
| Edit in edit.json | version, projectId, revision, trimIn, trimOut, scene list, focus list, gains, motion | Full effective list replaces generated defaults. Each cue has unique ID, project time, origin and validated geometry. Per-track gain 0–2, muted flag. Nonempty interval inside sealed duration. |
| Preferences in user profile | version, reducedMotion, countdownSeconds | Optional under LocalAppData/Bloom. Default 3 s countdown, choices 0/3/5. Respect OS reduced motion. No device choices, click consent, recordings or recent paths in preferences. |

Derive media names from validated numeric sequence and closed track kind, for example groups/0/screen.mp4. Store paths nowhere in project records. Times within each media chunk start at zero. Restore the original sample index from the first global tick at or after group start. Decoder metadata and durations must match planned samples including documented codec padding. If a last partial group lacks even one video tick, truncate to the last sealed interval and explain. Never move cues to a different time. A minimum one-frame take is required.

## Windows v1 handoff

The group writer creates a 36-character hyphenated project GUID without braces. Pass the exact same identifier to the editor. New takes assign track IDs 1 through 4 to screen, camera, microphone and playback mix respectively. Skip disabled IDs. On read use the project descriptors. An exclusive handle on project.lock and pinned, verified directory handles must cover the whole operation, including edits. Only transfer ownership after the writer has closed.

- Each commits.jsonl record contains seq, startUs, endUs, files (trackId and bytes per entry) and eventBytes. The complete.json marker contains the last committed seq and durationUs. Ignore pending files during recovery.
- In events.jsonl the scene payload is screen, bubble, presenter or split. The camera track is named camera even in a presenter scene. Focus and click events use lowercase kinds and a two-number [x, y] payload. Resolve equal-time ordering before constructing the effective scene list. Assign positive, globally unique cue IDs across scenes and focus points. Preserve IDs through edits.
- The initial draft starts at revision 1. Each successful save advances it by one. The effective scenes array contains id, tUs, origin (live or manual), kind, x, y and diameter. Focus entries contain id, tUs, origin (manual or click), x and y. Each gains entry contains trackId, gain and muted. Motion is a boolean. A saved empty focus array suppresses every proposal. Keep the prior validated revision in edit.json.bak.

## Write protocol

1. Acquire an exclusive OS file handle on the project lock. A leftover lock name alone does not indicate ownership. Validate target on local NTFS, check free space and create metadata exclusively. Only one active project per process.
2. Encode into a new group with temporary filenames. Finalize, flush and close each stream, verify sizes and independently decodable boundaries. Rename within the folder. Flush the matching events file even if it is empty. No reuse of sequence numbers for existing files.
3. Append a complete newline-terminated journal row only after all files are durable to the extent the OS supports. Flush before reporting sealedUs. Never promise power-loss durability. On normal stop write a completion marker containing final sequence and duration. A missing marker requires reconciliation.
4. Save edits via a sibling temp, flush, validate, then replace with backup or create exclusively for first save. Retain one previous valid revision. Undo/redo affects the in-memory draft. After reopen start a new undo history. On failure retain dirty state and offer retry. Version 1 has no migrations. Refuse newer versions without rewriting.

## Recovery and lifecycle

Scan the journal in order. Stop at the first torn row, duplicate, gap, missing file, size mismatch, invalid event or undecodable group. Offer the verified common prefix with its exact duration and reason. No valid group means no playable recovery. Never stitch across loss or silently delete trailing files. Save a confirmed recovery into a fresh sibling project with a new identity and only verified media. Regenerate initial edits from events if a valid matching revision is unavailable. Preserve the damaged original. An invalid edit alone permits selecting a validated backup. Normal reopen does not rewrite the project.

Stream the journal and events. Bound individual rows to 64 KiB and metadata or edit documents to 16 MiB each. Reject excessive nesting above 16, duplicate keys, unsafe dimensions, non-finite values and overflow. Fail explicitly if an edit exceeds a bound, preserving media and last revision. Do not read linked paths or enumerate unrelated folders. Deletion and backup are explicit filesystem tasks after closing. Exporting, trimming or uninstalling never removes originals.

## Capacity example

At target 8 Mb/s screen and 3 Mb/s camera plus two stereo PCM tracks at 1.536 Mb/s each, expect about 6.33 GB per active hour before container overhead. A separate export at 8.16 Mb/s adds about 3.67 GB per hour. Show an estimate using actual enabled tracks, a 20% margin and 512 MiB reserve. Check the reserve plus one estimated group before starting and at every group. Monitor during writes. Stop early if the reserve is crossed. Quotas, other writers and variable bitrates may still cause early failure.
