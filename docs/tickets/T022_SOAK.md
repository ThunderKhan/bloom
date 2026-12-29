# T022 — Continuity and recovery audit

| Field | Value |
| --- | --- |
| ID | T022 |
| Type / priority | Verification / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T022 / ../bloom-T022 (planned) |
| Parallel wave | F |
| Prerequisites | Independent PASS and integration of [T020](T020_STUDIO.md) |
| Requirement | [NFR-022](../REQUIREMENTS.md) |
| Spec references | [06_VERIFICATION](../06_VERIFICATION.md#release-budgets), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

The integrated recorder must meet duration, synchronization, resource and recovery targets.

## Independence and technical requirements

Own `evidence/soak/`, this ticket and matching checks under `tests/T022/` if needed. Audit an immutable integrated build. Return failures to module owners. Do not modify the implementation under review. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Run the named baseline, collect timing and memory traces, reproduce overload and crash cases with synthetic numbered inputs.

## Acceptance criteria

- [ ] Every continuity, interaction and resource budget passes with hardware and sample counts attached.
- [ ] Missing markers, concealed loss or recovery beyond the valid prefix fails review.

## Verification plan

Execute the full 60-minute protocol, interrupted 13 s take and disk denial. Report measured offsets and median growth.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
