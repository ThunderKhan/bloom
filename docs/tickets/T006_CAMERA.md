# T006 — Independent camera input

| Field | Value |
| --- | --- |
| ID | T006 |
| Type / priority | Local engine slice / P0 |
| Status | IN_REVIEW |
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

- [ ] Enabled camera emits a visible patch on the agreed sample seam across layout changes.
- [ ] Disabled, denied or disconnected devices never silently select a replacement.

## Verification plan

Test permission refusal and unplug with a fixture and physical device. Compare flash position against reference clock and check release.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline e679536d. See the ticket PR for candidate and changed paths.
- Run the [offline checks](../../shared/README.md) with the local tests. Exact outcomes reside in the PR.
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — Physical timing and unplug deferred to T018. See [camera notes](../../windows/camera/README.md).
- Integrated revision and evidence link — pending
