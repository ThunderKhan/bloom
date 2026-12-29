# T000 — Blood host boundary

| Field | Value |
| --- | --- |
| ID | T000 |
| Type / priority | Feasibility / P0 |
| Status | IN_REVIEW |
| Owner / reviewer | ABI builder / independent ABI reviewer |
| Branch / worktree | ticket/T000 / ../bloom-T000 |
| Parallel wave | A |
| Prerequisites | Approval and assignment only |
| Requirement | [NFR-000](../REQUIREMENTS.md) |
| Spec references | [10_ARCHITECTURE_DECISION](../10_ARCHITECTURE_DECISION.md#decision-gates), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

A pinned Blood build must exchange typed actions with a Windows host and release borrowed resources.

## Independence and technical requirements

Own `proof/abi/`, this ticket and matching checks under `tests/T000/` if needed. Use an isolated experiment with synthetic inputs and real target hardware. No production scaffolding or changes to the other proof. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Pin tool and SDK versions, record provenance and build a minimal post-approval native experiment. Round-trip a u64, a UTF-8 view and an opaque handle through the C boundary.

## Acceptance criteria

- [ ] Two clean profiles reproduce the same values and close all handles after 100 opens.
- [ ] Invalid length and duplicate close cause no read past the view or double release.

## Verification plan

Compare against known bytes and process handle counts. Save exact build and teardown commands. Block on unexplained ABI behavior.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline 1dcc234. See ticket PR for candidate SHA, proof/abi and isolated Windows check.
- Linux check and lint passed. 100 cycles, 400 rejections, descriptors 6 to 6. Windows results pending.
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — Require two Windows runs and fresh review before integration.
- Integrated revision and evidence link — pending
