# T019 — Shared preview and export renderer

| Field | Value |
| --- | --- |
| ID | T019 |
| Type / priority | Integration / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T019 / ../bloom-T019 (planned) |
| Parallel wave | D |
| Prerequisites | Independent PASS and integration of [T013](T013_FRAME.md), [T014](T014_MIX.md) |
| Requirement | [FR-019](../REQUIREMENTS.md) |
| Spec references | [04_TRD](../04_TRD.md#local-backend), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

The same source time must yield the same scene and mix when seeking or exporting.

## Independence and technical requirements

Own `media/render/`, this ticket and matching checks under `tests/T019/` if needed. Use actual prerequisite modules. Substitute v1 fixtures only for interfaces outside this integration boundary. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Decode verified groups, apply D3D plan and color conversion, synchronize playback and drop superseded scrub requests. Expose pull frames for encoding.

## Acceptance criteria

- [ ] F2 after random seeks matches linear render and correct mix at each landmark.
- [ ] Late seeks cannot replace the newest preview. Decode failure stops rendering with a recoverable fault.

## Verification plan

Compare numbered frames, masks, matte, reference color bars and tones against independent samples including a group boundary.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
