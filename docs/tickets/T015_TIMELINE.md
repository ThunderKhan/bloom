# T015 — Correct a scene in review

| Field | Value |
| --- | --- |
| ID | T015 |
| Type / priority | Frontend slice / P0 |
| Status | DONE |
| Owner / reviewer | Timeline builder / Independent reviewer |
| Branch / worktree | ticket/T015 / GitHub branch |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-015](../REQUIREMENTS.md) |
| Spec references | [05_UI_UX](../05_UI_UX.md#interaction-matrix), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

A presenter must correct framing and audio using the keyboard or direct manipulation.

## Independence and technical requirements

Own `ui/timeline/`, this ticket and matching checks under `tests/T015/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Bind ruler, scene intervals, zoom spans, trim, bubble fields, mute and gain controls to revisioned edit actions. Support undo, redo and save.

## Acceptance criteria

- [x] A covered button can be revealed for one scene and saved. Drag and numeric controls agree.
- [x] Invalid ranges show an inline error. Dirty close requires a decision and preserves dismissal focus.

## Verification plan

Use an F2 snapshot to compare dispatched actions for mouse and keyboard. Check screen reader names and reversible removal of zooms.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on 3d23ac4aa611b5d47fa740c1f8aafa54e8b517c6 from baseline 8944d80. Integrated via [PR #24](https://github.com/ThunderKhan/bloom/pull/24) bae31bf. [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52603439921) and shared gates passed. F2 native control tests passed for drag and numeric parity, trim selection, manual zoom precedence, history, dirty close and save. T020 supplies the editor, preview and revision acknowledgements.

Reproduce with the [Windows workflow](../../.github/workflows/timeline.yml) from an isolated checkout. Attended keyboard and screen reader checks remain in T023.
