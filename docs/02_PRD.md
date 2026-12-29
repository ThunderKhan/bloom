# Product requirements

## Decision to serve

Bloom helps a person record a narrated screen demonstration, switch between presenter and screen, and repair the framing without repeating the take. The deliverable is a local MP4. A successful session can begin, recover, edit and finish offline. The working project is sensitive and is never the default share artifact.

| Person | Job and failure today | Observable outcome |
| --- | --- | --- |
| Developer or founder | Explain a release in one pass, keep a menu visible | Correct an obstructing bubble and zoom to the menu without reshooting |
| Educator | Run a long lesson, pause for questions | Pause excludes all tracks and compressed time stays synchronized |
| Support engineer | Show a reproduction without sharing an entire project | Choose a sanitized display, disable extra inputs, review the exact trim, export just the selected output |

Users who need livestream mixing, collaborative comments, automatic redaction or a hosted viewing link should use other tools. A trim cannot remove private material from a source project. Record only a prepared desktop with permission.

## Product rules

1. Ask before capturing. Display active sources even when their image is hidden. A scene changes composition only. Pause suspends all recording. Stop closes devices. Starting another take requires a new decision.
2. Make defaults boring. Screen only, sound and camera off, native pointer, no click history, no zoom. One Record action after confirmation. Show advanced tools on demand.
3. Keep originals independent. Each change to framing, cut, audio or motion can be undone. Preview and export use one composition calculation.
4. Keep decisions human. No models, assistants, inference, cloud processing or automatic content analysis. Optional zoom uses only explicit marks or opted-in click coordinates and fixed rules. Users can remove every cue.
5. No account, watermark, recording quota, subscription check, ads, tracking or automatic uploads. No dependence on developer tools at runtime.

## Release test

A new user can complete [the primary journey](WORKFLOWS.md) offline, revisit a saved take after restart and produce a playable, correctly synchronized clip. A second user can distinguish a hidden camera from an inactive camera before starting. Recovery and cancellation never overwrite an original. [Quality gates](06_VERIFICATION.md) define measurable targets. Use facilitated trials and local fixtures only. No in-product analytics.

## Priority and change control

[Scope](03_MVP.md) defines the proposed v1 boundary. The [requirement register](REQUIREMENTS.md) is normative for delivery. Amend the register, contract, affected tickets and acceptance examples together when an owner decision changes scope. Record rejected approaches and unresolved feasibility in the [decision record](10_ARCHITECTURE_DECISION.md).
