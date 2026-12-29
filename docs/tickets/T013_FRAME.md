# T013 — Deterministic composition

| Field | Value |
| --- | --- |
| ID | T013 |
| Type / priority | Local engine slice / P0 |
| Status | DONE |
| Owner / reviewer | Frame builder / independent Frame reviewer |
| Branch / worktree | ticket/T013 / ../bloom-T013 |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-013](../REQUIREMENTS.md) |
| Spec references | [contract](../contract.md#frame-plan), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Preview and export must agree on transforms at any project time.

## Independence and technical requirements

Own `core/frame/`, this ticket and matching checks under `tests/T013/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Compute half-open trim mapping, pane fit, circular crop, cue fades, focus envelope, reduced motion and clamped geometry as a pure plan.

## Acceptance criteria

- [x] F2 matches the specified times and camera patch disappears in screen-only mode.
- [x] Corner marks cannot expose pixels beyond the source. Camera layouts require a track.

## Verification plan

Check exact rectangles at start, midpoint and end, clips shorter than transitions and random seek order against hand-drawn reference positions.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on ded0dc72d990ee40e8f77d0ef506b2fa30906f5c. Integrated via [PR #9](https://github.com/ThunderKhan/bloom/pull/9) 486d2fb. [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52492965992) used the [pinned verification steps](../../shared/README.md). Five tests per engine including trimming a coalesced live burst and manual replacement. Pixel verification remains in T019.
