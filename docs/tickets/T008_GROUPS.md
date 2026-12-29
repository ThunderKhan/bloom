# T008 — Commit playable track groups

| Field | Value |
| --- | --- |
| ID | T008 |
| Type / priority | Local engine slice / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T008 / ../bloom-T008 (planned) |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [NFR-008](../REQUIREMENTS.md) |
| Spec references | [STORAGE](../STORAGE.md#write-protocol), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Each common checkpoint must reference finalized media for every selected track.

## Independence and technical requirements

Own `store/groups/`, this ticket and matching checks under `tests/T008/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Coordinate native encoders, WAV writers and ordered event chunks. Enforce lock, free space, flush order and completion marker. Consume global tick windows.

## Acceptance criteria

- [ ] Five-second cadence and shortened pause groups decode independently with exact inventory.
- [ ] Failing any writer or reserve check stops before publishing an incomplete row.

## Verification plan

Inject a fault at each boundary, compare the journal with actual decodable files, and contend for the same project twice.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
