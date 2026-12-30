# T016 — Flatten a saved revision

| Field | Value |
| --- | --- |
| ID | T016 |
| Type / priority | Local engine slice / P0 |
| Status | DONE |
| Owner / reviewer | Export builder / Export reviewer |
| Branch / worktree | ticket/T016 / ../bloom-T016 |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [FR-016](../REQUIREMENTS.md) |
| Spec references | [04_TRD](../04_TRD.md#delivery-contract), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

A user must receive one independently playable MP4 containing only the intended output.

## Independence and technical requirements

Own `media/export/`, this ticket and matching checks under `tests/T016/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Consume contract frames and mix through a fake provider first. Encode H.264 and optional AAC, enforce path policy, reopen and publish exclusively.

## Acceptance criteria

- [x] F2 produces 120 frames, expected duration and only selected streams.
- [x] Collision, cancellation or disk fault preserves old files and source bytes with no partial final name.

## Verification plan

Inspect stream metadata and first and last decoded frames with a separate player. Test cancel during flush and retry.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline c2e9e89, candidate f49db5263567b31cb4499bae0261fa96a88f13cd, changed paths in [PR #27](https://github.com/ThunderKhan/bloom/pull/27).
- Commands and results in [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52681955274). Two synthetic MP4s independently decoded to 120 frames each. Verified Rec.709, stereo boundaries, cancellation and collision handling. T020 must connect the saved revision to the real renderer.
- Independent Export reviewer PASS on the candidate above.
- Integrated at 1916b77d70147961835f7658d7abbb5f1543801a.
