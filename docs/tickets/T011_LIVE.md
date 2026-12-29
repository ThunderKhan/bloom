# T011 — Presenter controls

| Field | Value |
| --- | --- |
| ID | T011 |
| Type / priority | Frontend slice / P0 |
| Status | IN_REVIEW |
| Owner / reviewer | Live builder / Coordinator |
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

- [ ] All available layouts and pause are reachable while active badges survive hidden scenes.
- [ ] Conflicting shortcuts do not override other apps. Failed exclusion hides the strip and retains Stop access.

## Verification plan

Replay pending and failed snapshots. Inspect captured pixels for a duplicate bubble and verify shortcuts release on exit.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Based on 8944d806c06b546b7cb38907cdbe58f2639f2167. Candidate SHA and CI evidence on the ticket/T011 pull request.
- Owned ui/live, this ticket and delegated .github/workflows/live.yml. See [reproduction](../../ui/live/README.md).
- Independent review and integration pending. T018 must verify decoded pixels, actual shell and shortcut delivery. T023 owns attended accessibility checks.
