# T020 — Open, repair and deliver

| Field | Value |
| --- | --- |
| ID | T020 |
| Type / priority | Integration / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T020 / ../bloom-T020 (planned) |
| Parallel wave | E |
| Prerequisites | Independent PASS and integration of [T009](T009_EDITS.md), [T015](T015_TIMELINE.md), [T016](T016_EXPORT.md), [T017](T017_RECOVER.md), [T018](T018_RECORD.md), [T019](T019_RENDER.md) |
| Requirement | [FR-020](../REQUIREMENTS.md) |
| Spec references | [WORKFLOWS](../WORKFLOWS.md#a-product-demo), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

One desktop flow must go from Stop or Open through recovery, review and delivery.

## Independence and technical requirements

Own `host/studio/`, this ticket and matching checks under `tests/T020/` if needed. Use actual components together. No fake is sufficient for the end-to-end verdict. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Join recorder to project selection, recovery confirmation, shared renderer, inspector, save and export progress. Keep the project lock through review.

## Acceptance criteria

- [ ] A completed A journey and recovered D journey both reopen, edit and export offline.
- [ ] Dirty close, stale edits or canceled export return to the correct revision without overwrites.

## Verification plan

Run A–D with real adapters, compare decoded output to preview and retry after a forced export failure.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
