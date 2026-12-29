# T012 — Opt-in focus cues

| Field | Value |
| --- | --- |
| ID | T012 |
| Type / priority | Local engine slice / P0 |
| Status | IN_REVIEW |
| Owner / reviewer | Focus builder / Focus reviewer |
| Branch / worktree | ticket/T012 / GitHub branch |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-012](../REQUIREMENTS.md) |
| Spec references | [contract](../contract.md#frame-plan), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Presenters must be able to mark a target and optionally suggest zooms from clicks.

## Independence and technical requirements

Own `core/focus/`, this ticket and matching checks under `tests/T012/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Restrict collection to opted-in display interactions during active screen scenes. Map coordinates across DPI, filter controls, prioritize manual marks and persist proposals as editable cues.

## Acceptance criteria

- [ ] A manual mark overrides nearby click suggestions. Two nearby clicks yield one envelope.
- [ ] No automatic points persist without consent, during pause or outside the selected display.

## Verification plan

Use two display origins and scaled coordinates with known centers and edges. Inspect the raw event list and removed suggestions after reload.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline 26a8118. Candidate and review tracked in the T012 PR. Run [core checks](../../shared/README.md) inside core/focus.
- T018 supplies physical Win32 desktop coordinates for opted-in clicks, current gate state and display-relative DIPs for deliberate marks. Filter before recording. Use positive increasing IDs across the take and active microseconds.
- Resolve after stop. Save the resulting effective list through T009. Always supply the saved list on reopen, even when empty. T013 owns the zoom curve. No global hooks or file I/O here.
- Integration pending.
