# T015 — Correct a scene in review

| Field | Value |
| --- | --- |
| ID | T015 |
| Type / priority | Frontend slice / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T015 / ../bloom-T015 (planned) |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-015](../REQUIREMENTS.md) |
| Spec references | [05_UI_UX](../05_UI_UX.md#interaction-matrix), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

A presenter must correct framing and audio using the keyboard or direct manipulation.

## Independence and technical requirements

Own `ui/timeline/`, this ticket and matching checks under `tests/T015/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Bind ruler, scene intervals, zoom spans, trim, bubble fields, mute and gain controls to revisioned edit actions. Support undo, redo and save.

## Acceptance criteria

- [ ] A covered button can be revealed for one scene and saved. Drag and numeric controls agree.
- [ ] Invalid ranges show an inline error. Dirty close requires a decision and preserves dismissal focus.

## Verification plan

Use an F2 snapshot to compare dispatched actions for mouse and keyboard. Check screen reader names and reversible removal of zooms.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
