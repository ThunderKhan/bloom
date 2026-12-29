# T023 — Interaction and accessibility review

| Field | Value |
| --- | --- |
| ID | T023 |
| Type / priority | Verification / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T023 / ../bloom-T023 (planned) |
| Parallel wave | F |
| Prerequisites | Independent PASS and integration of [T020](T020_STUDIO.md) |
| Requirement | [NFR-023](../REQUIREMENTS.md) |
| Spec references | [06_VERIFICATION](../06_VERIFICATION.md#release-budgets), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Users must understand hidden tracks and complete an accessible independent export.

## Independence and technical requirements

Own `evidence/usability/`, this ticket and matching checks under `tests/T023/` if needed. Audit an immutable integrated build. Return failures to module owners. Do not modify the implementation under review. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Run the research scenarios, keyboard, Narrator, contrast, zoom, reduced-motion and visual regression matrix. Retain only consented summaries.

## Acceptance criteria

- [ ] All three roles distinguish pause from a scene change and share only the clip.
- [ ] Any obscured Stop action, focus trap or misunderstood source state requires correction and retest.

## Verification plan

Record task completion and assistance per workflow plus frame comparisons at scaled resolutions. Missing sessions are inconclusive.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
