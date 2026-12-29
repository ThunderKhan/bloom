# T003 — Active time mapping

| Field | Value |
| --- | --- |
| ID | T003 |
| Type / priority | Local engine slice / P0 |
| Status | DONE |
| Owner / reviewer | Clock builder / independent Clock reviewer |
| Branch / worktree | ticket/T003 / ../bloom-T003 |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [NFR-003](../REQUIREMENTS.md) |
| Spec references | [contract](../contract.md#time), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

All tracks must use active session time across pauses and segment boundaries.

## Independence and technical requirements

Own `core/clock/`, this ticket and matching checks under `tests/T003/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Map performance-counter and endpoint positions with checked integer conversions. Track rate error and provide audio resampling ratios and tick windows.

## Acceptance criteria

- [x] F1 maps the mark to 3 s and emits 180 video and 288000 audio ticks.
- [x] Preroll, paused intervals and discontinuities never become ordinary recorded samples.

## Verification plan

Run F1 plus a 6 h simulated clock with nonintegral chunk boundaries and a synthetic drifting endpoint. Compare to rational arithmetic.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on f69f5162da87bbae94241604bcc7d45515ff9a07. Integrated via [PR #7](https://github.com/ThunderKhan/bloom/pull/7) f8b1243. [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52492405973) used the [pinned verification steps](../../shared/README.md). Four tests per engine. F1, phase, drift and overflow verified with integer time. Device clock calibration remains open.
