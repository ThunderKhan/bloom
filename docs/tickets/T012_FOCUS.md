# T012 — Opt-in focus cues

| Field | Value |
| --- | --- |
| ID | T012 |
| Type / priority | Local engine slice / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T012 / ../bloom-T012 (planned) |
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

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
