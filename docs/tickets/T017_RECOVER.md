# T017 — Open or salvage a project

| Field | Value |
| --- | --- |
| ID | T017 |
| Type / priority | Local engine slice / P0 |
| Status | IN_REVIEW |
| Owner / reviewer | Recovery builder / Pending |
| Branch / worktree | ticket/T017 / ../bloom-T017 |
| Parallel wave | C |
| Prerequisites | Independent PASS and integration of [T002](T002_CONTRACT.md) |
| Requirement | [NFR-017](../REQUIREMENTS.md) |
| Spec references | [STORAGE](../STORAGE.md#recovery-and-lifecycle), [verification](../06_VERIFICATION.md) |

## Goal and functional scope

Users must reopen a valid take or salvage only the contiguous verified prefix.

## Independence and technical requirements

Own `store/recover/`, this ticket and matching checks under `tests/T017/` if needed. Use frozen v1 data and contract doubles for peer modules. No peer implementation or shared wiring edits. Demonstrate this boundary in isolation. Coordinate any shared change through the [ticket process](00_TICKET_SYSTEM.md).

Read a bounded journal, validate handles, versions and media, offer backup revision or copy a confirmed recovery with new identity.

## Acceptance criteria

- [ ] A kill at 13 s with two sealed groups offers exactly 10 s and reopens a separate copy.
- [ ] Missing first group, unsafe path, excessive row or unknown version cannot trigger a rewrite.

## Verification plan

Mutate one fixture field at a time, truncate rows, substitute a missing group and compare source hashes and offered duration.

## Definition of done

Both outcomes demonstrated, applicable regression checks or proof artifacts attached, limitations stated and independent PASS recorded with integration status. Preserve the [offline and privacy rules](../SECURITY.md).

## Handoff and independent review

- Baseline, candidate commit and changed paths — c2e9e89, see ticket/T017 PR for head and diff
- Commands, inputs, expected and observed results — see Project recovery job. Synthetic two-group fixture, damaged tails, source hashes and confirmed reopen. T009 owns full edit validation and event replay. No attended capture or power-loss claim.
- Reviewer and verdict (PASS / FAIL / INCONCLUSIVE) — pending
- Risks, blockers and next action — native Windows CI and independent review pending
- Integrated revision and evidence link — pending

