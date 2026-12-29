# T005 — Selected display capture

| Field | Value |
| --- | --- |
| ID | T005 |
| Type / priority | Local engine slice / P0 |
| Status | DONE |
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

- [x] A numbered test display supplies ordered timestamps with no pixels from a second display.
- [x] Picker cancellation, unsupported HDR or resolution and closed item produce distinct safe outcomes.

## Verification plan

Use contrasting test displays, resize during capture and compare selected frame corners, queue depth and released leases.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on 2088d54a0c0fffea54815e0bd75f133418095b66 from baseline 10c4e69. Integrated via [PR #13](https://github.com/ThunderKhan/bloom/pull/13) ba9200e. [Synthetic display checks](https://github.com/ThunderKhan/bloom/actions/runs/52495280110) and shared gates passed. See [worker notes](../../windows/display/README.md).

Two scripted sources supplied distinct frame corners and ordered timestamps. Cancellation, loss, color changes, resize, repeated timestamps and overload released borrowed frames. T018 must verify physical pairing, pointer visibility, actual isolation and device changes.
