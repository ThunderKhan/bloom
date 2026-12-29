# T006 — Independent camera input

| Field | Value |
| --- | --- |
| ID | T006 |
| Type / priority | Local engine slice / P0 |
| Status | DONE |
| Owner / reviewer | Camera builder / independent Camera reviewer |
| Branch / worktree | ticket/T006 / ../bloom-T006 |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-006](../REQUIREMENTS.md) |
| Spec references | [04_TRD](../04_TRD.md#local-backend), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

An optional camera must provide a separate calibrated stream even under a hidden scene.

## Independence and technical requirements

Own `windows/camera/`, this ticket and matching checks under `tests/T006/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Bind explicit selection and preview to Source Reader. Deliver timestamped samples up to 720p30 and close on cancel or device loss.

## Acceptance criteria

- [x] Enabled camera emits a visible patch on the agreed sample seam across layout changes.
- [x] Disabled, denied or disconnected devices never silently select a replacement.

## Verification plan

Test permission refusal and unplug with a fixture and physical device. Compare flash position against reference clock and check release.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on 9cb6c0d85a7f925ea10b8c50b988c2e3b6b57ca4 against e679536. [PR #11](https://github.com/ThunderKhan/bloom/pull/11) merged as 33d3b69. [Camera checks](https://github.com/ThunderKhan/bloom/actions/runs/52494467544) compiled the native reader and passed generated RGB32 patch, clock, denial, disconnect, overload and cancellation checks. [Shared checks](https://github.com/ThunderKhan/bloom/actions/runs/52494467609) passed. Follow the [worker instructions](../../windows/camera/README.md) to reproduce.

The worker has no layout input. A synthetic consumer models preview visibility while keeping the recording track active. T018 must still verify actual scene transitions, physical flash alignment, unplug and driver cancellation with the integrated host. No camera was accessed in CI.
