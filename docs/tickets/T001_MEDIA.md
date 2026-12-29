# T001 — Concurrent media feasibility

| Field | Value |
| --- | --- |
| ID | T001 |
| Type / priority | Feasibility / P0 |
| Status | DONE |
| Owner / reviewer | Media builder / Independent media reviewer |
| Branch / worktree | ticket/T001 / ../bloom-T001 |
| Parallel wave | A |
| Prerequisites | Approval and assignment only |
| Requirement | [NFR-001](../REQUIREMENTS.md) |
| Spec references | [10_ARCHITECTURE_DECISION](../10_ARCHITECTURE_DECISION.md#decision-gates), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

The proposed OS stack must sustain independently decodable aligned chunks on a named baseline.

## Independence and technical requirements

Own `proof/media/`, this ticket and matching checks under `tests/T001/` if needed. Use an isolated experiment with synthetic inputs and a Windows native host. No production scaffolding or changes to the other proof. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Exercise WGC, Source Reader, two WASAPI inputs and concurrent H.264 writers in an isolated Windows harness. Check timestamp correlation, AAC export and independent decode. Compare interrupted single-file output with rolling groups. Document MKV recovery tradeoffs from the OBS reference and whether a fallback trial is needed.

## Acceptance criteria

- [x] A 30 s synthetic numbered take crosses five boundaries without duplicate ticks and meets 80 ms sync.
- [x] An unavailable encoder is diagnosed before capture. A killed writer leaves prior groups playable.

## Verification plan

Decode each start independently, inspect timestamps and keyframes, publish baseline and tradeoffs. Record no-go if continuity fails.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline 1dcc2346e06e1c9516efc79044800c31631e8738. Candidate and review evidence in the associated PR. Changed this ticket and [proof/media](../../proof/media/README.md).
- Linux x86-64, Python 3.12.16 and FFmpeg 7.1.6. Ran `python3 proof/media/check.py`. Observed 1,800 correct ticks across 12 independent synthetic groups, AAC pulse offset 0 ms at 10 ms resolution, two completed groups playable after interruption. Single-file probe exited 1.
- Hardware verdict INCONCLUSIVE. [Windows synthetic control](https://github.com/ThunderKhan/bloom/actions/runs/52453156550) compiled both variants, passed 1,800 frame checks, native AAC at 0 ms in 10 ms bins, and recovered two finalized pairs after killing the native writer. Physical camera calibration and attended continuity remain unverified. See the experiment guide for the remaining work. The T018 integration owner retains the attended gate.
- Independent synthetic and runner review PASS. [Final runner](https://github.com/ThunderKhan/bloom/actions/runs/52455019163) merged via [PR #3](https://github.com/ThunderKhan/bloom/pull/3). Owner deferred physical verification to T018.
