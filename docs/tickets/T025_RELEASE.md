# T025 — Independent release decision

| Field | Value |
| --- | --- |
| ID | T025 |
| Type / priority | Release review / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T025 / ../bloom-T025 (planned) |
| Parallel wave | H |
| Prerequisites | Independent PASS and integration of [T024](T024_PACKAGE.md) |
| Requirement | [NFR-025](../REQUIREMENTS.md) |
| Spec references | [09_CI](../09_CI.md), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

The owner must receive a reproducible go or no-go recommendation for one candidate.

## Independence and technical requirements

Own `evidence/release/`, this ticket and matching checks under `tests/T025/` if needed. Review the packaged artifact and its precise source revision. No changes to product files or publishing. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Reconcile all requirement evidence against the exact packaged tree and archive digest. Repeat affected gates and document deviations, rollback and limitations.

## Acceptance criteria

- [ ] A clean install completes A–D, synthetic CI and attended gates all pass against applicable code.
- [ ] Any unverified change, unresolved failed gate or unsupported claim withholds recommendation.

## Verification plan

Fresh reviewer checks evidence, archive hash, unchanged skills tree and branch diff, records verdict and leaves merge and publication to the owner.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
