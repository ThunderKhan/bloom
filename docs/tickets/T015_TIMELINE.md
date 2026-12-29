# T015 — Correct a scene in review

| Field | Value |
| --- | --- |
| ID | T015 |
| Type / priority | Frontend slice / P0 |
| Status | IN_REVIEW |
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

- [ ] A covered button can be revealed for one scene and saved. Drag and numeric controls agree.
- [ ] Invalid ranges show an inline error. Dirty close requires a decision and preserves dismissal focus.

## Verification plan

Use an F2 snapshot to compare dispatched actions for mouse and keyboard. Check screen reader names and reversible removal of zooms.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Baseline 8944d806c06b546b7cb38907cdbe58f2639f2167. Review the candidate and its Windows run on the ticket/T015 PR. Scope includes ui/timeline, this ticket and the delegated timeline workflow.

From ui/timeline in the x64 VS tools prompt with SDK 10.0.26100.0 run the two build commands in [timeline.yml](../../.github/workflows/timeline.yml), then test.exe. Expect identical actions for the clamped numeric and mouse positions, unchanged split, revisioned save, reversible zoom deletion, named controls, rejected invalid edits and retained focus after cancel.

The host supplies validated Review data and implements the edit, persistence and preview seams. Call Panel::key before dialog translation and Panel::canClose before destroying the parent. The fixture exercises native controls with synthetic inputs only. T020 owns host wiring, scrolling and actual media. T023 owns attended Narrator, scaling, contrast and keyboard trials. Independent review and integration pending.
