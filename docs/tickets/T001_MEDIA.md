# T001 — Concurrent media feasibility

| Field | Value |
| --- | --- |
| ID | T001 |
| Type / priority | Feasibility / P0 |
| Status | DRAFT |
| Owner / reviewer | Unassigned / Unassigned |
| Branch / worktree | ticket/T001 / ../bloom-T001 (planned) |
| Parallel wave | A |
| Prerequisites | Approval and assignment only |
| Requirement | [NFR-001](../REQUIREMENTS.md) |
| Spec references | [10_ARCHITECTURE_DECISION](../10_ARCHITECTURE_DECISION.md#decision-gates), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

The proposed OS stack must sustain independently decodable aligned chunks on a named baseline.

## Independence and technical requirements

Own `proof/media/`, this ticket and matching checks under `tests/T001/` if needed. Use an isolated experiment with synthetic inputs and real target hardware. No production scaffolding or changes to the other proof. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Exercise WGC, Source Reader, two WASAPI inputs and concurrent H.264 writers in an isolated Windows harness. Check timestamp correlation, AAC export and independent decode. Compare interrupted single-file output with rolling groups. Document MKV recovery tradeoffs from the OBS reference and whether a fallback trial is needed.

## Acceptance criteria

- [ ] A 30 s numbered take crosses five boundaries without duplicate ticks and meets 80 ms sync.
- [ ] An unavailable encoder is diagnosed before capture. A killed writer leaves prior groups playable.

## Verification plan

Decode each start independently, inspect timestamps and keyframes, publish baseline and tradeoffs. Record no-go if continuity fails.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — pending
- Commands, inputs, expected and observed results — pending
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — pending assignment
- Integrated revision and evidence link — pending
