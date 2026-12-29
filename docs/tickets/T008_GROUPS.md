# T008 — Commit playable track groups

| Field | Value |
| --- | --- |
| ID | T008 |
| Type / priority | Local engine slice / P0 |
| Status | DONE |
| Owner / reviewer | Groups builder / Groups reviewer |
| Branch / worktree | ticket/T008 / GitHub branch |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [NFR-008](../REQUIREMENTS.md) |
| Spec references | [STORAGE](../STORAGE.md#write-protocol), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Each common checkpoint must reference finalized media for every selected track.

## Independence and technical requirements

Own `store/groups/`, this ticket and matching checks under `tests/T008/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Coordinate native encoders, WAV writers and ordered event chunks. Enforce lock, free space, flush order and completion marker. Consume global tick windows.

## Acceptance criteria

- [x] Five-second cadence and shortened pause groups decode independently with exact inventory.
- [x] Failing any writer or reserve check stops before publishing an incomplete row.

## Verification plan

Inject a fault at each boundary, compare the journal with actual decodable files, and contend for the same project twice.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

Independent PASS on 031e3e8ce5ae8bb5dc1fd848da008fd35d820519 from baseline 26a8118. Integrated via [PR #19](https://github.com/ThunderKhan/bloom/pull/19) 45dde7c. [Windows checks](https://github.com/ThunderKhan/bloom/actions/runs/52547153109) and shared gates passed. Independent media decoding and 25 injected failures passed. The writer expects normalized NV12 frames and PCM16. Repeat cold-start single-frame tests and verify throughput on physical hardware at T018 and T022.

Run the [group workflow](../../.github/workflows/groups.yml) on Windows with generated inputs only.
