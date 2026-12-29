# Privacy and security review

## Trust and consent

Assets include screen pixels, ambient speech, camera frames, pointer positions, filenames and edit history. Protect them from accidental sharing, unexpected persistence and unintended application access. Operate as the signed-in user. No listeners, analytics, update polling, remote assets, uploads or background capture at login. No network required after acquiring the archive. Windows itself, drivers and user-installed sync clients are separate trust domains.

Require a fresh display selection and explicit optional inputs per take. Explain that the camera and screen stay recorded when hidden, and endpoint audio includes other applications. Show previews only on explicit selection. Close on cancellation. Offer a plain screen-only path. Use registered actions and narrowly scoped click coordinates only with per-take consent. Never retain keyboard content, clipboard, input text, window titles or browsing history. Discard out-of-bounds points before buffering. Stop collection before acknowledging pause. Stop on session lock. Do not bypass OS prompts or protected surfaces.

| Boundary | Hazard | Required control and evidence |
| --- | --- | --- |
| User to OS device | Stale or substituted input | Match selected identity at start and resume. Deny silently switching. Test unplug and revoked permission. |
| Display to saved screen | Presenter thinks hidden content is private | Explicit confirmation, badges and tray status. Inspect decoded screen source with camera hidden and visible. |
| Project to parser | Untrusted directory or corrupted media | Validate version, limits, expected names, containment and final handle identity. Refuse UNC, remote, junction and symlink targets, including links in parent paths. Use bounded decode and supported updated OS components. Do not execute project content. |
| Local storage to other users | Shared or synchronized directory | Default to a new directory under LocalAppData/Bloom/Projects with user-local permissions. Warn when changing location. No encryption claim. Ordinary filesystem permissions cannot protect against a privileged local process. |
| Editor to recipient | Hidden media or descriptive metadata travels with export | Render a new flattened video, allow only expected media streams and technical metadata. Review decoded samples and stream inventory. No project sharing action. |
| Failure to logs | Screens or filenames in diagnostics | Show short fault codes, counts and timings. No persistent diagnostic logs by default. No crash uploads. Check temporary outputs and sanitized evidence after failure. |

Capture only with appropriate consent. Review the final clip manually. Uninstall leaves media and edits intact. Provide explicit folder locations for manual removal, including backup edits and failed exports. Deleted files may remain in system backups. No secure erase promise.

## Distribution

Record compiler provenance, runtime dependencies, versions, licenses, hashes and release signature status. Package only approved binaries and notices. Never include development skills, user recordings, test captures or credentials. Reject a release if provenance or redistribution rights are unresolved. No automatic downloads on missing codecs. Treat any new network feature or persistent diagnostic policy as a product-scope change requiring separate review.
