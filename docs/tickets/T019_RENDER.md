# T019 — Shared preview and export renderer

| Field | Value |
| --- | --- |
| ID | T019 |
| Type / priority | Integration / P0 |
| Status | DONE |
| Owner / reviewer | Render builder / Render reviewer |
| Branch / worktree | ticket/T019 / GitHub branch |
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

- [x] F2 after random seeks matches linear render and correct mix at each landmark.
- [x] Late seeks cannot replace the newest preview. Decode failure stops rendering with a recoverable fault.

## Verification plan

Compare numbered frames, masks, matte, reference color bars and tones against independent samples including a group boundary.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on 61cf574b89c03ad931a7edaf49467b76a7562d27 from baseline 8944d80. Integrated via [PR #21](https://github.com/ThunderKhan/bloom/pull/21) 32bb0bb. [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52603038461) and shared gates passed. F2 passed with real T013 and T014 logic, generated T008 groups, 120 ordered frames, nine random seeks and 192000 stereo pairs. T020 must schedule physical playback, verify latency and expand landmark checks around every edit and trim.

Reproduce with the [Windows workflow](../../.github/workflows/render.yml) from an isolated checkout. See [renderer integration](../../media/render/README.md).
