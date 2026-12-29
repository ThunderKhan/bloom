# T002 — Freeze executable seams

| Field | Value |
| --- | --- |
| ID | T002 |
| Type / priority | Foundation / P0 |
| Status | DONE |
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

- [x] Clean Windows run validates F1, F2 and fixture doubles offline after tool acquisition.
- [x] Wrong version, stale event and intentionally broken fixture fail the right check.

## Verification plan

Recompute expected ticks by hand, run both positive and negative controls and publish the ownership map and pinned toolchain.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on 7a1f5468fac41d777953d1c1e9715a48e0ee6616. Integrated via [PR #6](https://github.com/ThunderKhan/bloom/pull/6) 1c3603e. [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52491882444) used the [pinned verification steps](../../shared/README.md). Contract examples, negative checks, late callbacks, ticket graph and native fixture passed. Physical validation moved to T018.
