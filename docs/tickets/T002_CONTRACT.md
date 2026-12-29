# T002 — Freeze executable seams

| Field | Value |
| --- | --- |
| ID | T002 |
| Type / priority | Foundation / P0 |
| Status | IN_REVIEW |
| Owner / reviewer | Contract builder / Independent reviewer |
| Branch / worktree | ticket/T002 / ../bloom-T002 |
| Parallel wave | B |
| Prerequisites | Independent PASS and integration of [T000](T000_ABI.md), [T001](T001_MEDIA.md), [T026](T026_STIMULUS.md) |
| Requirement | [NFR-002](../REQUIREMENTS.md) |
| Spec references | [contract](../contract.md#commands), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Owners must reproduce one versioned interface and fixture pack before branching.

## Independence and technical requirements

Own `shared/`, this ticket and matching checks under `tests/T002/` if needed. Consume both proof reports. Own shared conventions, fixtures and CI only. No feature code. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Freeze ABI ownership, state and fault examples, storage shapes, UI intentions and render plans. Pin build commands and test entry points. Add the planned documentation and synthetic CI gates.

## Acceptance criteria

- [ ] Clean Windows run validates F1, F2 and fixture doubles offline after tool acquisition.
- [ ] Wrong version, stale event and intentionally broken fixture fail the right check.

## Verification plan

Recompute expected ticks by hand, run both positive and negative controls and publish the ownership map and pinned toolchain.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline b8a72b3. See [shared checks](../../shared/README.md) and ticket PR for immutable head, logs and integration.
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
