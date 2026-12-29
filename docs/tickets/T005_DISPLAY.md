# T005 — Selected display capture

| Field | Value |
| --- | --- |
| ID | T005 |
| Type / priority | Local engine slice / P0 |
| Status | IN_REVIEW |
| Owner / reviewer | Display builder / independent Display reviewer |
| Branch / worktree | ticket/T005 / ../bloom-T005 |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-005](../REQUIREMENTS.md) |
| Spec references | [04_TRD](../04_TRD.md#local-backend), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Only the explicitly selected SDR display may supply screen frames.

## Independence and technical requirements

Own `windows/display/`, this ticket and matching checks under `tests/T005/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Use the system picker, D3D pool, native pointer and bounded retention. Release leases on cancellation, size change or loss.

## Acceptance criteria

- [ ] A numbered test display supplies ordered timestamps with no pixels from a second display.
- [ ] Picker cancellation, unsupported HDR or resolution and closed item produce distinct safe outcomes.

## Verification plan

Use contrasting test displays, resize during capture and compare selected frame corners, queue depth and released leases.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline 10c4e699. See the ticket PR for candidate and changed paths.
- Run the [offline checks](../../shared/README.md) with the local tests. Exact outcomes reside in the PR.
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — [Host integration](../../windows/display/README.md) and real device evidence remain for T018
- Integrated revision and evidence link — pending
