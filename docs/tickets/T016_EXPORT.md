# T016 — Flatten a saved revision

| Field | Value |
| --- | --- |
| ID | T016 |
| Type / priority | Local engine slice / P0 |
| Status | IN_REVIEW |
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

- [ ] F2 produces 120 frames, expected duration and only selected streams.
- [ ] Collision, cancellation or disk fault preserves old files and source bytes with no partial final name.

## Verification plan

Inspect stream metadata and first and last decoded frames with a separate player. Test cancel during flush and retry.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — c2e9e89, see PR for head and files
- Commands, inputs, expected and observed results — see MP4 delivery workflow on the PR. Synthetic F2 timing, grayscale tick IDs, stereo channel test, collisions, injected space failure and flush cancellation.
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — Requires renderer wiring and interactive device testing after isolated verification.
- Integrated revision and evidence link — pending

