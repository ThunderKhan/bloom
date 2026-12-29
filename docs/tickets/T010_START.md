# T010 — Source selection and consent

| Field | Value |
| --- | --- |
| ID | T010 |
| Type / priority | Frontend slice / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T010 / ../bloom-T010 (planned) |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-010](../REQUIREMENTS.md) |
| Spec references | [05_UI_UX](../05_UI_UX.md#surfaces), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

A new user must confirm the target, inputs and storage before a take.

## Independence and technical requirements

Own `ui/start/`, this ticket and matching checks under `tests/T010/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Build native source summary, optional previews and meters, disk estimate, preference controls and cancellable countdown against snapshots.

## Acceptance criteria

- [ ] Keyboard selection reaches Record with explicit display and optional sources off by default.
- [ ] A canceled countdown or denial closes preview and never persists samples or opt-ins.

## Verification plan

Drive a mock picker with low disk, denial and restart. Inspect action sequence, focus and preference file.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
