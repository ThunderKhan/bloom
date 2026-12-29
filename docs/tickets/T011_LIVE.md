# T011 — Presenter controls

| Field | Value |
| --- | --- |
| ID | T011 |
| Type / priority | Frontend slice / P0 |
| Status | DONE |
| Owner / reviewer | Live builder / Live reviewer |
| Branch / worktree | ticket/T011 / isolated GitHub branch |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-011](../REQUIREMENTS.md) |
| Spec references | [05_UI_UX](../05_UI_UX.md#controls-and-accessibility), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

A presenter must switch scenes and reach Stop without embedding controls in the recording.

## Independence and technical requirements

Own `ui/live/`, this ticket and matching checks under `tests/T011/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Show acknowledged sources and elapsed time. Register scoped shortcuts, tray fallback and capture exclusion. Display layout preview only where exclusion works.

## Acceptance criteria

- [x] All available layouts and pause are reachable while active badges survive hidden scenes.
- [x] Conflicting shortcuts do not override other apps. Failed exclusion hides the strip and retains Stop access.

## Verification plan

Replay pending and failed snapshots. Inspect captured pixels for a duplicate bubble and verify shortcuts release on exit.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on a820f9ff0ea1ef024f8c04af7de05635a4ee4147 from baseline 8944d80. Integrated via [PR #22](https://github.com/ThunderKhan/bloom/pull/22) 5b4d77b. [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52602643741) and shared gates passed. The Windows presenter tests passed, including shortcut conflicts, hidden-strip fallback and queued Stop during Resume. T018 must verify actual shell delivery and decoded capture exclusion.

Reproduce with the [Windows workflow](../../.github/workflows/live.yml) from an isolated checkout. Attended keyboard and screen reader checks remain in T023.
